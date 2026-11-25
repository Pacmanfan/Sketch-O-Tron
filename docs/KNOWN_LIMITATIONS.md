# Sketch-O-Tron V1 — Known Limitations and Deferred Hardware Work

## Not verified

* **Touch accuracy and colours of the physical display.** The owner has
  seen the interface on the board; the touch calibration measured from the
  four corners has not been confirmed in use yet, and colours were not
  checked in detail (`docs/CYD_CONFIGURATION.md`).
* **The Wi-Fi access point from a second device.** It starts and reports its
  address; no phone or computer has joined it yet. The browser interface was
  tested against the simulator (headless Chrome), not against the board.
* **The ST7789 build** (`cyd-st7789`) compiles but has not run on hardware.
  The ST7789 code path itself runs on the capacitive board.
* **Windows/macOS** builds of the simulator were not attempted.

## Limits of the ESP32-2432S028R (no PSRAM)

Measured figures are in `docs/PERFORMANCE.md`.

* Stored artwork is reduced to 160 pixels on the long side; conversions run
  at most 160 pixels wide, 128 while the Wi-Fi access point is on.
* A drawing may have at most 8,000 movements (5,000 with Wi-Fi on). Dense
  raster conversions exceed this at the default detail level and are refused
  with a message that says how to reduce them. Detail levels above 5 give no
  additional resolution on the device; the interface says so.
* Uploads are limited to 192 KB and 320 × 240 pixels; the browser interface
  reduces larger pictures before uploading.
* Previews sent to the browser use 16 grey levels (pure black/white previews
  use 1 bit).
* With Wi-Fi on, free memory is low after a large conversion; a request that
  does not fit is answered with "not enough memory" (HTTP 507) and can be
  repeated.
* The application partition is 2 MB and the firmware uses 1.71 MB of it.

## Software limitations

* **Joining lines.** The stylus cannot lift, so strokes are joined by
  straight (or, in "artistic" mode, curved) lines. In styles with many
  separate strokes (crosshatch, sketch, outline) these lines are a visible
  part of the result. The planner orders strokes to shorten them but does
  not yet route joins along lines that are already drawn.
* **Raster styles draw every scan line**, so even white areas show the
  scan lines. This is inherent to raster drawing on this toy.
* **Estimated drawing time** assumes the uncalibrated default machine
  (4 steps per unit, 90 units/s). It matched a simulated run within 1 %, but
  it says nothing about real motors.
* **Sketch and outline-plus-shading** detect their own edges unless the
  outline density is 60; the "converted image" preview then shows the tone
  image rather than the edges that are drawn. The path preview is always the
  real path.
* **Control sessions** prevent accidental competing commands; they are not
  security. A browser can force a takeover, and an idle session keeps
  control until another one takes it.
* **No real-time clock**: on the device "date added" is unknown and artwork
  is ordered by its identifier.
* **Touch calibration** exists for resistive panels only (Settings, Display);
  it has been tested in the simulator with a simulated panel, not yet by a
  person on the board. **Themes**: one.
* **Importing a job** with the identifier of a stored job replaces it
  (refused only while a drawing runs).
* Settings changed on the touchscreen use fixed step sizes; exact values can
  be entered in the browser.

## Deferred (not part of V1, interfaces are in place)

Physical motor GPIO and drivers; mechanical calibration and backlash
compensation; battery and charging hardware; accelerometer and shake
detection; homing and limit switches; microSD; OTA updates; cloud services;
a mobile app; automatic recovery of an interrupted drawing.

## Information needed next (hardware)

1. Which stepper motors and drivers are available (model, step angle,
   current, interface), and the supply.
2. How the knobs will be coupled (direct, belt, gears) and the resulting
   steps per knob turn; knob turns across the full screen in X and Y.
3. Measured backlash of each axis and the highest speed and acceleration
   that never lose steps.
4. The real drawing area and where the mechanical end stops are.
5. Which pins or bus will drive the motors. On the development
   board IO27 is the backlight, so it is not free; its exact model and free
   pins have to be read from the board. On a resistive ESP32-2432S028R with
   the backlight on IO21 only IO22, IO27 and input-only IO35 are free
   (an MCP23017 I2C expander is being
   considered; whether it can generate step pulses fast and evenly enough
   has to be measured — see `docs/HARDWARE_ABSTRACTION.md`).
6. Whether the picture on the display is correct and touch lands where
   pressed (see `docs/CYD_CONFIGURATION.md`, "Checking a board").
7. Power: battery or mains, and whether battery level must be monitored.
8. The real size of the Etch A Sketch No. 33700 (the downloaded reference
   model measures 227.5 × 186 mm, and its knob spacing of 190.4 mm comes
   from that one model only — measure the toy before designing mounts).
