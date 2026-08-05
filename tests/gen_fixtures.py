#!/usr/bin/env python3
"""Generates .rpa test fixtures for the native Pickle/RpaArchive unit tests.

This intentionally reimplements the *exact* algorithm Ren'Py's own archiver
uses (launcher/game/archiver.rpy in github.com/renpy/renpy), rather than
some simplified approximation, so the fixtures exercise the real on-disk
byte layout (including the pickle MEMOIZE/BINGET backreference the real
writer produces for its repeated `b""` prefix object -- see RpaArchive.cpp's
Pickle.cpp module docstring for why that matters).

Usage: python3 gen_fixtures.py <output_dir>
"""
import os
import pickle
import struct
import sys
import zlib


def write_rpa3(path, files, key=0x42424242, version=b"RPA-3.0", proto=pickle.HIGHEST_PROTOCOL,
               use_prefix=True):
    """files: list of (name, data) pairs.

    use_prefix=False emits 2-element (offset, length) tuples instead of the
    real writer's 3-element (offset, length, b"") -- both are shapes real
    readers (unrpa) accept. This matters for proto<3 fixtures: Python 3's
    pickler can only represent `bytes` at protocol 3+ natively (BINBYTES);
    below that it falls back to GLOBAL+REDUCE (bytes, ()), which this
    decoder deliberately never supports (see Pickle.h). That fallback is a
    Python-3-pickler-only artifact -- a real Python-2-era Ren'Py archive's
    b"" prefix is a native `str`, which pickles directly via
    (SHORT_)BINSTRING at *any* protocol, no REDUCE involved. So dropping
    the prefix for proto<3 fixtures avoids testing a combination that can't
    actually occur, while still exercising every protocol's int/str/tuple/
    list/dict/memo opcodes faithfully.
    """
    index = {}
    with open(path, "wb") as f:
        f.write(b"X" * (len(version) + 1 + 16 + 1 + 8 + 1))  # placeholder header line
        for name, data in files:
            f.write(b"Made with Ren'Py.")
            offset = f.tell()
            f.write(data)
            if use_prefix:
                index[name] = [(offset ^ key, len(data) ^ key, b"")]
            else:
                index[name] = [(offset ^ key, len(data) ^ key)]

        index_offset = f.tell()
        f.write(zlib.compress(pickle.dumps(index, proto)))

        f.seek(0)
        f.write(version + b" %016x %08x\n" % (index_offset, key))


def write_rpa2(path, files):
    """RPA-2.0: no obfuscation key, 2-element (offset, length) tuples."""
    index = {}
    with open(path, "wb") as f:
        f.write(b"X" * (7 + 1 + 16 + 1))  # placeholder header line
        for name, data in files:
            offset = f.tell()
            f.write(data)
            index[name] = [(offset, len(data))]

        index_offset = f.tell()
        f.write(zlib.compress(pickle.dumps(index, pickle.HIGHEST_PROTOCOL)))

        f.seek(0)
        f.write(b"RPA-2.0 %016x\n" % index_offset)


def write_alt1(path, files, key=0x11223344, extra_key=0xDABE8DF0):
    index = {}
    with open(path, "wb") as f:
        f.write(b"X" * (7 + 1 + 8 + 1 + 16 + 1))
        for name, data in files:
            offset = f.tell()
            f.write(data)
            index[name] = [(offset ^ key, len(data) ^ key, b"")]

        index_offset = f.tell()
        f.write(zlib.compress(pickle.dumps(index, pickle.HIGHEST_PROTOCOL)))

        f.seek(0)
        f.write(b"ALT-1.0 %08x %016x\n" % (key ^ extra_key, index_offset))


def main():
    out_dir = sys.argv[1] if len(sys.argv) > 1 else "."
    os.makedirs(out_dir, exist_ok=True)

    # Enough files, with a big enough spread of offsets/lengths, to force
    # the real pickler to emit a mix of BININT1/BININT2/BININT and to
    # memoize+backreference the repeated b"" prefix (any dict with more
    # than one entry will trigger this, since CPython interns b"").
    files = [
        ("script.rpyc", b"A" * 10),
        ("images/bg/room.png", b"B" * 300),
        ("images/bg/room2.png", os.urandom(70000)),
        ("audio/theme.ogg", b"C" * 5),
        (u"unicodeé中.txt", b"D" * 42),
    ]

    write_rpa3(os.path.join(out_dir, "sample_rpa3.rpa"), files)
    write_rpa2(os.path.join(out_dir, "sample_rpa2.rpa"), files)
    write_alt1(os.path.join(out_dir, "sample_alt1.rpa"), files)

    # Exercise every pickle protocol Ren'Py could plausibly have been built
    # against. Protocol 0 is intentionally excluded and unsupported: it's
    # never been HIGHEST_PROTOCOL for any Python version Ren'Py has run on
    # (Python 2.3, from 2003, already defaults to 2), and its str encoding
    # (the text-based UNICODE opcode) is skipped by this decoder as a
    # result -- see Pickle.cpp. Protocol 1 uses BINPUT/BINGET; protocol 2
    # adds proper binint/tuple opcodes; protocol 4+ adds MEMOIZE/FRAME.
    for proto in range(1, pickle.HIGHEST_PROTOCOL + 1):
        write_rpa3(os.path.join(out_dir, "sample_rpa3_p%d.rpa" % proto), files, proto=proto,
                   use_prefix=(proto >= 3))

    # A manifest the C++ test driver reads to know what to expect, without
    # having to re-derive it.
    with open(os.path.join(out_dir, "manifest.txt"), "w", encoding="utf-8") as mf:
        for name, data in files:
            mf.write("%s\t%d\t%d\n" % (name, len(data), zlib.crc32(data)))

    print("wrote fixtures to", out_dir)


if __name__ == "__main__":
    main()
