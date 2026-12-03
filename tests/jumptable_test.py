#!/usr/bin/env python3
"""A bounded switch must keep cases beyond the speculative scanning limit."""
from pathlib import Path
import struct
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "recomp"))
import jumptable


class Switch:
    text_ranges = [(0x1000, 0x1020), (0x3000, 0x5000)]

    def __init__(self, count, bounded=True):
        self.words = {
            0x1000: 0x7100001F | ((count - 1) << 10),  # cmp w0, #count-1
            0x1004: 0x540000C8 if bounded else 0xD503201F,  # b.hi default / nop
            0x1008: 0x10007FC1,  # adr x1, 0x2000
            0x100C: 0xB8605822,  # ldr w2, [x1, w0, uxtw #2]
            0x1010: 0x1000FF83,  # adr x3, 0x3000
            0x1014: 0x8B020863,  # add x3, x3, x2, lsl #2
            0x1018: 0xD61F0060,  # br x3
            0x101C: 0xD65F03C0,  # ret
        }
        self.table = struct.pack(f"<{count}I", *range(count))

    def word(self, pc):
        return self.words.get(pc, 0xD65F03C0)

    def read(self, address, size):
        offset = address - 0x2000
        if not 0 <= offset <= len(self.table) - size:
            raise ValueError("outside table")
        return self.table[offset:offset + size]

    def in_text(self, address):
        return any(lo <= address < hi for lo, hi in self.text_ranges)


for count in (1, 1024, 1561):
    program = Switch(count)
    jumptable._mapas.clear()
    targets = jumptable.resolve(program, 0x1018, 3, 0x1000)
    assert targets == list(range(0x3000, 0x3000 + 4 * count, 4)), (count, len(targets))

program = Switch(1561, bounded=False)
jumptable._mapas.clear()
assert len(jumptable.resolve(program, 0x1018, 3, 0x1000)) == jumptable.MAX_ENTRIES
print("OK: bounded switches keep all cases; speculative scanning stays limited")
