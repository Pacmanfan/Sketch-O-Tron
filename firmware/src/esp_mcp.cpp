#include "esp_mcp.h"

#include <Arduino.h>
#include <Wire.h>
#include <esp_timer.h>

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
    Status st = out.isReady() && !plan.model ? Status::Ok() : out.initialize(Microstep::Full, Microstep::Full);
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
    if (wasReady || plan.model) out.initialize(Microstep::Full, Microstep::Full);   // no chip: "not detected" again
    driver.setExclusive(false);
    testRunning = false;
    vTaskDelete(nullptr);
}

}  // namespace

IStepperDriver* mcpMotorBegin() {
    if (!SOT_MOTOR_BUS || !cydBoard().motorBus) return nullptr;
    if (!started) {
        bus.begin();
        alarmTimer = timerBegin(1000000);    // 1 MHz: microsecond alarms
        timerAttachInterrupt(alarmTimer, &onAlarm);
        xTaskCreatePinnedToCore(stepLoop, "sot-step", 4096, nullptr, 5, &stepTask, 1);
        started = true;
    }
    return &driver;
}

bool mcpConsole(const std::string& cmd, bool motionIdle) {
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
