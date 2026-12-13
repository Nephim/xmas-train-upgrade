"""Windows convenience launcher for a locally built diagnostic. No automatic port selection."""
from pathlib import Path
import subprocess
import sys
import time

import serial
from serial.tools import list_ports

BUILD = Path(__file__).resolve().parent / "build"
FILES = ["0x0", "bootloader/bootloader.bin", "0x8000",
         "partition_table/partition-table.bin", "0x10000", "train_check.bin"]


def main():
    if not all((BUILD / path).is_file() for path in FILES[1::2]):
        sys.exit("Build the diagnostic first. See diagnostic/README.md.")
    tool = [sys.executable, "-m", "esptool", "--chip", "esp32s3"]
    if sys.argv[1:] == ["--check"]:
        subprocess.run(tool + ["image_info", FILES[-1]], cwd=BUILD, check=True)
        return
    if len(sys.argv) != 1:
        sys.exit("Run without arguments for interactive use.")
    print("TRAIN CHECK - this replaces the app on the selected ESP32-S3.")
    print("Before connecting USB: complete the unpowered checks in diagnostic/README.md.")
    print("Unplug the battery at the JST. Switch OFF. Wheels clear. USB only.")
    if input("Type CHECKED after doing this and connecting USB: ").strip() != "CHECKED":
        return
    ports = {p.device.upper(): p for p in list_ports.comports()
             if (p.vid, p.pid) == (0x303A, 0x1001)}
    if not ports:
        sys.exit("No native Espressif USB serial device. Check cable and BOOT instructions.")
    for name, info in ports.items():
        print(name, info.description, info.serial_number or "")
    port = input("Enter the train's COM port to flash it, or Enter to cancel: ").strip().upper()
    if port not in ports:
        return
    subprocess.run(tool + ["--port", port, "--baud", "460800", "write_flash",
                           "--flash_mode", "dio", "--flash_freq", "80m",
                           "--flash_size", "8MB"] + FILES, cwd=BUILD, check=True)
    print("Watching USB. Expect 1 flash and all signals low. Ctrl+C to exit.")
    for _ in range(20):
        time.sleep(0.5)
        try:
            monitor = serial.Serial(port, 115200, timeout=1)
        except serial.SerialException:
            continue
        with monitor:
            while True:
                print(monitor.readline().decode(errors="replace"), end="", flush=True)
    sys.exit("USB did not return. Check the user LED and the port in Device Manager.")


if __name__ == "__main__":
    try:
        main()
    except (KeyboardInterrupt, EOFError):
        pass
    except (serial.SerialException, subprocess.CalledProcessError) as error:
        sys.exit(str(error))
