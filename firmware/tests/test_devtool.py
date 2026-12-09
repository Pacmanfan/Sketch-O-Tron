"""Tests of firmware/devtool.py's handling of the serial port's DTR and RTS
lines (SOT-DIAG-002, REQ-CHAT-20261206-003).

The ESP32's automatic reset circuit restarts the chip when DTR is released
while RTS is asserted. The tool used to do exactly that on every open, and so
ended a drawing. No board is used here: FakeSerial drives the two lines in the
order pyserial 3.5 and Linux do (serialposix.Serial.open(): the kernel asserts
both in one request, then pyserial applies its `dtr` setting, then its `rts`
setting; a close with HUPCL releases both in one request), and Board restarts
whenever the lines pass through the reset state.

Run: python3 -m unittest discover -s firmware/tests -v
(firmware/build_check.py runs them before it builds the firmware.)
"""
import contextlib
import io
import json
import os
import re
import sys
import unittest
from unittest import mock

HERE = os.path.dirname(os.path.abspath(__file__))
FIRMWARE = os.path.dirname(HERE)
sys.path.insert(0, FIRMWARE)

import devtool  # noqa: E402

BOOT_TEXT = (b"ets Jul 29 2019 12:21:46\r\n\r\nrst:0x1 (POWERON_RESET),boot:0x13 (SPI_FAST_FLASH_BOOT)\r\n"
             b"storage: LittleFS mounted, 4096 of 1507328 bytes used\r\nready: Sketch-O-Tron\r\n")
CLOSED, OPEN, RESET, BOOTLOADER = (False, False), (True, True), (False, True), (True, False)
OPEN_PORT = devtool.open_port   # the tool's own; the tests replace the module's with a rig's


def status(job="empty", motion="idle", processing=False):
    return {"job": {"state": job, "name": "F-1 Jet", "progress": {"percent": 42}},
            "motion": {"state": motion}, "workspace": {"processing": processing}}


class Board:
    """The board as the tool meets it: it restarts when the lines hold EN low,
    prints its start-up text when EN is let go, and answers the console."""

    def __init__(self, state=None, answers=True):
        self.state = state or status()
        self.answers = answers
        self.restarts = 0
        self.picture = "converted"      # something held in RAM only
        self.out = b""                  # printed, not read yet
        self.commands = []
        self.en = True

    def lines(self, dtr, rts):
        held = devtool.line_state(dtr, rts) == "reset"
        if held and self.en:            # EN falls: whatever the board was doing is gone
            self.restarts += 1
            self.picture = None
            self.out = b""
        if not held and not self.en:    # EN rises: the chip starts
            self.out += BOOT_TEXT
        self.en = not held

    def receive(self, data):
        for line in data.decode().splitlines():
            self.commands.append(line)
            if not self.answers:
                continue
            if line == "api GET /status":
                self.out += b"200 " + json.dumps(self.state).encode() + b"\n"
            elif line == "api GET /artworks":
                self.out += b'200 {"artworks":[]}\n'
            elif line == "api GET /profiles":
                self.out += b'200 {"profiles":[]}\n'
            elif line.startswith("api "):
                self.out += b"200 {}\n"
            elif line == "heap":
                self.out += b"heap free 90000 largest 60000 min 50000 | internal free 1 largest 1 min 1\n"
            else:
                self.out += b"ok\n"


class FakeSerial:
    """pyserial's Serial as far as the tool uses it. `line_log` is every state
    the two lines went through, as (dtr asserted, rts asserted)."""

    def __init__(self, board):
        self.board = board
        self.port = self.baudrate = self.timeout = None
        self._dtr = self._rts = True    # pyserial's defaults
        self.is_open = False
        self.line_log = [CLOSED]

    def _lines(self, dtr, rts):
        if (dtr, rts) != self.line_log[-1]:
            self.line_log.append((dtr, rts))
            self.board.lines(dtr, rts)

    @property
    def dtr(self):
        return self._dtr

    @dtr.setter
    def dtr(self, value):
        self._dtr = value
        if self.is_open:
            self._lines(value, self.line_log[-1][1])

    @property
    def rts(self):
        return self._rts

    @rts.setter
    def rts(self, value):
        self._rts = value
        if self.is_open:
            self._lines(self.line_log[-1][0], value)

    def open(self):
        self.is_open = True
        self._lines(True, True)                         # the kernel: both asserted, one request
        self._lines(self._dtr, self.line_log[-1][1])    # pyserial: _update_dtr_state() ...
        self._lines(self.line_log[-1][0], self._rts)    # ... and only then _update_rts_state()
        # (pyserial also empties the input here; a board that is restarting has printed nothing yet)

    def close(self):
        self.is_open = False
        self._lines(False, False)                       # HUPCL: both released, one request

    def read(self, n):
        data, self.board.out = self.board.out[:n], self.board.out[n:]
        return data

    def write(self, data):
        self.board.receive(data)

    def reset_input_buffer(self):
        self.board.out = b""

    def states(self):
        return [devtool.line_state(d, r) for d, r in self.line_log]


