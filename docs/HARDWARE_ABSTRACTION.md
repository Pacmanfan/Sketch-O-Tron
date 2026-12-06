# Sketch-O-Tron — Hardware Abstraction

All hardware is reached through the interfaces in `core/hal/hal.h`. This
document describes them, what implements them today, and what a real motor
integration has to provide. The motor electronics are selected. In the
current design (V3, `hardware/electrical/v3/`, ADR-000209), two A4988
step/direction drivers take STEP, DIR and ENABLE from an MCP23017 on the
CYD's I2C bus; their MS1–MS3 are wired on each driver for half step
(ADR-000210), so the machine profile's steps per unit count half steps. The firmware drives them through the
MCP23017 backend described below; the CYD assigns no STEP or DIR GPIO. That
backend is tested on the host against a register model; verifying it on the
built hardware is still to come. No battery or sensor is selected.

## Interfaces

| Interface | Purpose | Device implementation | Simulator / tests |
|---|---|---|---|
| `IClock` | monotonic milliseconds, wall time (0 = unknown) | `EspClock` (no RTC: wall time is unknown) | `DesktopClock` (real or manually advanced) |
| `IDisplay` | panel size, backlight | `CydPanel` (PWM backlight) | `HeadlessDisplay`; X11 windows have no backlight |
| `ITouchInput` | pointer reading | folded into the LVGL input device in `firmware/src/cyd_display.cpp` | LVGL X11 mouse, or injected touches |
| `ITouchCalibrator` | raw readings of a resistive panel and applying a calibration | `CydTouchCalibrator` (resistive boards only) | none (not needed); a simulated panel in the tests |
| `IStepperDriver` | two-axis stepper: initialize, enable, disable, set direction, step (optionally with its due time), stop, state, step-rate limit | `McpStepperDriver` (V3 hardware profile, `firmware/src/esp_mcp.cpp`), `SimStepperDriver` (demonstration profile) or `NullStepperDriver` | `SimStepperDriver`; `McpStepperDriver` over `McpRegisterModel` in the tests |
| `II2cBus` (`core/hal/mcp23017.h`) | one I2C transaction: write, register read | `Wire` on IO21/IO22 at 400 kHz (`esp_mcp.cpp`) | `McpRegisterModel` (`core/hal/mcp23017_model.h`) |
| `IMicroClock` | microsecond clock for step deadlines | `esp_timer` | `VirtualMicroClock` |
| `IPowerMonitor` | battery, charging, external power, sleep, shutdown | `NullPowerMonitor` (reports "not available") | same |
| `IFileSystem` | files, directories, capacity (`core/storage/filesystem.h`). `Platform::fs` is the internal store (settings); `Platform::content`, when set, is a removable store for artwork and jobs; `relax()` tells a store that nothing will be asked of it for a while (the card driver then gives its buffers back) | `LittleFsFileSystem` (internal flash) and, when a card is found at start-up, `SdCardFileSystem` (microSD, FAT) | `PosixFileSystem` (host directory with a capacity), `MemFileSystem` (tests, fault injection) |
| `ISensor` | optional sensors (accelerometer, limit switches) | none | none |
| `ISystem` | free memory, hardware profile text, restart; `runtime()`: internal RAM, failed allocations, task stack high-water marks, the conversion task's, the lowest free heap per conversion stage (default: not available) | `EspSystem` | `DesktopSystem` (no run-time figures) |
| `INetworkLink` | start/stop the open access point; status: active, name, address and the stations joined right now (`clients`; the simple mode's phone screen shows its Wi-Fi join code while it is 0, SOT-UI-011) | `WifiApLink` (the radio's station list) | `LoopbackNetworkLink` (browsers holding the status socket) |
| `ITaskRunner` | run one background job; `breathe()` is called often from inside the job so the platform can yield (the ESP32 gives up one tick every 250 ms: the idle task must run for the 5 s task watchdog) | `FreeRtosTaskRunner` | `ThreadTaskRunner`, `InlineTaskRunner` |

"Not present" is a first-class answer: `NullStepperDriver` returns
`Unsupported` from `initialize()`, `NullPowerMonitor::read()` returns
`available = false`, and the user interfaces show "No motor hardware" and
"Unavailable" instead of numbers.

## The stepper contract

```cpp
class IStepperDriver {
    Status initialize();                    // outputs must stay off
    Status enable();
    void   disable();
    void   setDirection(Axis axis, bool positive);
    void   step(bool stepX, bool stepY);    // one coordinated step event: 0 or 1 step per axis
    void   stepTimed(bool stepX, bool stepY, uint32_t dueAgoUs);   // the same, with when it fell due (default: step)
    double maxStepRate() const;             // events/s the output can deliver; 0 = no limit (default)
    size_t stepRoom() const;                // events a buffered output can take now; unlimited (default)
    size_t outputPending() const;           // events accepted but not yet sent to the motors; 0 (default)
    std::string faultReason() const;        // why state() is Fault / NotPresent (default: "")
    void   stop();
    DriverState state() const;              // NotPresent, Uninitialized, Disabled, Enabled, Fault
    const char* name() const;
    bool   isSimulated() const;
};
```

Rules the motion engine relies on:

* `initialize()` leaves the outputs de-energized. The engine enables the
  driver only when the first movement has been accepted, and disables it
  again when idle unless "motors stay energized" is configured.
