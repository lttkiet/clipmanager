"""Run X11 integration checks on a private display, without touching the desktop."""
import os
import subprocess
import sys

read_fd, write_fd = os.pipe()
server = subprocess.Popen(
    [sys.argv[1], "-displayfd", str(write_fd), "-screen", "0", "640x480x24", "-nolisten", "tcp"],
    pass_fds=(write_fd,),
)
os.close(write_fd)
try:
    with os.fdopen(read_fd) as stream:
        display = stream.readline().strip()
    if not display:
        raise RuntimeError("Xvfb did not provide a display number")
    env = dict(os.environ, DISPLAY=":" + display, QT_QPA_PLATFORM="offscreen")
    sys.exit(subprocess.run(sys.argv[2:], env=env, timeout=20).returncode)
finally:
    server.terminate()
    server.wait(timeout=5)
