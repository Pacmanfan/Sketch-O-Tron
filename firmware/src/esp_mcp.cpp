#include "esp_mcp.h"

#include <Arduino.h>
#include <Wire.h>
#include <esp_cpu.h>
#include <esp_timer.h>
#include <soc/gpio_reg.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "board.h"
#include "cyd_display.h"
#include "hal/mcp23017.h"
#include "hal/mcp23017_model.h"
#include "motion/mcp_stepper.h"
#include "motion/step_executor.h"

using namespace sot;

namespace {

class EspMicroClock : public IMicroClock {
public:
    uint32_t nowUs() override { return static_cast<uint32_t>(esp_timer_get_time()); }
};

// Wire on the motor bus, or (mcptest ... model) the register model whose
// transactions take their modeled bus time as a busy-wait.
class EspMotorBus : public II2cBus {
public:
    bool begin() {
        recover();
        const bool ok = Wire.begin(SOT_MOTOR_SDA, SOT_MOTOR_SCL, SOT_MOTOR_I2C_HZ);
        Wire.setTimeOut(5);   // ms: a stuck transaction becomes a fault, not a hang
        return ok;
    }
    bool write(uint8_t address, const uint8_t* bytes, size_t count) override {
        if (model_) return model_->write(address, bytes, count);
        Wire.beginTransmission(address);
        Wire.write(bytes, count);
        const uint8_t r = Wire.endTransmission(true);
        if (r != 0) return fail(r);
        return true;
    }
    bool readRegister(uint8_t address, uint8_t reg, uint8_t* out, size_t count) override {
        if (model_) return model_->readRegister(address, reg, out, count);
        Wire.beginTransmission(address);
        Wire.write(reg);
        const uint8_t r = Wire.endTransmission(false);
        if (r != 0) return fail(r);
        if (Wire.requestFrom(static_cast<uint16_t>(address), count, true) != count) {
            err_ = "short read";
            return false;
        }
        for (size_t i = 0; i < count; i++) out[i] = static_cast<uint8_t>(Wire.read());
        return true;
    }
    std::string lastError() const override { return model_ ? model_->lastError() : err_; }
    void useModel(McpRegisterModel* m) { model_ = m; }
    bool usingModel() const { return model_ != nullptr; }

private:
    bool fail(uint8_t r) {
        switch (r) {
            case 2: err_ = "no acknowledge from the address"; break;
            case 3: err_ = "no acknowledge from the data"; break;
            case 5: err_ = "bus timeout"; break;
            default: err_ = "bus error " + std::to_string(r); break;
        }
        return false;
    }
    // A slave holding SDA low (reset in the middle of a byte): clock it out,
    // then a STOP.
    static void recover() {
        pinMode(SOT_MOTOR_SDA, INPUT_PULLUP);
        pinMode(SOT_MOTOR_SCL, INPUT_PULLUP);
        delayMicroseconds(10);
        if (digitalRead(SOT_MOTOR_SDA) == HIGH) return;
        pinMode(SOT_MOTOR_SCL, OUTPUT_OPEN_DRAIN);
        for (int i = 0; i < 9 && digitalRead(SOT_MOTOR_SDA) == LOW; i++) {
            digitalWrite(SOT_MOTOR_SCL, LOW);
            delayMicroseconds(5);
            digitalWrite(SOT_MOTOR_SCL, HIGH);
            delayMicroseconds(5);
        }
        pinMode(SOT_MOTOR_SDA, OUTPUT_OPEN_DRAIN);
        digitalWrite(SOT_MOTOR_SDA, LOW);
        delayMicroseconds(5);
        digitalWrite(SOT_MOTOR_SCL, HIGH);
        delayMicroseconds(5);
        digitalWrite(SOT_MOTOR_SDA, HIGH);
        delayMicroseconds(5);
        pinMode(SOT_MOTOR_SDA, INPUT_PULLUP);
        pinMode(SOT_MOTOR_SCL, INPUT_PULLUP);
    }
    McpRegisterModel* model_ = nullptr;
    std::string err_;
};

EspMicroClock clk;
EspMotorBus bus;
McpMotionOutput out(bus);
StepExecutor exec(out, clk);
McpStepperDriver driver(out, exec, clk);
bool started = false;
TaskHandle_t stepTask = nullptr;
hw_timer_t* alarmTimer = nullptr;

constexpr int32_t kSpinUs = 250;   // closer than this: spin instead of sleeping
constexpr int32_t kWakeUs = 60;    // wake this early to absorb the wake-up latency

void IRAM_ATTR onAlarm() {
    BaseType_t woken = pdFALSE;
    if (stepTask) vTaskNotifyGiveFromISR(stepTask, &woken);
    portYIELD_FROM_ISR(woken);
}

void stepLoop(void*) {
    for (;;) {
        uint32_t dl = 0;
        if (!exec.nextDeadline(dl)) {
            exec.service();                 // idle: the periodic read-back of the chip
            ulTaskNotifyTake(pdTRUE, 1);    // new events are at least the lead (4 ms) ahead
            continue;
        }
        const int32_t wait = static_cast<int32_t>(dl - clk.nowUs());
        if (wait > kSpinUs) {
            timerWrite(alarmTimer, 0);
            timerAlarm(alarmTimer, static_cast<uint64_t>(wait - kWakeUs), false, 0);
            ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(wait / 1000 + 2));
            continue;                        // re-evaluate: the queue may have changed
        }
        while (static_cast<int32_t>(dl - clk.nowUs()) > 0) {
        }
        exec.service();
    }
}

