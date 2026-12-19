#!/usr/bin/env python3
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory(prefix="usbserial-controls-") as directory:
    executable = Path(directory) / "controls"
    subprocess.run(["cc", "-Wall", "-Wextra", "-Wno-unused-parameter",
                    str(root / "tests/linux-controls.c"), "-o", str(executable)], check=True)
    subprocess.run([executable], check=True)
for flag in ("-D", "-R"):
    for value in ("", "2", "-1", "yes", "00", "1x"):
        result = subprocess.run([root / "usbserial", flag, value], capture_output=True)
        assert result.returncode != 0 and b"requires 0 or 1" in result.stderr, result
    result = subprocess.run([root / "usbserial", flag], capture_output=True)
    assert result.returncode != 0, result
result = subprocess.run([root / "usbserial", "-d", "/usbserial-test-no-device",
                         "-b", "115200", "-D", "0", "-R", "0", "-n"], capture_output=True)
assert result.returncode != 0 and b"Unable to open /usbserial-test-no-device" in result.stdout, result
print("CLI controls PASS: strict values, missing arguments, options after device")
