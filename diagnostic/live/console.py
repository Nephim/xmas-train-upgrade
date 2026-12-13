"""Wired test launcher. Run from TrainUSB.cmd on Windows."""
import subprocess
import sys
import time
from pathlib import Path

import serial
from serial.tools import list_ports

BUILD = Path(__file__).resolve().parent / "build"
FILES = ["0x0", "bootloader/bootloader.bin", "0x8000",
         "partition_table/partition-table.bin", "0x10000", "train_usb.bin"]
TOOL = [sys.executable, "-m", "esptool", "--chip", "esp32s3"]
TESTS = {"wake", "tone", "forward", "reverse", "beep", "kick", "run"}
TESTS.update({"kick2", "kick4", "kick8", "kick20"})
HELP = """Commands (press Enter):
  status    D0 and estimated switched voltage in mV
  arm       allow ONE test for 10 seconds, only when READY
  wake      STBY high for 3 seconds, motor and sound inputs low
  tone      250 ms quiet 1 kHz speaker test
  beep      500 ms louder tone, requires 25 ohms in series
  kick      300 ms forward at 45% duty, only after motor current checks
  kick2 / kick4 / kick8 / kick20   same pulse at 2 / 4 / 8 / 20 kHz
  run       5 s forward at 45% duty, wheels raised, stop if stalled
  forward   160 ms motor pulse at 25% duty
  reverse   160 ms motor pulse at 25% duty (alias back)
  Reports show pads in A1 A2 B1 B2 order. P means both levels seen.
  stop      disarm       help      show commands       quit      exit
  SPACE or ! stops immediately without Enter. Keep the physical switch handy.
  No motion sensor. STOP cuts drive, wheels may coast. -1 means no reading."""


def select_port():
    ports = {p.device.upper(): p for p in list_ports.comports()
             if (p.vid, p.pid) == (0x303A, 0x1001)}
    if not ports:
        sys.exit("No native Espressif USB serial device. Check cable and BOOT instructions.")
    for name, info in ports.items():
        print(name, info.description, info.serial_number or "")
    port = input("Train COM port (blank cancels): ").strip().upper()
    if port not in ports:
        sys.exit("Cancelled.")
    return port