// ---- instrumentation (mcptest) -------------------------------------------------------
struct Acc {
    uint64_t n = 0;
    double sum = 0, sumSq = 0;
    int64_t mn = INT64_MAX, mx = INT64_MIN;
    void add(int64_t v) {
        n++;
        sum += static_cast<double>(v);
        sumSq += static_cast<double>(v) * static_cast<double>(v);
        if (v < mn) mn = v;
        if (v > mx) mx = v;
    }
    double mean() const { return n ? sum / static_cast<double>(n) : 0; }
    double sd() const {
        if (n < 2) return 0;
        const double m = mean();
        return std::sqrt(std::max(0.0, sumSq / static_cast<double>(n) - m * m));
    }
};

struct TestResult {
    Acc intervalX, intervalY, late, tx, xyOffset;
    uint32_t lastX = 0, lastY = 0;
    bool haveX = false, haveY = false;
    uint64_t pulsesX = 0, pulsesY = 0;
};
TestResult result;

struct TestPlan {
    uint32_t rate = 250, seconds = 2;
    int pattern = 2;   // 0 x, 1 y, 2 xy, 3 alt
    bool model = false;
};
TestPlan plan;
volatile bool testRunning = false;
McpRegisterModel* testModel = nullptr;

void traceSink(void*, const StepExecutor::Trace& t) {
    if (t.kind != StepEventKind::Pulse) return;
    result.late.add(static_cast<int32_t>(t.startUs - t.dueUs));
    result.tx.add(static_cast<int32_t>(t.endUs - t.startUs));
    if (t.bits & 1) {
        if (result.haveX) result.intervalX.add(static_cast<int32_t>(t.startUs - result.lastX));
        result.lastX = t.startUs;
        result.haveX = true;
        result.pulsesX++;
    }
    if (t.bits & 2) {
        if (result.haveY) result.intervalY.add(static_cast<int32_t>(t.startUs - result.lastY));
        if (result.haveX && !(t.bits & 1)) result.xyOffset.add(static_cast<int32_t>(t.startUs - result.lastX));
        result.lastY = t.startUs;
        result.haveY = true;
        result.pulsesY++;
    }
}

void spinFor(void*, uint32_t us) {
    const uint32_t t0 = static_cast<uint32_t>(esp_timer_get_time());
    while (static_cast<uint32_t>(esp_timer_get_time()) - t0 < us) {
    }
}

void printAcc(const char* name, const Acc& a, bool last = false) {
    Serial.printf("\"%s\":{\"n\":%llu,\"mean\":%.1f,\"min\":%lld,\"max\":%lld,\"p2p\":%lld,\"sd\":%.1f}%s", name, static_cast<unsigned long long>(a.n), a.mean(),
                  static_cast<long long>(a.n ? a.mn : 0), static_cast<long long>(a.n ? a.mx : 0), static_cast<long long>(a.n ? a.mx - a.mn : 0), a.sd(), last ? "" : ",");
}

