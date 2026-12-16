# Rpa7z

A 7-Zip format plugin for Ren'Py `.rpa` archives. Once installed, 7-Zip can
browse and extract `.rpa` files directly, with no separate Python script or
command-line tool.

Extract-only (no archive creation/update). Read-only by design, per the
project's scope.

## Supported formats

- RPA-2.0, RPA-3.0, RPA-3.2, RPA-4.0, ALT-1.0

Not supported: RPA-1.0 (a legacy paired `.rpi` index + headerless data file
scheme, distinct from every later single-file format). Protocol-0 pickle
indexes are also unsupported -- see `src/Pickle.h` for why that's a
non-issue in practice.

## Architecture

Unlike some Ren'Py archive tools, this does **not** embed a Python
interpreter to run `pickle.loads()` on the archive index. The RPA index is
just a zlib-compressed pickle of a small, fixed value shape (a dict of
filename -> `(offset, length, prefix)`), so `src/Pickle.cpp` implements a
minimal, safe pickle-subset decoder instead: it only recognizes the opcodes
needed to build that shape (ints, strings, bytes, tuples, lists, dicts) and
rejects anything that would let a pickle stream construct or call arbitrary
objects (`GLOBAL`, `REDUCE`, `BUILD`, ...) -- the same mechanism real
`pickle.loads()` uses for its "don't unpickle untrusted data" warning. A
maliciously crafted `.rpa` can make this decoder throw, but not run code.

```
src/
  Pickle.cpp / .h        pickle-subset decoder (portable, no Windows/COM)
  RpaArchive.cpp / .h    RPA header + index parsing, entry extraction (portable)
  ArchiveHandler.cpp/.h  IInArchive COM implementation (adapts IInStream <-> RpaArchive)
  DllExports.cpp         GetHandlerProperty / CreateObject plugin entry points
  DllMain.cpp
  Guids.cpp              GUID storage (see sdk/Abi.h)
  sdk/Abi.h              7-Zip plugin ABI declarations (see THIRD_PARTY_NOTICES.md)
  sdk/ComBase.h          minimal COM ref-counting helper
third_party/miniz/       vendored zlib-header-aware inflate (tinfl), MIT
installer/Rpa7z.nsi      NSIS installer (finds 7-Zip, places the DLL, sets up .rpa)
tests/                   fixture generator + native end-to-end test
```

The portable core (`Pickle.cpp`, `RpaArchive.cpp`) has no Windows or COM
dependency and is exercised directly by `tests/test_rpa.cpp` against real
fixtures `tests/gen_fixtures.py` generates with Python's own `zlib`+`pickle`
-- mirroring Ren'Py's actual archiver algorithm, across every pickle
protocol Ren'Py could plausibly have used.

## Building

Needs mingw-w64 + cmake, which you probably don't have installed globally.
`docker/build.sh` runs everything in a throwaway, non-root container instead:

```
docker/build.sh
```

This builds and runs the native pickle/RPA parser tests with the host
compiler, cross-compiles `build-win/Rpa7z.dll` with mingw-w64, and packages
`installer/Rpa7zSetup-<version>.exe` with NSIS (also run from the same container --
`makensis` is a portable tool, not a Windows-only one). The DLL is
statically linked (`-static`) and stripped: its only DLL dependencies are
`KERNEL32.dll`, `msvcrt.dll`, and `OLEAUT32.dll` -- every supported Windows
install already has those, so there's nothing else to distribute alongside
it. It comes out to roughly 250KB; the installer, DLL included, to ~260KB.

If you have mingw-w64 and cmake installed directly:

```
cmake -S . -B build-native && cmake --build build-native && ctest --test-dir build-native
cmake -S . -B build-win -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64-x86_64.toolchain.cmake -DCMAKE_BUILD_TYPE=Release
cmake --build build-win
```

CI (`.github/workflows/build.yml`) runs the same Docker-based build on every
pull request and push to `master`, dry-runs the cosign signing, and uploads
`Rpa7z.dll` and the installer as build artifacts.

Releases come from release-please: merging its release PR tags the commit,
and `.github/workflows/release.yml` then builds, attests, signs and uploads
`Rpa7z.dll`, `Rpa7zSetup-<version>.exe`, `SHA256SUMS` and one
`.cosign.bundle` per file.

## Verifying a download

Every release file has a GitHub build provenance attestation and a keyless
cosign signature:

```
gh attestation verify Rpa7z.dll --repo non7top/rpa7z
cosign verify-blob --bundle Rpa7z.dll.cosign.bundle --certificate-identity-regexp '^https://github\.com/non7top/rpa7z/\.github/workflows/release\.yml@.+$' --certificate-oidc-issuer https://token.actions.githubusercontent.com Rpa7z.dll
```

Releases up to v0.1.4 predate this and carry neither.

## Installing

With [Scoop](https://scoop.sh):

```
scoop bucket add rpa7z https://github.com/non7top/rpa7z
scoop install rpa7z
```

This installs 7-Zip from Scoop's main bucket if it is missing and copies the
plugin into that copy's `Formats` folder. It does not touch a 7-Zip you
installed another way; use the installer below for that. After `scoop update
7zip`, run `scoop uninstall rpa7z` and `scoop install rpa7z` again, because a
new 7-Zip version starts with an empty `Formats` folder.

Or grab `Rpa7zSetup-<version>.exe` from the [latest release](https://github.com/non7top/rpa7z/releases/latest)
and run it (as admin -- it needs to write into `Program Files\7-Zip\`). It
finds your 64-bit 7-Zip install via its own registry key and drops
`Rpa7z.dll` into `Formats\` -- and only that file goes there; 7-Zip's own
codec loader unconditionally tries to load *everything* in that folder, so
nothing else this installer needs (the uninstaller, uninstall bookkeeping)
lives there. Those live in their own `Program Files\Rpa7z\` instead.

Optionally (it's a selectable component in the installer, checked by
default), it registers a per-user `.rpa` file association pointing at
`7zFM.exe`, so double-clicking a `.rpa` opens it in 7-Zip's file manager.
An uninstaller is included (Windows Settings -> Apps, or run
`Program Files\Rpa7z\Rpa7zUninstall.exe` directly).

Alternatively, install by hand: copy `Rpa7z.dll` into 7-Zip's `Formats`
subfolder (next to `7z.dll`, inside your 7-Zip install directory --
typically `C:\Program Files\7-Zip\Formats\`; create the folder if it
doesn't exist) and restart any open 7-Zip windows. `.rpa` files are then
extractable from 7-Zip's file manager (right-click -> 7-Zip) and the
command line (`7z.exe`) without the double-click file association the
installer sets up.

This is a Windows-only plugin: 7-Zip's DLL/COM plugin model is
Windows-specific. It does not work with `p7zip`/`7zz` on Linux, which uses
a different plugin mechanism.

## Licensing

Rpa7z's own code is MIT-licensed (see `LICENSE`). See
`THIRD_PARTY_NOTICES.md` for the vendored miniz component and for why the
7-Zip plugin ABI header (`src/sdk/Abi.h`) is an independently-authored
reproduction of interoperability facts rather than a vendored copy of
7-Zip's own (LGPL) SDK headers.
