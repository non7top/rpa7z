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
               shared_lowercase=False):
    """files: list of (name, data) pairs.

    Always emits the real writer's 3-element (offset, length, b"") tuples.
    At proto < 3, Python 3's pickler can't represent `bytes` natively
    (BINBYTES needs protocol 3+), so it falls back to
    GLOBAL(__builtin__.bytes) + EMPTY_TUPLE + REDUCE to construct b"" via a
    zero-argument call -- which is a real thing real .rpa files hit, not a
    synthetic corner case: any tool that runs `pickle.dumps(index, 2)`
    under Python 3 (e.g. rpatool, or a hand-rolled repacker script) forces
    exactly this path even though Ren'Py's own archiver always writes that
    b"" the same way regardless of Python version. See Pickle.h/.cpp for
    why this decoder allowlists that one specific, argument-free,
    side-effect-free construction and nothing else.
    """
    index = {}
    with open(path, "wb") as f:
        f.write(b"X" * (len(version) + 1 + 16 + 1 + 8 + 1))  # placeholder header line
        for name, data in files:
            f.write(b"Made with Ren'Py.")
            offset = f.tell()
            f.write(data)
            index[name] = [(offset ^ key, len(data) ^ key, b"")]
            if shared_lowercase:
                # Same list object under a second key: the pickler memoizes it and
                # emits a back-reference, which repacking tools produce for
                # case-insensitive lookups.
                index[name.lower()] = index[name]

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

    # Exercise every pickle protocol Ren'Py (or a third-party repacking
    # tool) could plausibly have been run with. Protocol 0 is intentionally
    # excluded and unsupported: it's never been HIGHEST_PROTOCOL for any
    # Python version Ren'Py has run on (Python 2.3, from 2003, already
    # defaults to 2), and its str encoding (the text-based UNICODE opcode)
    # is skipped by this decoder as a result -- see Pickle.cpp. Protocol 1
    # uses BINPUT/BINGET; protocol 2 adds proper binint/tuple opcodes and
    # is where the GLOBAL+REDUCE bytes() fallback shows up; protocol 4+
    # adds MEMOIZE/FRAME.
    for proto in range(1, pickle.HIGHEST_PROTOCOL + 1):
        write_rpa3(os.path.join(out_dir, "sample_rpa3_p%d.rpa" % proto), files, proto=proto)

    # A manifest the C++ test driver reads to know what to expect, without
    # having to re-derive it.
    with open(os.path.join(out_dir, "manifest.txt"), "w", encoding="utf-8") as mf:
        for name, data in files:
            mf.write("%s\t%d\t%d\n" % (name, len(data), zlib.crc32(data)))

    mixed_case_files = [
        ("Images/Room.png", b"R" * 300),
        ("Script.rpyc", b"S" * 17),
        ("lower.txt", b"L" * 5),
    ]
    write_rpa3(os.path.join(out_dir, "sample_rpa3_shared.rpa"), mixed_case_files, proto=2,
               shared_lowercase=True)
    expected = {}
    for name, data in mixed_case_files:
        expected[name] = data
        expected[name.lower()] = data
    with open(os.path.join(out_dir, "manifest_shared.txt"), "w", encoding="utf-8") as mf:
        for name, data in expected.items():
            mf.write("%s\t%d\t%d\n" % (name, len(data), zlib.crc32(data)))

    print("wrote fixtures to", out_dir)


if __name__ == "__main__":
    main()
