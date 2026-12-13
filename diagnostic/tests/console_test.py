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

    def write(self, data):
        self.sent.append(data)

    def read(self, size):
        return b"TRAIN-USB SAMPLE | WAIT_RUN | STBY=0\r\n"


keys = iter("status\rarm\rwake\rarm\rtone\rarm\rforward\rarm\rreverse\r!arm\rbad\rquit\r")
keyboard = types.SimpleNamespace(kbhit=lambda: True, getwch=lambda: next(keys))
link = Link()
log = io.StringIO()
with patch.dict(sys.modules, {"msvcrt": keyboard}), contextlib.redirect_stdout(log):
    module["console"](link)
assert "WAIT_RUN" in log.getvalue()
assert b".\n" in link.sent
assert [msg.strip() for msg in link.sent if msg != b".\n"] == [
    b"!", b"status", b"arm", b"wake", b"arm", b"tone", b"arm", b"forward",
    b"arm", b"reverse", b"!", b"arm", b"!", b"!"
]
print("USB console transcript passed (mock keyboard and serial link).")
