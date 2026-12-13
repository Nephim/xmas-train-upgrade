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
        elif data != b".\nstatus\n":
            self.state = b"READY"

    def read(self, size):
        return b"TRAIN-USB SAMPLE | " + self.state + b" | D0=1951 VM=3903 lastMin=-1 mV | STBY=0\r\n"


keys = iter("status\rarm\rwake\rarm\rtone\rarm\rforward\rarm\rreverse\rarm\rbeep\rarm\rkick\rarm\rback\rarm\rrun\r!arm\rbad\rquit\r")
keyboard = types.SimpleNamespace(kbhit=lambda: True, getwch=lambda: next(keys))
link = Link()
log = io.StringIO()
with patch.dict(sys.modules, {"msvcrt": keyboard}), contextlib.redirect_stdout(log):
    module["console"](link)
assert "READY" in log.getvalue()
assert b".\nstatus\n" in link.sent
assert [msg.strip() for msg in link.sent if msg != b".\nstatus\n"] == [
    b"!", b"status", b"arm", b"wake", b"arm", b"tone", b"arm", b"forward",
    b"arm", b"reverse", b"arm", b"beep", b"arm", b"kick", b"arm", b"reverse",
    b"arm", b"run", b"!", b"arm", b"!", b"!"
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
assert all(data in (b"!\n", b".\nstatus\n", b"!\nstatus\n") for data in link.sent)
print("Fragmented STOPPED followed by silent USB passed.")


class PolledOnly(Link):
    """No spontaneous samples. Answer only an explicit heartbeat/status pair."""
    def read(self, size):
        if self.sent[-1] != b".\nstatus\n":
            return b""
        count = self.sent.count(b".\nstatus\n")
        state = b"NEED_OFF" if 12 <= count <= 15 else b"WAIT_RUN"
        return b"TRAIN-USB READ | " + state + b" | D0=3 VM=6 lastMin=-1 mV | STBY=0\r\n"


link = PolledOnly()
clock = iter(i / 8 for i in range(90))
keys = iter("quit\r")
keyboard.kbhit = lambda: len(link.sent) >= 50
log = io.StringIO()
with patch.dict(sys.modules, {"msvcrt": keyboard}), patch("time.monotonic", side_effect=clock), \
        patch("time.sleep"), contextlib.redirect_stdout(log):
    module["console"](link)
assert "reports paused" not in log.getvalue()
assert "OFF check required again" in log.getvalue()
assert log.getvalue().count("READ | WAIT_RUN") == 2
assert set(link.sent) == {b"!\n", b".\nstatus\n"}
print("Polled-only reports and interlock reset passed.")


class Restart(Link):
    def read(self, size):
        boot = b"abc" if len(self.sent) < 5 else b"def"
        return (b"TRAIN-USB READ | NEED_OFF | boot=" + boot +
                b" up=100ms reset=panic guard=boot | STBY=0\n")


link = Restart()
clock = iter(i / 8 for i in range(90))
keys = iter("quit\r")
log = io.StringIO()
with patch.dict(sys.modules, {"msvcrt": keyboard}), patch("time.monotonic", side_effect=clock), \
        patch("time.sleep"), contextlib.redirect_stdout(log):
    module["console"](link)
assert log.getvalue().count("Controller restarted (panic)") == 1
assert set(link.sent) == {b"!\n", b".\nstatus\n"}
print("Restart detected even without a state change.")
