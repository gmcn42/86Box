#!/usr/bin/env python3
"""Make the BIOS image of a Matrox Millennium II (PCI, MGA-2164W) as it sits in a card's flash chip, from
the image in Matrox's BIOS update and a serial number of one's choice.

  mgabiosgen.py 859-5.bin out.bin [SERIAL]      (SERIAL: up to 8 characters; default EMU86001)

859-5.bin is the Millennium II image "VGA/VBE BIOS (V1.5)" of Matrox's DOS utilities 3.51
(setup351.exe / "the latest BIOS" package; sha256 92e5eee6...). Matrox's flash program writes that
image and then fills in what belongs to the one board. A chip read out of a real card (4 MB WRAM,
TVP3026) differs from the packaged image in 44 bytes:

  344h          a flag byte, 1 on the card
  7760h-779Fh   the board's parameter block ("PInS", 64 bytes, blank in the package): programming date
                and count, product ID 0100h, the serial number, RAMDAC type and speed, the clocks for
                4, 8, 12 and 16 MB of memory, and the block's checksum (the 64 bytes sum to 0)
  7FF8h-7FFBh   the PCI subsystem IDs 102B:0100
  7FFFh         the image's checksum (the 32 KB sum to 0)

Without the block the BIOS leaves the subsystem ID at 0000:0000 and programs a 60 MHz memory clock
instead of the board's 66 MHz. This script writes the same 44 bytes with the serial number given: the
serial field's sixteen bytes hold the eight characters and zeros. Everything else in the block is as
on that card; it describes the board type, not the one board.
Authors: Andreas Zdziarstek (https://github.com/gmcn42)
"""
import hashlib
import sys

PACKAGE_SHA256 = "92e5eee6c4158049edbe2417032057ed68c95955aeed0d0562114c75631aba79"
PINS = 0x7760
# The parameter block of the card read out, serial field (12 to 27) and checksum (63) left open.
BLOCK = bytes.fromhex(
    "2e4140ff 0002 75ec 0300 0001"      # ID, length 40h, FFh, revision 2.0, date, count, product ID
    "00000000000000000000000000000000"  # serial number (filled in below)
    "31303242 0000 412c ffffffff"       # "102B", PCB information, feature flags
    "26 78 82 36 ff 42 3e 36"           # RAMDAC type, speed, pixel clock limit, clocks ...
    "ff ff ff ff ee 3a 36"              # ... video control, clocks for 12 and 16 MB
    "ffffffffffffffff 00")              # reserved, checksum


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    src, dst = sys.argv[1:3]
    serial = (sys.argv[3] if len(sys.argv) > 3 else "EMU86001").encode("ascii")
    if not 1 <= len(serial) <= 8:
        sys.exit("serial: 1 to 8 characters")
    d = bytearray(open(src, "rb").read())
    if hashlib.sha256(d).hexdigest() != PACKAGE_SHA256:
        sys.exit("not Matrox's 859-5.bin (Millennium II V1.5 of the DOS utilities 3.51)")
    assert len(BLOCK) == 64 and len(d) == 0x8000
    block = bytearray(BLOCK)
    block[12:12 + len(serial)] = serial
    block[63] = -sum(block[:63]) & 0xFF
    d[0x344] = 1
    d[PINS:PINS + 64] = block
    d[0x7FF8:0x7FFC] = bytes.fromhex("2b100001")
    d[0x7FFF] = -sum(d[:0x7FFF]) & 0xFF
    assert sum(d) & 0xFF == 0 and sum(d[PINS:PINS + 64]) & 0xFF == 0
    open(dst, "wb").write(d)
    print(f"{dst}: {len(d)} bytes, serial {serial.decode()}, sha256 {hashlib.sha256(d).hexdigest()}")


if __name__ == "__main__":
    main()