* `step(true, true)` is one diagonal step: both axes move together. The
  engine produces these with a Bresenham distribution, so lines at any angle
  are coordinated.
* `step()` is called only from the motion context (`MotionEngine::advance`).
  The UI, the web server and image processing never call it.
* A driver that detects a hardware fault reports `DriverState::Fault`. The
  engine then stops, enters its fault state and invalidates the position.
  It checks this on every tick, even when idle: a buffered driver can fail
  while sending the last steps of a move.
* The engine never plans faster than `maxStepRate()`.
* The engine steps only while `stepRoom()` is at least `kMinStepRoom` (4);
  otherwise it waits and keeps its time budget. The V3 driver reports the
  room under a backlog of 64 events, so when its execution task is held up
  the motion slows down instead of the queue overflowing.
* `outputPending()` counts the events (pulses, direction, enable and
  disable) a buffered driver has accepted but not yet sent; the V3 driver
  returns its executor's queue length, the others 0. The machine counts as
  at rest only when it is 0, so the saved position (SOT-POS-003,
  ADR-000217) is never written while the last steps of a move are still on
  their way to the motors.

`SimStepperDriver` follows the same contract, counts steps independently of
the position manager (tests cross-check the two) and records the travelled
polyline for the virtual Etch A Sketch.

## The motion engine around it

`MotionEngine` (`core/motion/motion_engine.h`) accepts absolute step
targets into a bounded queue (32 moves), validates each against the travel
limits, plans junction speeds with look-ahead and trapezoidal ramps, and in
`advance(elapsedMicroseconds)` emits the steps that are due. Timing is a pure
function of the elapsed time passed in, which makes it deterministic and
testable. Pause and stop decelerate along the path; an emergency stop at
speed invalidates the position because real steppers may lose steps.

## The V3 MCP23017 backend

In V3 the CYD drives the motors only through the MCP23017
(`hardware/electrical/v3/README.md` has the details, ADR-000209 the
decision):

* `McpMotionOutput` (`core/hal/mcp23017.*`) is the register-level output.
  * IOCON = SEQOP (byte mode; with BANK 0 the pointer toggles between the A/B
    register pair) is set deliberately, and OLAT shadows are
    authoritative.
  * A step is **one** I2C write, [GPIOA, rise, OLATB value, fall] (OLATA,
    OLATB unchanged, OLATA; never IODIR, even on a chip reset to sequential
    mode), with both STEP bits in
    the same byte when simultaneous.
  * DIR is its own write, before its pulse.
  * Start-up writes the safe latches, checks the A/B pointer on the chip, sets
    IODIR, then reads everything back.
  * Its peripheral calls (`setAuxOutput`, `readInputs`) cannot touch a
    motion-owned bit.
* `StepExecutor` (`core/motion/step_executor.*`) is a fixed ring of timed
  events, played at their absolute deadlines.
  * It runs in order and merges simultaneous edges.
  * Its elastic timeline fires no catch-up bursts.
  * It checks the chip's health between edges.
  * On an output failure it discards and counts the pending steps.
* `McpStepperDriver` (`core/motion/mcp_stepper.*`) is the `IStepperDriver`.
  * Each step's deadline is its due time plus 4 ms.
  * Enable and disable are queued in order with the pulses.
  * Stop lets at most 4 ms of queued steps finish, so the counted position
    stays true.
  * The provisional rate limit is 1,000 events/s.
* On the device, `firmware/src/esp_mcp.cpp` provides `Wire` at 400 kHz with
  bus recovery. It runs the task `sot-step` (core 1, priority 5), woken by a
  hardware-timer alarm, and the console commands `i2cscan`, `mcp` and
  `mcptest`.

The machine profile "V3 hardware (A4988 via MCP23017)" (driver `mcp23017`)
selects `Platform::hardwareStepper`. Without the backend (the simulator), or
without the chip, motion is unavailable for that profile and nothing is
simulated instead. The simulator keeps `SimStepperDriver`. Its `motionbus`
tool drives every look through the backend on the modeled bus.

## Still open for real motors

1. **The built hardware**, and the measurements on it:
   * step timing at the A4988 inputs (logic analyzer);
   * the achievable rate, which replaces the provisional limit;
   * motor tests.

   Run `hardware/electrical/v3/README.md` section 10 and
   `firmware/mcp_check.py`.
2. **Mechanics:**
   * steps per knob revolution and knob revolutions across the screen
     (these give steps per drawing unit);
   * backlash per axis;
   * the largest speed and acceleration that never lose steps;
   * the true drawing area.
3. **Calibration values** in the machine profile (`swap_xy` when motor X
   turns the vertical knob, `invert_*`, `steps_per_unit_*`, travel limits,
   `calibrated = true`; `mm_per_unit`, the millimetres per drawing unit that
   sizes given in millimetres use, measured from a drawn 40 mm circle), and
   backlash compensation, which is shown as unavailable today.
4. **Optional limit switches or homing** on the reserved expander inputs
   (GPB4/GPB5). They would be polled by the executor between edges; the
   worst-case latency is the poll period plus one step interval. They would
   allow the position to be validated without the manual origin step, but a
   polled input is not an emergency stop.

## Power

`IPowerMonitor` covers battery level, charging, external power, low battery,
sleep and shutdown. Nothing implements it yet. The application refuses sleep
while a drawing is active (`Application::sleepAllowed`), and the display dims
independently of motion.
