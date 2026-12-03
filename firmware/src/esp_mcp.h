// Sketch-O-Tron firmware — V3 motor output on the ESP32 (ADR-000209).
//
// Wires the portable V3 backend (core/hal/mcp23017.*, core/motion/step_executor.*,
// core/motion/mcp_stepper.*) to the board:
//   * I2C at SOT_MOTOR_I2C_HZ (400 kHz) on SOT_MOTOR_SDA/SCL (IO21/IO22, connector
//     P3), with bus recovery when SDA is held low at start-up;
//   * the step execution task "sot-step": core 1, priority 5 (above the 1 ms
//     motion task at 3 and the UI loop at 1; Wi-Fi runs on core 0). It sleeps
//     until a hardware timer alarm just before the next deadline, then spins the
//     last few microseconds and calls StepExecutor::service(). Deadlines are
//     absolute, so nothing drifts.
//   * the serial-console commands of the V3 checks (firmware/mcp_check.py).
#pragma once
#include <string>

#include "hal/hal.h"

// Starts the bus and the execution task. Returns the driver for
// Platform::hardwareStepper, or nullptr when this board has no motor bus
// (board.h SOT_MOTOR_BUS, capacitive variant). The chip itself is probed when
// the "mcp23017" machine profile initializes the driver.
sot::IStepperDriver* mcpMotorBegin();

// Serial console (one command per call; the caller holds the application lock):
//   i2cscan                                    addresses answering on the motor bus
//   i2cdiag                                    bring-up: each line's pull-up (read against the
//       ESP32's weak pull-down and pull-up) and rise time, the address probe
//       (also with SDA/SCL exchanged; ESP-IDF probes at 100 kHz), register reads
//       at 100, 200, 300 and 400 kHz, and a verdict (one "i2cdiag {json}" line)
//   mcp                                        state of the output, executor statistics (JSON)
//   mcptest <rate> <seconds> [x|y|xy|alt] [model]
//       a repeatable pulse train through the executor (drivers stay disabled);
//       prints one "mcptest {json}" line when done. "model" replaces the chip by
//       the register model with its modeled bus time, to measure the scheduling
//       on a board without the MCP23017. Timestamps are taken around each I2C
//       transaction on the CYD; they are not logic-analyzer measurements.
// Returns false when `cmd` is not one of these.
bool mcpConsole(const std::string& cmd, bool motionIdle);