class Rig:
    """One board, the ports opened on it, and devtool.open_port replaced by a fake of pyserial."""

    def __init__(self, state=None, answers=True):
        self.board = Board(state, answers)
        self.ports = []
        rig = self

        class Module:   # stands in for the `serial` module
            @staticmethod
            def Serial():
                rig.ports.append(FakeSerial(rig.board))
                return rig.ports[-1]

        self.module = Module

    def opener(self, port):
        return OPEN_PORT(port, serial_module=self.module)

    def old_opener(self, port):
        """How the tool opened the port until 2026-12-06."""
        s = self.module.Serial()
        s.port, s.baudrate, s.timeout = port, 115200, 0.05
        s.dtr = False
        s.rts = False
        s.open()
        return s

    def log(self):
        """Every line state on the board's port, over all opens."""
        return [st for p in self.ports for st in p.line_log]


class DevtoolCase(unittest.TestCase):
    def setUp(self):
        self.sleeps = []
        patches = [mock.patch.object(devtool.time, "sleep", side_effect=self.sleeps.append),
                   mock.patch.object(devtool, "STATUS_TIMEOUT_S", 0.05)]
        for p in patches:
            p.start()
            self.addCleanup(p.stop)

    def rig(self, state=None, answers=True):
        r = Rig(state, answers)
        p = mock.patch.object(devtool, "open_port", r.opener)
        p.start()
        self.addCleanup(p.stop)
        return r

    def run_main(self, *argv):
        out = io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(out):
            try:
                code = devtool.main(list(argv))
            except SystemExit as e:
                code = e.code
        return code, out.getvalue()


