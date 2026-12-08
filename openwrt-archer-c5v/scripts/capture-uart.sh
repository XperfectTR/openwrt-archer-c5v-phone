#!/usr/bin/env bash
# Receive boot output without transmitting serial data.
set -euo pipefail
if (( $# != 2 )); then
    echo "Kullanım: $0 /dev/ttyUSB0 boot.log" >&2
    exit 2
fi
set -o noclobber
exec python3 - "$1" 3>"$2" <<'PY'
import os
import stat
import sys
import termios
import tty

port = sys.argv[1]
fd = os.open(port, os.O_RDONLY | os.O_NOCTTY | os.O_NONBLOCK)
if not stat.S_ISCHR(os.fstat(fd).st_mode) or not os.isatty(fd):
    sys.exit(f"Seri terminal aygıtı gerekli: {port}")
saved = termios.tcgetattr(fd)
try:
    tty.setraw(fd)
    attrs = termios.tcgetattr(fd)
    attrs[2] &= ~(termios.PARENB | termios.CSTOPB | termios.CSIZE | termios.CRTSCTS)
    attrs[2] |= termios.CS8 | termios.CLOCAL | termios.CREAD
    attrs[4:6] = [termios.B115200, termios.B115200]
    termios.tcsetattr(fd, termios.TCSANOW, attrs)
    os.set_blocking(fd, True)
    with os.fdopen(3, "wb", buffering=0) as log:
        while data := os.read(fd, 4096):
            log.write(data)
            sys.stdout.buffer.write(data)
            sys.stdout.buffer.flush()
except KeyboardInterrupt:
    pass
finally:
    termios.tcsetattr(fd, termios.TCSANOW, saved)
    os.close(fd)
PY
