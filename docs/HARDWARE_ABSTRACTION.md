# Sketch-O-Tron — Hardware Abstraction

All hardware is reached through the interfaces in `core/hal/hal.h`. This
document describes them, what implements them today, and what a real motor
integration has to provide. The motor electronics are now selected and
their wiring is documented in `hardware/electrical/` (two A4988 step/direction
drivers, an MCP23017 for enable and step size, 12 V; ADR-000206), but **the
firmware assigns no GPIO to any of them** until a motor-driver request
implements and verifies it (SOT-ELEC-007). No battery or sensor is selected.

## Interfaces

| Interface | Purpose | Device implementation | Simulator / tests |
|---|---|---|---|
| `IClock` | monotonic milliseconds, wall time (0 = unknown) | `EspClock` (no RTC: wall time is unknown) | `DesktopClock` (real or manually advanced) |
| `IDisplay` | panel size, backlight | `CydPanel` (PWM backlight) | `HeadlessDisplay`; X11 windows have no backlight |
| `ITouchInput` | pointer reading | folded into the LVGL input device in `firmware/src/cyd_display.cpp` | LVGL X11 mouse, or injected touches |
| `ITouchCalibrator` | raw readings of a resistive panel and applying a calibration | `CydTouchCalibrator` (resistive boards only) | none (not needed); a simulated panel in the tests |
| `IStepperDriver` | two-axis stepper: initialize, enable, disable, set direction, step, stop, state | `SimStepperDriver` (demonstration profile) or `NullStepperDriver` | `SimStepperDriver` |
| `IPowerMonitor` | battery, charging, external power, sleep, shutdown | `NullPowerMonitor` (reports "not available") | same |
| `IFileSystem` | files, directories, capacity (`core/storage/filesystem.h`). `Platform::fs` is the internal store (settings); `Platform::content`, when set, is a removable store for artwork and jobs; `relax()` tells a store that nothing will be asked of it for a while (the card driver then gives its buffers back) | `LittleFsFileSystem` (internal flash) and, when a card is found at start-up, `SdCardFileSystem` (microSD, FAT) | `PosixFileSystem` (host directory with a capacity), `MemFileSystem` (tests, fault injection) |
| `ISensor` | optional sensors (accelerometer, limit switches) | none | none |
| `ISystem` | free memory, hardware profile text, restart | `EspSystem` | `DesktopSystem` |
| `INetworkLink` | start/stop the open access point, status | `WifiApLink` | `LoopbackNetworkLink` |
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
* A driver that detects a hardware fault reports `DriverState::Fault`; the
  engine then stops, enters its fault state and invalidates the position.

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

## Integrating real motors (deferred hardware work)

What has to be decided and measured before code is written (items 1–3
are now answered by the wiring plan in `hardware/electrical/`; the motors'
ratings and the mechanics are still open):

1. **Motors, drivers and their interface** (step/direction, UART, I2C…),
   supply voltage and current, microstepping. Chosen: A4988 step/direction,
   12 V, step size MS1–MS3 through the expander; motor ratings unknown.
2. **Available pins.** On the development board IO27 drives the backlight
   (`docs/CYD_CONFIGURATION.md`), so it is not free there; which other pins
   its connectors offer must be read from the board itself. On a resistive
   ESP32-2432S028R with the backlight on IO21 only IO22 and IO27 are freely
   usable outputs (IO35 is input-only); more pins exist only by giving up
   the RGB LED (IO4, IO16, IO17)
   or the serial port. Two step/direction drivers need at least four
   outputs, plus enable. Chosen: STEP/DIR on IO4, IO16, IO17, IO26 (soldered
   taps), I2C on IO21/IO22, the expander's interrupt on IO35.
3. **Step timing.** A step/direction driver needs pulses with stable timing
   up to the chosen speed. An I2C port expander (for example an MCP23017 on
   IO22/IO27) is suitable for enable, direction and slow signals; whether it
   is fast and regular enough for step pulses at the required rate must be
   measured — at 400 kHz one register write takes about 0.1 ms, and bus
   stretching or Wi-Fi activity adds jitter. Drivers with their own motion
   generation (UART/I2C stepper controllers) avoid the problem. Chosen:
   STEP comes only from ESP32 pins; the expander carries ENABLE and MS1–MS3.
4. **Mechanics.** Steps per knob revolution, knob revolutions across the
   screen (gives steps per drawing unit), backlash per axis, the largest
   speed and acceleration that never loses steps, and the true drawing area.

What the software then needs:

* A new `IStepperDriver` implementation and a driver name beside `"none"`
  and `"simulated"` in `MachineProfile::validate()`
  (`core/configuration/settings.cpp`) and `Application::applyMachine()`.
* If step pulses come from a hardware timer or the RMT peripheral, the
  motion task in `firmware/src/main.cpp` is replaced by that timer calling
  `MotionEngine::advance()` (or by a backend that executes whole queued
  moves); the engine's queue, validation and state handling stay as they are.
* Calibration values in the machine profile (`steps_per_unit_*`,
  `calibrated = true`), and backlash compensation, which is shown as
  unavailable today.
* Optional: limit switches or homing through `ISensor`, which would allow
  the position to be validated without the manual origin step.

## Power

`IPowerMonitor` covers battery level, charging, external power, low battery,
sleep and shutdown. Nothing implements it yet. The application refuses sleep
while a drawing is active (`Application::sleepAllowed`), and the display dims
independently of motion.
