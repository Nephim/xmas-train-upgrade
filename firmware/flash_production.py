"""Interactive production flasher for North Pole Railway (ESP32-S3)."""
from pathlib import Path
import os
import subprocess
import sys

from serial.tools import list_ports

try:
    import msvcrt
except ImportError:
    msvcrt = None

# Enable ANSI colors on Windows 10/11 terminals.
if os.name == "nt":
    os.system("")

RESET = "\033[0m"
BOLD = "\033[1m"
DIM = "\033[2m"
GREEN = "\033[32m"
YELLOW = "\033[33m"
CYAN = "\033[36m"
RED = "\033[31m"

build = Path(__file__).resolve().parent / "build"
args_file = build / "flash_args"
tool = [sys.executable, "-m", "esptool", "--chip", "esp32s3"]


def verify_build() -> tuple[int, int]:
    if not args_file.is_file():
        sys.exit(f"{RED}Build missing.{RESET} Run `idf.py build` in firmware/ first.")
    files = [
        build / line.split()[1]
        for line in args_file.read_text().splitlines()
        if line.startswith("0x")
    ]
    names = {p.name for p in files}
    expected = {"xmas_train.bin", "audio.bin", "bootloader.bin", "partition-table.bin"}
    if names != expected or not all(p.is_file() for p in files):
        sys.exit(f"{RED}Incomplete production build.{RESET} Rebuild firmware first.")
    root = build.parent
    inputs = [p for p in (root / "main").iterdir() if p.is_file()]
    inputs += [root / "CMakeLists.txt", root / "partitions.csv", root / "sdkconfig.defaults"]
    for image, sources in [("xmas_train.bin", inputs), ("audio.bin", (root / "data").iterdir())]:
        built = (build / image).stat().st_mtime_ns
        for source in sources:
            if source.stat().st_mtime_ns > built:
                sys.exit(f"{source.name} is newer than {image}. Run idf.py build before flashing.")
    res = subprocess.run(
        tool + ["image_info", "xmas_train.bin"],
        cwd=build,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
    )
    if res.returncode != 0:
        print(res.stdout)
        sys.exit(f"{RED}Firmware image verification failed.{RESET}")
    app_kb = (build / "xmas_train.bin").stat().st_size // 1024
    audio_kb = (build / "audio.bin").stat().st_size // 1024
    return app_kb, audio_kb


def find_ports():
    all_ports = sorted(list_ports.comports(), key=lambda p: p.device)
    xiao = [p for p in all_ports if (p.vid, p.pid) == (0x303A, 0x1001)]
    return xiao, all_ports


def pick_port_interactive(app_kb: int, audio_kb: int):
    idx = 0
    show_all = False
    while True:
        xiao, all_ports = find_ports()
        choices = all_ports if show_all else (xiao if xiao else all_ports)
        if idx >= len(choices):
            idx = max(0, len(choices) - 1)

        os.system("cls" if os.name == "nt" else "clear")
        print(f"{BOLD}{CYAN}╔══════════════════════════════════════════════════════╗{RESET}")
        print(f"{BOLD}{CYAN}║        North Pole Railway · Production Flasher       ║{RESET}")
        print(f"{BOLD}{CYAN}╚══════════════════════════════════════════════════════╝{RESET}")
        print(
            f"  {GREEN}✓{RESET} Build ready: "
            f"{BOLD}xmas_train.bin{RESET} ({app_kb} KB) + "
            f"{BOLD}audio.bin{RESET} ({audio_kb / 1024:.1f} MB)\n"
        )
        print(f"  {YELLOW}Safety:{RESET} Switch OFF · Wheels raised · Close TrainUSB\n")

        if not choices:
            print(f"  {RED}No serial ports detected.{RESET}")
            print(f"  {DIM}Plug in USB-C (or hold BOOT + tap RESET if sleeping).{RESET}\n")
        else:
            label = (
                "Detected XIAO ESP32-S3 port(s):"
                if (xiao and not show_all)
                else "All serial ports (no native XIAO 303A:1001 found):"
                if not xiao
                else "All serial ports:"
            )
            print(f"  {BOLD}{label}{RESET}")
            for i, p in enumerate(choices):
                is_xiao = (p.vid, p.pid) == (0x303A, 0x1001)
                tag = f" {GREEN}[XIAO ESP32-S3]{RESET}" if is_xiao else ""
                desc = p.description or "Serial Port"
                if i == idx:
                    print(f"  {CYAN}{BOLD}❯ {p.device:<6}{RESET} {BOLD}{desc}{RESET}{tag}")
                else:
                    print(f"    {DIM}{p.device:<6} {desc}{RESET}{tag}")
            print()

        print(
            f"  {DIM}[↑/↓] Select   [Enter] Flash   [R] Rescan   "
            f"[A] {'XIAO only' if show_all else 'Show all'}   [Q/Esc] Cancel{RESET}"
        )

        if msvcrt is None or not sys.stdin.isatty():
            if not choices:
                sys.exit("No native Espressif USB serial device found.")
            raw = input(f"\nPort [{choices[0].device}] (or Q to quit): ").strip().upper()
            if raw == "Q":
                return None
            return raw or choices[0].device

        ch = msvcrt.getwch()
        if ch in ("\x00", "\xe0"):
            arrow = msvcrt.getwch()
            if arrow == "H" and choices:  # Up
                idx = (idx - 1) % len(choices)
            elif arrow == "P" and choices:  # Down
                idx = (idx + 1) % len(choices)
        elif ch in ("\r", "\n") and choices:
            return choices[idx].device
        elif ch in ("r", "R"):
            continue
        elif ch in ("a", "A"):
            show_all = not show_all
            idx = 0
        elif ch in ("q", "Q", "\x1b", "\x03"):
            return None


def main():
    app_kb, audio_kb = verify_build()
    if sys.argv[1:] == ["--check"]:
        print(f"Production firmware ({app_kb} KB) and audio ({audio_kb / 1024:.1f} MB) verified.")
        return

    port = pick_port_interactive(app_kb, audio_kb)
    if not port:
        print(f"\n{YELLOW}Cancelled.{RESET}")
        return

    print(f"\n{CYAN}{BOLD}Flashing {port} at 460800 baud...{RESET}\n")
    res = subprocess.run(
        tool + ["--port", port, "--baud", "460800", "write_flash", "@flash_args"],
        cwd=build,
    )
    if res.returncode != 0:
        sys.exit(f"\n{RED}Flash failed (exit {res.returncode}).{RESET}")

    print(f"\n{GREEN}{BOLD}✓ Flash complete!{RESET}")
    print("  1. Unplug USB-C")
    print("  2. Switch train ON (orange LED double-blinks when BLE is ready)")
    print(f"  3. Open {CYAN}https://xmas-train-upgrade.pages.dev/{RESET} and connect to {BOLD}XmasTrain{RESET}\n")


if __name__ == "__main__":
    main()
