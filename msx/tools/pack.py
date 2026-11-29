"""Build an unbanked 16 KiB cartridge and reject link overruns."""
from pathlib import Path
import re
import sys

ihx, mapping, output = map(Path, sys.argv[1:])
match = re.search(r"^\s*([0-9a-fA-F]{8})\s+_start\b", mapping.read_text(), re.M)
if not match or int(match.group(1), 16) != 0x4040:
    raise SystemExit("startup must be linked first at 0x4040")
rom = bytearray(b"\xff" * 16384)
rom[:16] = b"AB\x40\x40" + bytes(12)
for line in ihx.read_text().splitlines():
    record = bytes.fromhex(line[1:])
    if sum(record) & 255:
        raise SystemExit("bad Intel HEX checksum")
    n, hi, lo, kind = record[:4]
    if kind == 1:
        break
    if kind != 0:
        raise SystemExit(f"unexpected Intel HEX type {kind}")
    address = (hi << 8) | lo
    if not 0x4040 <= address < address + n <= 0x8000:
        raise SystemExit(f"out-of-cartridge code at {address:#x}")
    rom[address - 0x4000:address - 0x4000 + n] = record[4:-1]
output.write_bytes(rom)