class LineHandling(DevtoolCase):
    def test_reset_circuit(self):
        self.assertEqual(devtool.line_state(True, True), "run")
        self.assertEqual(devtool.line_state(False, False), "run")
        self.assertEqual(devtool.line_state(False, True), "reset")
        self.assertEqual(devtool.line_state(True, False), "bootloader")

    def test_open_asserts_both_lines_and_nothing_else(self):
        r = self.rig()
        port = devtool.open_port("/dev/ttyFAKE")
        self.assertEqual(port.line_log, [CLOSED, OPEN])
        self.assertEqual((port.port, port.baudrate, port.dtr, port.rts), ("/dev/ttyFAKE", 115200, True, True))
        self.assertEqual(r.board.restarts, 0)

    def test_the_old_open_restarted_the_board(self):
        # The defect: dtr = False and rts = False before open(). pyserial applies DTR first, so DTR is
        # released while RTS is still asserted. The model has to show it, or it proves nothing above.
        r = self.rig()
        port = r.old_opener("/dev/ttyFAKE")
        self.assertEqual(port.line_log, [CLOSED, OPEN, RESET, CLOSED])
        self.assertEqual(r.board.restarts, 1)
        self.assertIsNone(r.board.picture)

    def test_connecting_and_closing_leave_the_board_running(self):
        r = self.rig()
        for _ in range(8):
            dev = devtool.Device()
            self.assertFalse(dev.restarted)
            self.assertTrue(dev.cmd("heap", timeout=0.05).startswith("heap free"))
            dev.close()
        self.assertEqual(r.log(), [CLOSED, OPEN, CLOSED] * 8)
        self.assertEqual(r.board.restarts, 0)
        self.assertEqual(r.board.picture, "converted")

    def test_reset_is_one_pulse_on_dtr_with_rts_asserted(self):
        r = self.rig()
        during = []
        devtool.time.sleep.side_effect = lambda s: during.append((s, r.ports[-1].line_log[-1]))
        dev = devtool.Device(reset=True)
        self.assertEqual(dev.s.line_log, [CLOSED, OPEN, RESET, OPEN])
        self.assertEqual(during, [(devtool.RESET_PULSE_S, RESET)])     # EN is low for the whole pulse
        self.assertNotIn("bootloader", dev.s.states())                 # IO0 never low: the firmware starts
        self.assertEqual(r.board.restarts, 1)
        self.assertIn("ready:", dev.read_for(0.05, until=b"ready:"))   # the start-up text is not thrown away

    def test_reset_starts_the_firmware_from_any_line_state(self):
        for start in (OPEN, CLOSED, RESET, BOOTLOADER):
            with self.subTest(start=start):
                r = Rig()
                port = FakeSerial(r.board)
                port.open()
                port.dtr, port.rts = start
                r.board.restarts, mark = 0, len(port.line_log)
                dev = devtool.Device(opener=lambda _p: port)
                dev.reset()
                self.assertNotIn("bootloader", port.states()[mark:])
                self.assertEqual(port.states()[-2:], ["reset", "run"])
                self.assertEqual(port.line_log[-1], OPEN)
                self.assertEqual(r.board.restarts, 0 if start == RESET else 1)   # held in reset already: let go once

    def test_a_restart_caused_by_the_open_is_noticed(self):
        r = self.rig()
        dev = devtool.Device(opener=r.old_opener)
        self.assertTrue(dev.restarted)
        lines = []
        devtool.busy(dev, out=lines.append)
        self.assertIn("THE BOARD RESTARTED WHEN THE PORT WAS OPENED", lines[0])

    def test_open_port_with_pyserial_itself(self):
        # The real library on a pseudo-terminal (no modem lines there: this checks the calls, not the lines).
        try:
            import pty
            import serial  # noqa: F401
        except ImportError:
            self.skipTest("pyserial or pty is not available")
        master, slave = pty.openpty()
        try:
            port = OPEN_PORT(os.ttyname(slave))
            self.assertTrue(port.is_open and port.dtr and port.rts)
            self.assertEqual((port.baudrate, port.timeout), (115200, 0.05))
            dev = devtool.Device(opener=lambda _p: port)
            os.write(master, b"heap free 1 largest 1 min 1\n")
            self.assertEqual(dev.read_for(1, until=b"\n").strip(), "heap free 1 largest 1 min 1")
            dev.close()
            self.assertFalse(port.is_open)
        finally:
            os.close(master)
            os.close(slave)

    def test_the_lines_are_driven_in_one_place(self):
        # No other board script opens the port or touches DTR/RTS itself, and DTR is released only in reset().
        for name in sorted(os.listdir(FIRMWARE)):
            if not name.endswith(".py"):
                continue
            with open(os.path.join(FIRMWARE, name)) as f:
                text = f.read()
            if name != "devtool.py":
                self.assertIsNone(re.search(r"\bserial\.Serial\b|\.(dtr|rts)\s*=|\bimport serial\b", text), name)
                continue
            self.assertEqual(re.findall(r"\.(dtr|rts) = (True|False)", text),
                             [("dtr", "True"), ("rts", "True"),                       # open_port()
                              ("rts", "True"), ("dtr", "False"), ("dtr", "True")])    # Device.reset()