def console(link):
    import msvcrt
    print(HELP)
    print("Leave the switch OFF until WAIT_RUN appears. Then switch ON for READY.")
    line = ""
    last_state = None
    boot = None
    pending = bytearray()
    started = time.monotonic()
    last_packet = None
    requested = False
    next_ping = 0
    show_read = False
    skip_key = False
    link.write(b"!\n")
    try:
        while True:
            now = time.monotonic()
            if now >= next_ping:
                # Ask for a response in the same transfer. Do not rely on
                # unsolicited 500 ms samples arriving individually on Windows.
                link.write(b".\nstatus\n")
                next_ping = now + .1
            pending.extend(link.read(min(1024, link.in_waiting)))
            while b"\n" in pending:
                raw, _, pending = pending.partition(b"\n")
                msg = raw.decode(errors="replace").strip()
                if not msg.startswith("TRAIN-USB "):
                    if any(s in msg for s in ("Guru Meditation", "Backtrace:", "Brownout",
                                              "abort()", "assert failed", "ESP_ERROR_CHECK failed")):
                        print("\n" + msg)
                    continue
                parts = msg.split(" | ")
                if len(parts) != 4 or parts[3] not in ("STBY=0", "STBY=1"):
                    continue
                last_packet = now
                requested = False
                state = parts[1]
                fields = dict(x.split("=", 1) for x in parts[2].split() if "=" in x)
                current = fields.get("boot")
                restarted = current and boot and current != boot
                if current:
                    boot = current
                is_read = parts[0] == "TRAIN-USB READ"
                regular = is_read or parts[0] == "TRAIN-USB SAMPLE"
                if restarted or state != last_state or not regular or (show_read and is_read):
                    print("\r" + " " * 22 + "\r" + msg)
                    if restarted:
                        print("Controller restarted (" + fields.get("reset", "unknown") +
                              "). Switch OFF. Stop testing and save this log.")
                        line = ""
                    elif state == "NEED_OFF" and last_state not in (None, "NEED_OFF"):
                        print("OFF check required again. Switch OFF and wait for WAIT_RUN.")
                        line = ""
                    elif fields.get("guard") == "heartbeat" and state in ("CHECK_RUN", "COOLDOWN"):
                        print("Heartbeat paused. Disarmed. Wait for READY before arming again.")
                        line = ""
                    last_state = state
                    print("> " + line, end="", flush=True)
                if is_read:
                    show_read = False
            if len(pending) > 4096:
                pending.clear()
            quiet = now - (started if last_packet is None else last_packet)
            if quiet >= 4:
                reason = ("No interactive firmware reply received." if last_packet is None
                          else "The train answered once or more, then USB reports stopped.")
                sys.exit(reason + " Switch OFF. Close other monitors and check the wired test guide.")
            if quiet >= 1.5 and not requested:
                # Disarm before requesting a fresh report. Never replay a test.
                link.write(b"!\nstatus\n")
                requested = True
                last_state = None
                line = ""
                print("\nUSB reports paused. STOP and status requested.")
            if not msvcrt.kbhit():
                time.sleep(.01)
                continue
            key = msvcrt.getwch()
            if skip_key:
                skip_key = False
                continue
            if key in ("\x00", "\xe0"):
                skip_key = True
                continue
            if key in (" ", "!", "\x1b"):
                link.write(b"!\n")
                line = ""
                print("\nSTOP requested")
            elif key in ("\r", "\n"):
                print()
                cmd, line = line.lower(), ""
                if cmd == "back":
                    cmd = "reverse"
                if cmd == "quit":
                    return
                if cmd == "help":
                    print(HELP)
                elif (cmd in TESTS or cmd == "arm") and (
                    last_packet is None or quiet >= 1.5 or
                    last_state != ("READY" if cmd == "arm" else "ARMED")
                ):
                    link.write(b"!\n")
                    print("Blocked. Wait for READY, enter arm, then wait for ARMED.")
                elif cmd in TESTS or cmd in ("arm", "status", "stop"):
                    if cmd == "status":
                        show_read = True
                    if cmd != "status":
                        last_state = None
                    link.write((cmd + "\n").encode("ascii"))
                elif cmd:
                    link.write(b"!\n")
                    print("Unknown command. Disarmed.")
                print("> ", end="", flush=True)
            elif key == "\b" and line:
                line = line[:-1]
                print("\b \b", end="", flush=True)
            elif key.isprintable() and len(line) < 20:
                line += key
                print(key, end="", flush=True)
    finally:
        if link.is_open:
            link.write(b"!\n")


def main():
    if sys.argv[1:] == ["--check"]:
        subprocess.run(TOOL + ["image_info", FILES[-1]], cwd=BUILD, check=True)
        return
    print("TRAIN USB | 1 = flash interactive image | 2 = open console only")
    choice = input("Select 1 or 2 (blank cancels): ").strip()
    if choice == "1":
        if not all((BUILD / path).is_file() for path in FILES[1::2]):
            sys.exit("Build diagnostic/live first. See live/README.md.")
        print("Switch OFF. Close any other monitor. On an already checked train the battery may stay connected.")
        port = select_port()
        if input("Type FLASH to replace the application on " + port + ": ") != "FLASH":
            return
        subprocess.run(TOOL + ["--port", port, "--baud", "460800", "write_flash",
                               "--flash_mode", "dio", "--flash_freq", "80m",
                               "--flash_size", "8MB"] + FILES, cwd=BUILD, check=True)
        print("Flashed. Leave the switch OFF. If both cables are connected, leave them in place.")
        print("If the pack is unplugged, disconnect USB, connect the battery, then reconnect USB.")
        print("Run TrainUSB.cmd again and select 2. Keep wheels raised.")
    elif choice == "2":
        print("Only for the interactive train firmware. Switch OFF. Battery and USB connected.")
        print("Raise wheels, clear gears, check the speaker resistor and motor isolation.")
        print("Never switch ON with USB alone. The console cannot detect a missing battery.")
        port = select_port()
        if input("Type BATTERY to confirm the pack is connected and switch OFF: ") != "BATTERY":
            return
        with serial.Serial(port, 115200, timeout=0, write_timeout=.2) as link:
            console(link)
        print("Switch OFF, then unplug USB and the battery.")


if __name__ == "__main__":
    try:
        main()
    except (KeyboardInterrupt, EOFError):
        print("\nSwitch OFF.")
    except (serial.SerialException, subprocess.CalledProcessError) as error:
        sys.exit("Switch OFF. " + str(error))