void testLoop(void*) {
    const bool wasReady = out.isReady();
    if (plan.model) {
        I2cTimingModel tm;
        tm.sclHz = SOT_MOTOR_I2C_HZ;
        tm.overheadUs = 0;            // the real call path adds its own time
        testModel = new McpRegisterModel(mcp::kAddress, tm);
        testModel->setTimeHook(spinFor, nullptr);
        bus.useModel(testModel);
    }
    Status st = out.isReady() && !plan.model ? Status::Ok() : out.initialize();
    if (!st.ok()) {
        Serial.printf("mcptest {\"ok\":false,\"error\":\"%s\"}\n", st.message.c_str());
    } else {
        result = TestResult{};
        exec.resetStats();
        exec.setTrace(traceSink, nullptr);
        const uint32_t intervalUs = 1000000u / plan.rate;
        const uint32_t total = plan.rate * plan.seconds;
        const uint32_t t0 = clk.nowUs() + 5000;
        uint32_t k = 0;
        // Keep about 20 ms of events queued ahead of the clock.
        while (k < total && !exec.faulted()) {
            while (k < total && exec.pending() < StepExecutor::kCapacity - 4 &&
                   static_cast<int32_t>((t0 + k * intervalUs) - clk.nowUs()) < 20000) {
                StepEvent e;
                e.kind = StepEventKind::Pulse;
                e.dueUs = t0 + k * intervalUs;
                if (plan.pattern == 3) {   // alt: X, then Y half an interval later
                    e.bits = 1;
                    exec.push(e);
                    e.bits = 2;
                    e.dueUs += intervalUs / 2;
                } else {
                    e.bits = plan.pattern == 0 ? 1 : plan.pattern == 1 ? 2 : 3;
                }
                exec.push(e);
                k++;
            }
            vTaskDelay(pdMS_TO_TICKS(5));
        }
        while (exec.pending() && !exec.faulted()) vTaskDelay(pdMS_TO_TICKS(5));
        exec.setTrace(nullptr, nullptr);
        const StepExecutorStats s = exec.stats();
        const double seconds = static_cast<double>(plan.seconds);
        Serial.printf("mcptest {\"ok\":%s,\"mode\":\"%s\",\"rate\":%u,\"pattern\":\"%s\",\"seconds\":%u,\"requested_interval_us\":%u,"
                      "\"pulses_x\":%llu,\"pulses_y\":%llu,\"expected\":%u,\"lost\":%llu,\"merged\":%llu,\"lag_max_us\":%u,\"bus_util_pct\":%.1f,",
                      exec.faulted() ? "false" : "true", plan.model ? "model" : "chip", plan.rate, plan.pattern == 0 ? "x" : plan.pattern == 1 ? "y" : plan.pattern == 2 ? "xy" : "alt",
                      plan.seconds, intervalUs, static_cast<unsigned long long>(result.pulsesX), static_cast<unsigned long long>(result.pulsesY), total,
                      static_cast<unsigned long long>(s.lostSteps), static_cast<unsigned long long>(s.merged), s.lagMaxUs,
                      100.0 * static_cast<double>(s.busUs) / (seconds * 1e6));
        printAcc("interval_x_us", result.intervalX);
        printAcc("interval_y_us", result.intervalY);
        printAcc("late_us", result.late);
        printAcc("transaction_us", result.tx);
        printAcc("xy_offset_us", result.xyOffset);
        Serial.printf("\"fault\":\"%s\",\"source\":\"CYD timestamps around each I2C transaction; not a logic analyzer\"}\n", exec.faulted() ? exec.faultMessage().c_str() : "");
    }
    if (plan.model) {
        bus.useModel(nullptr);
        delete testModel;
        testModel = nullptr;
    }
    // Leave the real output as it was: initialized again if it had been, else not ready.
    while (exec.pending()) vTaskDelay(1);
    exec.clearFault();
    if (wasReady || plan.model) out.initialize();   // no chip: "not detected" again
    driver.setExclusive(false);
    testRunning = false;
    vTaskDelete(nullptr);
}

}  // namespace