class InUse(DevtoolCase):
    def test_what_counts_as_in_use(self):
        for job in ("empty", "completed", "stopped", "fault", "interrupted"):
            self.assertEqual(devtool.in_use(status(job)), [], job)
        for job in ("importing", "processing", "prepared", "ready", "running", "paused", "something new"):
            self.assertEqual(devtool.in_use(status(job)), ["job " + job])
        for motion in ("idle", "uninitialized", "fault"):
            self.assertEqual(devtool.in_use(status(motion=motion)), [], motion)
        for motion in ("running", "pausing", "paused", "stopping"):
            self.assertEqual(devtool.in_use(status(motion=motion)), ["motion " + motion])
        self.assertEqual(devtool.in_use(status(processing=True)), ["processing"])
        self.assertEqual(devtool.in_use(status("running", "running", True)), ["job running", "motion running", "processing"])
        # What is not known to be idle is in use.
        self.assertEqual(devtool.in_use(None), ["no answer"])
        self.assertEqual(devtool.in_use("garbled"), ["no answer"])
        self.assertEqual(devtool.in_use({}), ["job state unknown", "motion state unknown", "processing unknown"])

    def test_busy_reports_with_an_exit_code_and_leaves_the_board_running(self):
        for state, answers, code, text in ((status(), True, 0, "idle | job empty"),
                                           (status("running", "running"), True, 1, "IN USE (job running, motion running) | job running 'F-1 Jet' 42%"),
                                           (status("ready"), True, 1, "IN USE (job ready)"),
                                           (status(processing=True), True, 1, "IN USE (processing)"),
                                           (status(), False, 2, "NO ANSWER")):
            with self.subTest(text=text):
                r = self.rig(state, answers)
                got, out = self.run_main("busy")
                self.assertEqual(got, code, out)
                self.assertIn(text, out)
                self.assertIn("no restart seen on open", out)
                self.assertEqual(len(out.strip().splitlines()), 1)
                self.assertEqual(r.board.commands, ["api GET /status"])
                self.assertEqual(r.log(), [CLOSED, OPEN, CLOSED])
                self.assertEqual(r.board.restarts, 0)


class Commands(DevtoolCase):
    def test_cmd_and_api_leave_the_board_running(self):
        r = self.rig(status("running", "running"))
        self.assertEqual(self.run_main("cmd", "heap")[0], 0)
        code, out = self.run_main("api", "GET", "/status")
        self.assertEqual(code, 0)
        self.assertIn('"state": "running"', out)
        self.assertNotIn("reset", [devtool.line_state(d, t) for d, t in r.log()])
        self.assertEqual(r.board.restarts, 0)
        self.assertEqual(r.board.picture, "converted")

    def test_restarting_commands_refuse_while_the_board_is_in_use(self):
        for state, answers in ((status("running", "running"), True), (status("paused"), True), (status("ready"), True),
                               (status(processing=True), True), (status(), False)):
            for argv in (("boot", "0.05"), ("bench",), ("dense", "nowifi")):
                with self.subTest(state=state, answers=answers, argv=argv):
                    r = self.rig(state, answers)
                    code, out = self.run_main(*argv)
                    self.assertEqual(code, 3, out)
                    self.assertIn("NOT RESTARTED: the board " + ("is in use (" if answers else "does not answer."), out)
                    self.assertIn("--force", out)
                    self.assertEqual(r.board.commands, ["api GET /status"])
                    self.assertEqual(r.log(), [CLOSED, OPEN, CLOSED])
                    self.assertEqual(r.board.restarts, 0)

    def test_restarting_commands_restart_an_idle_board_once(self):
        for argv in (("boot", "0.05"), ("bench",), ("dense", "nowifi")):
            with self.subTest(argv=argv):
                r = self.rig(status("completed"))
                code, out = self.run_main(*argv)
                self.assertEqual(code, 0, out)
                self.assertEqual(r.board.commands[0], "api GET /status")    # asked before the restart
                self.assertEqual(r.log()[:4], [CLOSED, OPEN, RESET, OPEN])
                self.assertEqual(r.board.restarts, 1)
        self.assertIn("rst:0x1", self.run_main("boot", "0.05")[1])            # boot prints the start-up text

    def test_force_restarts_a_board_in_use(self):
        r = self.rig(status("running", "running"))
        code, out = self.run_main("boot", "0.05", "--force")
        self.assertEqual(code, 0, out)
        self.assertEqual(r.board.commands, [])                               # not asked
        self.assertEqual(r.log(), [CLOSED, OPEN, RESET, OPEN])
        self.assertEqual(r.board.restarts, 1)

    def test_fresh_raises_for_scripts(self):
        r = self.rig(status("running", "running"))
        with self.assertRaises(devtool.BoardInUse) as e:
            devtool.fresh()
        self.assertEqual(str(e.exception), "job running, motion running")
        self.assertEqual(r.board.restarts, 0)
        dev = devtool.fresh(force=True)
        self.assertIn("ready:", dev.boot_log)
        self.assertEqual(r.board.restarts, 1)


