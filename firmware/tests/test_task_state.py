"""Tests of firmware/src/task_state.cpp: rand() and srand() for the whole
firmware, with no state per task (REQ-CHAT-20261206-014).

The C library's rand() makes 24 bytes for a task at that task's first call
and keeps them as long as the task lives. On the board such a block, made by
the TCP library's task while a browser had the page open, lay between the
heap's two large free areas for the rest of the boot. The firmware's own
definitions take the library's place for every caller in the image. Here
they are compiled on the host: they ask the heap for nothing (the object
file refers to no allocation function at all), give numbers in rand()'s
range, and repeat a sequence after srand(), which a program may rely on.

On the device the image is checked after a build: `nm firmware.elf` shows
`rand` in task_state.cpp (docs/BUILD_AND_TEST.md).

Run: python3 -m unittest discover -s firmware/tests -v
"""
import os
import shutil
import subprocess
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
SOURCE = os.path.join(os.path.dirname(HERE), "src", "task_state.cpp")

MAIN = r"""
#include <stdio.h>
#include <stdlib.h>
int main() {
    srand(7);
    int a[64], zeros = 0, same = 0;
    for (int i = 0; i < 64; i++) {
        a[i] = rand();
        if (a[i] < 0 || a[i] > RAND_MAX) return 2;
        if (a[i] == 0) zeros++;
        if (i && a[i] == a[i - 1]) same++;
    }
    srand(7);
    for (int i = 0; i < 64; i++) if (rand() != a[i]) return 3;
    srand(0);                       // must not stick at one value
    int b = rand(), c = rand();
    if (b == c) return 4;
    printf("%d %d\n", zeros, same);
    return 0;
}
"""


@unittest.skipUnless(shutil.which("g++") and shutil.which("nm"), "no host compiler")
class TaskState(unittest.TestCase):
    def build(self, tmp):
        obj = os.path.join(tmp, "task_state.o")
        subprocess.run(["g++", "-std=c++17", "-Wall", "-Wextra", "-Werror", "-O1", "-c", SOURCE, "-o", obj], check=True, capture_output=True)
        return obj

    def test_rand_and_srand_are_the_firmwares_and_ask_the_heap_for_nothing(self):
        with tempfile.TemporaryDirectory() as tmp:
            obj = self.build(tmp)
            names = subprocess.run(["nm", obj], check=True, capture_output=True, text=True).stdout.split("\n")
            defined = {line.split()[-1] for line in names if " T " in line}
            self.assertEqual(defined, {"rand", "srand"})          # C names, for every caller in the image
            undefined = {line.split()[-1] for line in names if line.strip().startswith("U ")}
            for name in undefined:
                self.assertFalse(any(k in name for k in ("alloc", "_Znw", "_Zna", "_reent", "impure")),
                                 "task_state.cpp must not allocate or use per-task state: it refers to %s" % name)

    def test_the_numbers_are_in_range_and_a_seed_repeats_them(self):
        with tempfile.TemporaryDirectory() as tmp:
            obj = self.build(tmp)
            main = os.path.join(tmp, "main.cpp")
            with open(main, "w") as f:
                f.write(MAIN)
            exe = os.path.join(tmp, "t")
            subprocess.run(["g++", "-std=c++17", main, obj, "-o", exe], check=True, capture_output=True)
            ran = subprocess.run([exe], capture_output=True, text=True)
            self.assertEqual(ran.returncode, 0, "rand()/srand() of the firmware: exit code %d" % ran.returncode)
            zeros, same = (int(v) for v in ran.stdout.split())
            self.assertEqual(zeros, 0)
            self.assertEqual(same, 0)


if __name__ == "__main__":
    unittest.main()
