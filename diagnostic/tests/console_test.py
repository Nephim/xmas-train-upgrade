"""Exercise the Windows console without opening a COM port or a real device."""
import contextlib
import io
from pathlib import Path
import runpy
import sys
import types
from unittest.mock import patch

module = runpy.run_path(str(Path(__file__).resolve().parents[1] / "live" / "console.py"))


class Link:
    is_open = True
    in_waiting = 100

    def __init__(self):
        self.sent = []
        self.state = b"WAIT_RUN"

    def write(self, data):
        self.sent.append(data)
        if data == b"arm\n":
            self.state = b"ARMED"
        elif data != b".\n":
            self.state = b"READY"

    def read(self, size):
        return b"TRAIN-USB SAMPLE | " + self.state + b" | STBY=0\r\n"


keys = iter("status\rarm\rwake\rarm\rtone\rarm\rforward\rarm\rreverse\r!arm\rbad\rquit\r")
keyboard = types.SimpleNamespace(kbhit=lambda: True, getwch=lambda: next(keys))
link = Link()
log = io.StringIO()
with patch.dict(sys.modules, {"msvcrt": keyboard}), contextlib.redirect_stdout(log):
    module["console"](link)
assert "READY" in log.getvalue()
assert b".\n" in link.sent
assert [msg.strip() for msg in link.sent if msg != b".\n"] == [
    b"!", b"status", b"arm", b"wake", b"arm", b"tone", b"arm", b"forward",
    b"arm", b"reverse", b"!", b"arm", b"!", b"!"
]
print("USB console transcript passed (mock keyboard and serial link).")


class SilentAfterStop(Link):
    def __init__(self):
        super().__init__()
        self.chunks = iter([b"TRAIN-USB STOPPED | NEED_", b"OFF | D0=3 VM=7 lastMin=-1 mV | STBY=0\r\n"])

    def read(self, size):
        return next(self.chunks, b"")


link = SilentAfterStop()
clock = iter(i / 10 for i in range(60))
keyboard.kbhit = lambda: False
with patch.dict(sys.modules, {"msvcrt": keyboard}), patch("time.monotonic", side_effect=clock), \
        patch("time.sleep"), contextlib.redirect_stdout(log):
    try:
        module["console"](link)
        raise AssertionError("Silent link did not close")
    except SystemExit as exc:
        assert "reports stopped" in str(exc)
assert "NEED_OFF" in log.getvalue()
assert link.sent.count(b"!\nstatus\n") == 1
assert link.sent[-1] == b"!\n"
assert all(data in (b"!\n", b".\n", b"!\nstatus\n") for data in link.sent)
print("Fragmented STOPPED followed by silent USB passed.")
