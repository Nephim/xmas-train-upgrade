"""Install the complete local ESP-IDF production build, including audio."""
from pathlib import Path
import subprocess
import sys

from serial.tools import list_ports

build = Path(__file__).resolve().parent / "build"
args = build / "flash_args"
if not args.is_file():
    sys.exit("Run idf.py build in firmware first.")
files = [build / line.split()[1] for line in args.read_text().splitlines()
         if line.startswith("0x")]
if {p.name for p in files} != {"xmas_train.bin", "audio.bin", "bootloader.bin",
                               "partition-table.bin"} or not all(p.is_file() for p in files):
    sys.exit("Incomplete production build. Rebuild firmware first.")
tool = [sys.executable, "-m", "esptool", "--chip", "esp32s3"]
subprocess.run(tool + ["image_info", "xmas_train.bin"], cwd=build, check=True)
print("Production firmware and audio are present.")
if sys.argv[1:] == ["--check"]:
    sys.exit(0)
ports = {p.device.upper() for p in list_ports.comports()
         if (p.vid, p.pid) == (0x303A, 0x1001)}
if not ports:
    sys.exit("No native Espressif USB serial device found.")
print("Switch OFF. Close TrainUSB. Leave wheels raised. Ports", *sorted(ports))
port = input("Train COM port (blank cancels): ").strip().upper()
if port not in ports or input("Type FLASH to replace the diagnostic on " + port + ": ") != "FLASH":
    sys.exit("Cancelled.")
subprocess.run(tool + ["--port", port, "--baud", "460800", "write_flash",
                       "@flash_args"], cwd=build, check=True)
print("Flash complete. Unplug USB before switching ON. Connect to XmasTrain.")