class Libraries(DevtoolCase):
    """`boot` says which libraries the firmware that started was built with,
    and warns when they are not the device's (ADR-000225: `pio run -t upload`
    always writes the firmware with the shipped ones)."""
    READY = "ready: free heap 139404, largest block 57332, min free 107884, loop stack never used 5236 of 8192"

    def test_the_name_is_read_from_the_ready_line(self):
        for name in ("stock", "all", "fat-sector+bt+lwip-windows+sockets+timer-stack+event-stack", "bt+other"):
            self.assertEqual(devtool.libraries_named("storage: LittleFS mounted\r\n" + self.READY + ", libraries " + name + "\r\n"), name)
        self.assertEqual(devtool.libraries_named(self.READY + "\r\n"), "")            # a firmware from before it named them
        self.assertEqual(devtool.libraries_named("ready: Sketch-O-Tron\r\n"), "")
        self.assertIsNone(devtool.libraries_named("rst:0x1 (POWERON_RESET)\r\nGuru Meditation Error\r\n"))
        # a board that started twice within the log: the firmware running now counts
        twice = self.READY + ", libraries all\r\nrst:0xc (SW_CPU_RESET)\r\n" + self.READY + ", libraries stock\r\n"
        self.assertEqual(devtool.libraries_named(twice), "stock")

    def test_a_board_with_other_libraries_is_warned_about(self):
        log = self.READY + ", libraries all\r\n"
        self.assertEqual(devtool.library_check(log, "all"), (False, "libraries: `all`, as the device's firmware is to have (firmware/device_libraries.txt)"))
        warned, line = devtool.library_check(log, "stock")
        self.assertTrue(warned)
        self.assertTrue(line.startswith("WARNING: this board runs a firmware built with the libraries `all`; the device's firmware is to have `stock`"))
        self.assertIn("sdk_build.py upload", line)
        warned, line = devtool.library_check(self.READY + ", libraries stock\r\n", "all")   # after `pio run -t upload`
        self.assertTrue(warned)
        self.assertIn("libraries `stock`; the device's firmware is to have `all`", line)

    def test_what_cannot_be_checked_is_said_and_never_passed(self):
        for log, accepted, problem, expect in ((self.READY + "\r\n", "stock", None, "does not name its libraries"),
                                               ("rst:0x1\r\n", "stock", None, "the log has no `ready:` line"),
                                               (self.READY + ", libraries stock\r\n", None, "the file is missing", "the file is missing")):
            warned, line = devtool.library_check(log, accepted, problem)
            self.assertTrue(warned, line)
            self.assertTrue(line.startswith("WARNING:"), line)
            self.assertIn(expect, line)

    def test_the_accepted_set_comes_from_the_repositorys_file(self):
        accepted, problem = devtool.accepted_libraries()
        self.assertIsNone(problem)
        self.assertEqual(accepted, "all")                # ADR-000225: the set the owner accepted on 2026-12-08
        accepted, problem = devtool.accepted_libraries(os.path.join(HERE, "no-such-file.txt"))
        self.assertIsNone(accepted)
        self.assertIn("cannot be read", problem)

    def test_boot_ends_with_the_line(self):
        self.rig(status("completed"))
        code, out = self.run_main("boot", "0.05")       # the rig's board is a firmware from before
        self.assertEqual(code, 0, out)
        self.assertIn("ready: Sketch-O-Tron", out)
        self.assertTrue(out.rstrip().splitlines()[-1].startswith("WARNING: this firmware does not name its libraries"), out)
        # the repository's file names `all` (the owner's decision of 2026-12-08): a board
        # with the shipped libraries, as after `pio run -t upload`, is the one warned about
        for name, expect in (("all", "libraries: `all`, as the device's firmware is to have"),
                             ("stock", "WARNING: this board runs a firmware built with the libraries `stock`; "
                                       "the device's firmware is to have `all`")):
            text = BOOT_TEXT.replace(b"ready: Sketch-O-Tron", (self.READY + ", libraries " + name).encode())
            with mock.patch(__name__ + ".BOOT_TEXT", text):
                self.rig(status("completed"))
                code, out = self.run_main("boot", "0.05")
            self.assertEqual(code, 0, out)               # a warning: the board did start
            self.assertTrue(out.rstrip().splitlines()[-1].startswith(expect), out)


if __name__ == "__main__":
    unittest.main()
