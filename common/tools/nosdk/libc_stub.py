# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Required Notice: Copyright (c) 2026 nanaisu - NBT-AAD (https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)
"""Writes an assembler file with the names, types and sizes libc.so.3 exports, to link against.

The libc.so.3 in the unit's boot image has no section headers, so the linker cannot use it. The stand-in made from
this file is never installed: on the unit the real libc.so.3 is loaded.   libc_stub.py libc.so.3 > libc_stub.s
"""
import struct
import sys


def symbols(data):
    phoff = struct.unpack_from("<I", data, 28)[0]
    count = struct.unpack_from("<H", data, 44)[0]
    segments = [struct.unpack_from("<8I", data, phoff + 32 * i) for i in range(count)]

    def offset(address):
        return next(address - s[2] + s[1] for s in segments if s[0] == 1 and s[2] <= address < s[2] + s[4])

    dynamic = next(s for s in segments if s[0] == 2)
    tags = {}
    for i in range(dynamic[4] // 8):
        tag, value = struct.unpack_from("<II", data, dynamic[1] + 8 * i)
        if tag == 0:
            break
        tags[tag] = value
    strings, table = offset(tags[5]), offset(tags[6])
    for i in range(1, struct.unpack_from("<I", data, offset(tags[4]) + 4)[0]):
        name, _, size, info, _, section = struct.unpack_from("<IIIBBH", data, table + 16 * i)
        text = data[strings + name:data.index(b"\0", strings + name)].decode("ascii")
        if section and text and info >> 4 in (1, 2):
            yield text, info >> 4, info & 15, size


# The linker defines these itself for every program.
SKIP = {"_init", "_fini", "_btext", "_etext", "_edata", "_end", "__bss_start", "__data_start", "_stack", "__end__",
        "__bss_start__", "__bss_end__", "_bss_end__", "__exidx_start", "__exidx_end", "_GLOBAL_OFFSET_TABLE_"}

with open(sys.argv[1], "rb") as f:
    found = [s for s in symbols(f.read()) if s[0] not in SKIP]
for wanted, section in ((1, ".data"), (2, ".text")):
    print(section)
    for name, bind, kind, size in found:
        if (1 if kind == 1 else 2) != wanted:
            continue
        print(".balign 8\n%s %s" % (".global" if bind == 1 else ".weak", name))
        print(".type %s, %%%s\n.size %s, %d\n%s:" % (name, "object" if kind == 1 else "function", name, size, name))
        print(".space %d" % max(size if kind == 1 else 4, 4))
