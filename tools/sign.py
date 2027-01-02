#!/usr/bin/env python3
"""Runs prospero-elf2self, after completing the SDK versions of a file.

usage: sign.py <input> <output>    (LIBRE_SCE_SDK has to be set)

With the SDK's files (r102) the kernel of firmware 13.60 sees PS5 SDK version 0
for the app ("PPR:00000000" in the klog), and refuses to load its libraries
(0x80020063). Here they get what the files of ps5-native-app-boilerplate have,
whose libraries are known to load:
- parameters of the app with 5 entries (the SDK: 1)
- parameters of a library with their own magic number, 3 entries and a size of
  0x20 (the SDK: the magic number of an app, 0 entries, and 0x18)
- version records, in a segment of type 0x6FFFFF01 (the SDK: none)
"""
import os
import struct
import subprocess
import sys
import tempfile

PT_LOAD, PT_PROCPARAM, PT_MODPARAM, PT_VERSION = 1, 0x61000001, 0x61000002, 0x6FFFFF01
PT_GNU_RELRO = 0x6474E552
PHDR = struct.Struct("<2I6Q")       # type, flags, offset, vaddr, paddr, filesz, memsz, align
PAGE = 0x4000
MAGIC_APP, MAGIC_LIB = 0x4942524F, 0x3C13F4BF

SDK_VERSIONS = (0x08050001, 0x02000009)     # PS4 and PS5

# Identity that kstuff gives to libraries without one: id, capabilities and attributes
LIB_ID = 0x4900000000000002
LIB_INFO = struct.pack("<17Q", 0, 0, 0x800000000000FF00, 0, 0, 0x7000700080000000,
                       0x8000000000000000, 0, 0xF0000000FFFF4000, *[0] * 8)
LIB_ARGS = ["--paid", hex(LIB_ID), "--auth-info", LIB_INFO.hex()]


def version_record(sdk):
    version = struct.pack(">II", sdk, 1)
    body = b"\x08" + b"app_crt.o:" + version * 2
    return struct.pack("<HH", 0, len(body)) + body


def fix_elf(data):
    """Changes a converted ELF. Returns it, with its version records."""
    data = bytearray(data)
    phoff, = struct.unpack_from("<Q", data, 0x20)
    phnum, = struct.unpack_from("<H", data, 0x38)
    phdrs = [list(PHDR.unpack_from(data, phoff + i * PHDR.size)) for i in range(phnum)]

    param, = [p for p in phdrs if p[0] in (PT_PROCPARAM, PT_MODPARAM)]
    offset, end = param[2], param[2] + param[5]
    size, magic = struct.unpack_from("<QI", data, offset)
    if magic not in (MAGIC_APP, MAGIC_LIB) or size != param[5]:
        sys.exit("unexpected parameters")
    struct.pack_into("<II", data, offset + 0x10, *SDK_VERSIONS)

    if param[0] == PT_PROCPARAM:
        if size != 0x60:
            sys.exit(f"unexpected size of the app's parameters: {size:#x}")
        struct.pack_into("<I", data, offset + 0x0C, 5)
        struct.pack_into("<I", data, offset + 0x58, 1)
    elif size < 0x20:
        # They are the last thing in their segment: grow it, in the same page
        for p in phdrs:
            if p[0] in (PT_LOAD, PT_GNU_RELRO) and p[2] <= offset < p[2] + p[5]:
                if p[2] + p[5] != end or p[6] != p[5] or end % PAGE == 0 or end % PAGE + 8 > PAGE:
                    sys.exit("no room for the library's parameters")
                p[5] += 8
                p[6] += 8
        if any(data[end:end + 8]):
            sys.exit("the library's parameters are followed by data")
        param[5] = param[6] = 0x20
        struct.pack_into("<QII", data, offset, 0x20, MAGIC_LIB, 3)
        struct.pack_into("<Q", data, offset + 0x18, 1)

    version = version_record(SDK_VERSIONS[1])
    data += bytes(-len(data) % 16)
    phdrs.append([PT_VERSION, 0, len(data), 0, 0, len(version), len(version), 1])
    data += version

    if phoff + len(phdrs) * PHDR.size > min(p[2] for p in phdrs if p[0] == PT_LOAD):
        sys.exit("no room for the program headers")
    struct.pack_into("<H", data, 0x38, len(phdrs))
    for i, p in enumerate(phdrs):
        PHDR.pack_into(data, phoff + i * PHDR.size, *p)
    return data, version


def place_version(path, version):
    """Puts the version records right after the last segment: the SDK aligns them."""
    with open(path, "r+b") as f:
        data = bytearray(f.read())
        size, count = struct.unpack_from("<QH", data, 0x10)
        _, offset, filesz, _ = struct.unpack_from("<4Q", data, 32 + 32 * (count - 1))
        if data[size:] != version:
            sys.exit(f"{path}: version records not found")
        data = data[:offset + filesz] + version
        f.seek(0)
        f.write(data.ljust(size, b"\0"))
        f.truncate()


def main():
    src, dst = sys.argv[1:]
    elf2self = [os.path.join(os.environ["LIBRE_SCE_SDK"], "bin", "prospero-elf2self")]
    is_lib = os.path.basename(os.path.dirname(os.path.abspath(dst))) == "sce_module"

    with tempfile.TemporaryDirectory() as tmp:
        elf = os.path.join(tmp, "converted.elf")
        subprocess.run(elf2self + ["--elf", elf, src, dst], check=True)
        with open(elf, "rb") as f:
            data, version = fix_elf(f.read())
        with open(elf, "wb") as f:
            f.write(data)
        subprocess.run(elf2self + (LIB_ARGS if is_lib else []) + [elf, dst], check=True)
    place_version(dst, version)


if __name__ == "__main__":
    main()
