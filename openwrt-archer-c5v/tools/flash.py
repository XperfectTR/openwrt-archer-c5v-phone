#!/usr/bin/env python3
"""List host serial ports and collect receive-only UART logs."""
import argparse
from pathlib import Path
import subprocess

parser = argparse.ArgumentParser(description=__doc__)
commands = parser.add_subparsers(dest="command", required=True)
commands.add_parser("detect", help="list serial adapter paths")
info = commands.add_parser("info", help="capture serial output at 115200 8N1")
info.add_argument("port")
info.add_argument("log")
args = parser.parse_args()

if args.command == "detect":
    dev = Path("/dev")
    ports = sorted({path for pattern in ("ttyUSB*", "ttyACM*", "serial/by-id/*")
                    for path in dev.glob(pattern) if path.is_char_device()})
    for path in ports:
        print(f"{path} -> {path.resolve()}" if path.is_symlink() else path)
    if not ports:
        print("USB seri aygıtı bulunamadı.")
else:
    capture = Path(__file__).resolve().parents[1] / "scripts" / "capture-uart.sh"
    raise SystemExit(subprocess.call([capture, args.port, args.log]))