IStepperDriver* mcpMotorBegin() {
    if (!SOT_MOTOR_BUS || !cydBoard().motorBus) return nullptr;
    if (!started) {
        bus.begin();
        // The bus speed is a build setting (400 kHz by default; the "cyd-i2c100" build runs 100 kHz).
        Serial.printf("motor bus: MCP23017 on IO%d (SDA) / IO%d (SCL) at %u kHz\n", SOT_MOTOR_SDA, SOT_MOTOR_SCL,
                      static_cast<unsigned>(SOT_MOTOR_I2C_HZ / 1000));
        alarmTimer = timerBegin(1000000);    // 1 MHz: microsecond alarms
        timerAttachInterrupt(alarmTimer, &onAlarm);
        xTaskCreatePinnedToCore(stepLoop, "sot-step", 4096, nullptr, 5, &stepTask, 1);
        started = true;
    }
    return &driver;
}

// --- i2cdiag: where the motor bus fails, seen from the CYD (V3 bring-up) ---
//
// 1. Each line is read against the ESP32's own weak pull-down, then its weak
//    pull-up (about 45 kOhm each). A line that reads high against the pull-down
//    has an external pull-up (R1 / R2 at the expander). One that reads low
//    against the pull-up is held low: a short, a load on the pin (IO21 still
//    wired to a backlight transistor), or a device holding it. One that follows
//    both has nothing pulling it: the resistor or its 3.3 V is missing, or the
//    wire does not reach the expander's line.
// 2. Each line's rise: the ESP32 holds it low, lets go, and times how long the
//    external pull-up takes to bring it to a logic high (median of 7, minus
//    the time the same read takes when the pin drives itself high). 400 kHz
//    needs about 250 ns or less: 2.2 kOhm charges up to about 150 pF in that
//    time. A much slower edge means a weaker pull-up than fitted on paper, or a
//    long or heavily loaded wire.
// 3. The address probe, also with SDA and SCL exchanged. The ESP-IDF probe
//    clocks at 100 kHz whatever the bus speed (i2c_master.c,
//    i2c_master_probe), so a chip found here says nothing about 400 kHz.
// 4. Register transactions at 100, 200, 300 and 400 kHz, all reads (nothing
//    changes on the chip): a register-pointer write ending in STOP, a plain
//    read, and the driver's own read (pointer write, repeated START, read).
//    IODIRA reads 0xFF from power-on until the driver initializes the chip.
// The bus is left as begin() sets it.
namespace {

struct LineLevels {
    int pullDown, pullUp;
};

LineLevels readLine(int pin) {
    pinMode(pin, INPUT_PULLDOWN);
    delayMicroseconds(200);   // 45 kOhm against a long wire: settled well within this
    const int down = digitalRead(pin);
    pinMode(pin, INPUT_PULLUP);
    delayMicroseconds(200);
    const int up = digitalRead(pin);
    pinMode(pin, INPUT);
    return {down, up};
}

const char* lineState(const LineLevels& l) {
    if (l.pullDown && l.pullUp) return "pulled_up";
    if (!l.pullDown && !l.pullUp) return "held_low";
    if (!l.pullDown && l.pullUp) return "no_pull_up";
    return "unstable";
}

// Nanoseconds from setting the pin's output bit to reading it high: released
// (open drain, only the external pull-up lifts the line) or driven (push-pull,
// the read path's own delay). -1: still low after 50 us. Interrupts are off for
// each sample (at most 50 us). IO21 and IO22 are in the low GPIO bank.
int32_t timeToHigh(int pin, bool driven) {
    static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
    const uint32_t mask = 1u << pin;
    const uint32_t mhz = getCpuFrequencyMhz();
    const uint32_t limit = 50 * mhz;
    int32_t samples[7];
    pinMode(pin, driven ? OUTPUT : OUTPUT_OPEN_DRAIN);
    for (int32_t& ns : samples) {
        REG_WRITE(GPIO_OUT_W1TC_REG, mask);
        delayMicroseconds(20);
        portENTER_CRITICAL(&mux);
        const uint32_t t0 = esp_cpu_get_cycle_count();
        REG_WRITE(GPIO_OUT_W1TS_REG, mask);
        uint32_t dt = 0;
        while (!(REG_READ(GPIO_IN_REG) & mask) && (dt = esp_cpu_get_cycle_count() - t0) < limit) {
        }
        dt = esp_cpu_get_cycle_count() - t0;
        portEXIT_CRITICAL(&mux);
        ns = dt >= limit ? -1 : static_cast<int32_t>(dt * 1000 / mhz);
    }
    pinMode(pin, INPUT);
    std::sort(samples, samples + 7);
    return samples[0] < 0 ? -1 : samples[3];
}

int32_t riseNs(int pin) {
    const int32_t released = timeToHigh(pin, false);
    if (released < 0) return -1;
    const int32_t own = timeToHigh(pin, true);
    return std::max<int32_t>(0, released - std::max<int32_t>(0, own));
}

std::string scanAt(int sda, int scl, uint32_t hz) {
    Wire.end();
    if (!Wire.begin(sda, scl, hz)) return "bus_error";
    Wire.setTimeOut(5);
    std::string found;
    for (uint8_t a = 0x08; a <= 0x77; a++) {
        Wire.beginTransmission(a);
        if (Wire.endTransmission(true) == 0) {
            char buf[8];
            snprintf(buf, sizeof buf, " 0x%02X", a);
            found += buf;
        }
    }
    return found.empty() ? "none" : found.substr(1);
}

struct TxResult {
    uint32_t hz = 0;
    int write = -1;      // Wire.endTransmission(): 0 ok, 2 address NACK, 3 data NACK, 4 other error, 5 timeout
    int plain = -1;      // the byte read, or -1
    int rsWrite = -1;    // Wire.endTransmission(false) of the repeated-START read
    int rs = -1;         // the byte read with the repeated START, or -1
    bool ok() const { return write == 0 && plain >= 0 && rsWrite == 0 && rs >= 0; }
};

TxResult txTest(uint32_t hz) {
    TxResult r;
    r.hz = hz;
    Wire.end();
    if (!Wire.begin(SOT_MOTOR_SDA, SOT_MOTOR_SCL, hz)) return r;
    Wire.setTimeOut(5);   // as the driver
    Wire.beginTransmission(mcp::kAddress);
    Wire.write(mcp::IODIRA);
    r.write = Wire.endTransmission(true);
    if (Wire.requestFrom(static_cast<uint16_t>(mcp::kAddress), static_cast<size_t>(1), true) == 1) r.plain = Wire.read();
    Wire.beginTransmission(mcp::kAddress);
    Wire.write(mcp::IODIRA);
    r.rsWrite = Wire.endTransmission(false);
    if (Wire.requestFrom(static_cast<uint16_t>(mcp::kAddress), static_cast<size_t>(1), true) == 1) r.rs = Wire.read();
    return r;
}

std::string txJson(const TxResult& t) {
    auto byte = [](int v) {
        char b[12];
        if (v < 0) return std::string("fail");
        snprintf(b, sizeof b, "0x%02X", static_cast<unsigned>(v & 0xFF));
        return std::string(b);
    };
    char buf[128];
    snprintf(buf, sizeof buf, "{\"hz\":%u,\"write\":%d,\"read\":\"%s\",\"rs_write\":%d,\"rs_read\":\"%s\"}", static_cast<unsigned>(t.hz), t.write,
             byte(t.plain).c_str(), t.rsWrite, byte(t.rs).c_str());
    return buf;
}

constexpr int32_t kFastRiseNs = 250;   // about the slowest edge 400 kHz tolerates (see above)

void i2cDiag() {
    std::string scan, swapped;
    LineLevels sda{}, scl{};
    int32_t sdaRise = -1, sclRise = -1;
    constexpr uint32_t kSpeeds[] = {100000, 200000, 300000, 400000};
    TxResult tx[4];
    {
        std::lock_guard<std::mutex> lock(out.lock());   // the executor never runs mid-check
        Wire.end();
        sda = readLine(SOT_MOTOR_SDA);
        scl = readLine(SOT_MOTOR_SCL);
        sdaRise = riseNs(SOT_MOTOR_SDA);
        sclRise = riseNs(SOT_MOTOR_SCL);
        scan = scanAt(SOT_MOTOR_SDA, SOT_MOTOR_SCL, SOT_MOTOR_I2C_HZ);
        swapped = scanAt(SOT_MOTOR_SCL, SOT_MOTOR_SDA, SOT_MOTOR_I2C_HZ);
        for (size_t i = 0; i < 4; i++) tx[i] = txTest(kSpeeds[i]);
        Wire.end();
        bus.begin();
    }
    const char* ss = lineState(sda);
    const char* cs = lineState(scl);
    const bool found = scan != "none" && scan != "bus_error";
    uint32_t maxHz = 0;
    for (const TxResult& t : tx)
        if (t.ok()) maxHz = t.hz;
    const bool slowSda = sdaRise < 0 || sdaRise > kFastRiseNs;
    const bool slowScl = sclRise < 0 || sclRise > kFastRiseNs;
    std::string verdict;
    char buf[200];
    if (found && maxHz >= SOT_MOTOR_I2C_HZ) {
        verdict = "the bus works at " + std::to_string(SOT_MOTOR_I2C_HZ / 1000) + " kHz: found " + scan + ", registers read";
    } else if (found && maxHz > 0) {
        if (slowSda || slowScl) {
            snprintf(buf, sizeof buf, "registers read up to %u kHz only; %s too slowly (SDA %d ns, SCL %d ns; 400 kHz needs about %d ns): ",
                     static_cast<unsigned>(maxHz / 1000), slowSda && slowScl ? "both lines rise" : slowSda ? "SDA rises" : "SCL rises",
                     static_cast<int>(sdaRise), static_cast<int>(sclRise), static_cast<int>(kFastRiseNs));
            verdict = std::string(buf) + "the pull-up is weaker than 2.2 kOhm (2.2 kOhm is red-red-red, 22 kOhm red-red-orange) or the wire is long or loaded";
        } else {
            snprintf(buf, sizeof buf, "registers read up to %u kHz only although both edges are fast (SDA %d ns, SCL %d ns): noise or a glitch on the lines",
                     static_cast<unsigned>(maxHz / 1000), static_cast<int>(sdaRise), static_cast<int>(sclRise));
            verdict = buf;
        }
    } else if (found) {
        verdict = "the address is acknowledged but register transactions fail at every speed: check the chip's SDA/SCL pins (13/12), VSS (10), RESET (18) and A0-A2 (15-17, to GND)";
    } else if (swapped != "none" && swapped != "bus_error") {
        verdict = "SDA and SCL are exchanged: swap the two wires (IO21 goes to SDA, IO22 to SCL)";
    } else if (!strcmp(ss, "held_low") || !strcmp(cs, "held_low")) {
        verdict = std::string(!strcmp(ss, "held_low") ? "SDA (IO21)" : "SCL (IO22)") +
                  " is held low: a short to GND, a wrong wire, or a load on the pin (IO21 must be free of the backlight)";
    } else if (!strcmp(ss, "no_pull_up") || !strcmp(cs, "no_pull_up")) {
        verdict = std::string(!strcmp(ss, "no_pull_up") && !strcmp(cs, "no_pull_up") ? "SDA and SCL have"
                              : !strcmp(ss, "no_pull_up")                             ? "SDA has"
                                                                                      : "SCL has") +
                  " no pull-up at the CYD: R1/R2 or their 3.3 V are missing, or the wire does not reach the expander";
    } else {
        verdict = "both lines are pulled up but nothing answers: check that they reach the chip's SDA (DIP pin 13) and SCL (pin 12), and its VSS (pin 10)";
    }
    Serial.printf("i2cdiag {\"sda\":{\"pin\":%d,\"pulldown\":%d,\"pullup\":%d,\"state\":\"%s\",\"rise_ns\":%d},"
                  "\"scl\":{\"pin\":%d,\"pulldown\":%d,\"pullup\":%d,\"state\":\"%s\",\"rise_ns\":%d},"
                  "\"scan\":\"%s\",\"scan_swapped\":\"%s\",\"tx\":[%s,%s,%s,%s],\"max_hz\":%u,\"verdict\":\"%s\"}\n",
                  SOT_MOTOR_SDA, sda.pullDown, sda.pullUp, ss, static_cast<int>(sdaRise), SOT_MOTOR_SCL, scl.pullDown, scl.pullUp, cs,
                  static_cast<int>(sclRise), scan.c_str(), swapped.c_str(), txJson(tx[0]).c_str(), txJson(tx[1]).c_str(), txJson(tx[2]).c_str(),
                  txJson(tx[3]).c_str(), static_cast<unsigned>(maxHz), verdict.c_str());
}

}  // namespace

bool mcpConsole(const std::string& cmd, bool motionIdle) {
    if (cmd == "i2cdiag") {
        if (!started) {
            Serial.println("i2cdiag {\"error\":\"no motor bus on this board\"}");
            return true;
        }
        if (testRunning || !motionIdle || exec.pending() || driver.state() == DriverState::Enabled) {
            Serial.println("i2cdiag {\"error\":\"busy: motion or a test is running\"}");
            return true;
        }
        i2cDiag();
        return true;
    }
    if (cmd == "i2cscan") {
        if (!started) {
            Serial.println("i2cscan no motor bus on this board");
            return true;
        }
        if (!motionIdle || exec.pending()) {
            Serial.println("i2cscan busy (motion running)");
            return true;
        }
        std::string found;
        {
            std::lock_guard<std::mutex> lock(out.lock());   // the executor never runs mid-scan
            for (uint8_t a = 0x08; a <= 0x77; a++) {
                Wire.beginTransmission(a);
                if (Wire.endTransmission(true) == 0) {
                    char buf[8];
                    snprintf(buf, sizeof buf, " 0x%02X", a);
                    found += buf;
                }
            }
        }
        Serial.printf("i2cscan%s\n", found.empty() ? " none" : found.c_str());
        return true;
    }
    if (cmd == "mcp") {
        const StepExecutorStats s = exec.stats();
        Serial.printf("mcp {\"bus\":%s,\"sda\":%d,\"scl\":%d,\"hz\":%d,\"ready\":%s,\"fault\":\"%s\",\"message\":\"%s\",\"driver\":\"%s\",\"olata\":%u,\"olatb\":%u,"
                      "\"transactions\":%llu,\"pending\":%u,\"steps_x\":%llu,\"steps_y\":%llu,\"lost\":%llu,\"verifies\":%llu,\"alive_checks\":%llu,\"late_max_us\":%u,\"lag_max_us\":%u}\n",
                      started ? "true" : "false", SOT_MOTOR_SDA, SOT_MOTOR_SCL, SOT_MOTOR_I2C_HZ, out.isReady() ? "true" : "false", mcpFaultName(out.fault()),
                      out.faultMessage().c_str(), driverStateName(driver.state()), out.shadowA(), out.shadowB(),
                      static_cast<unsigned long long>(out.transactions()), static_cast<unsigned>(exec.pending()), static_cast<unsigned long long>(s.stepsX),
                      static_cast<unsigned long long>(s.stepsY), static_cast<unsigned long long>(s.lostSteps), static_cast<unsigned long long>(s.verifies),
                      static_cast<unsigned long long>(s.aliveChecks), s.lateMaxUs, s.lagMaxUs);
        return true;
    }
    if (cmd.compare(0, 8, "mcptest ") == 0) {
        if (!started) {
            Serial.println("mcptest {\"ok\":false,\"error\":\"no motor bus on this board\"}");
            return true;
        }
        if (testRunning || !motionIdle || exec.pending() || driver.state() == DriverState::Enabled) {
            Serial.println("mcptest {\"ok\":false,\"error\":\"busy: motion or a test is running\"}");
            return true;
        }
        unsigned rate = 0, seconds = 0;
        char pat[8] = "xy", mode[8] = "";
        const int n = sscanf(cmd.c_str() + 8, "%u %u %7s %7s", &rate, &seconds, pat, mode);
        if (n < 2 || rate < 10 || rate > 20000 || seconds < 1 || seconds > 60) {
            Serial.println("mcptest {\"ok\":false,\"error\":\"usage: mcptest <rate 10-20000> <seconds 1-60> [x|y|xy|alt] [model]\"}");
            return true;
        }
        plan.rate = rate;
        plan.seconds = seconds;
        plan.pattern = !strcmp(pat, "x") ? 0 : !strcmp(pat, "y") ? 1 : !strcmp(pat, "alt") ? 3 : 2;
        plan.model = !strcmp(mode, "model") || !strcmp(pat, "model");
        if (!strcmp(pat, "model")) plan.pattern = 2;
        driver.setExclusive(true);
        testRunning = true;
        Serial.printf("mcptest started rate %u seconds %u\n", rate, seconds);
        xTaskCreatePinnedToCore(testLoop, "sot-mcptest", 4096, nullptr, 2, nullptr, 0);
        return true;
    }
    return false;
}
