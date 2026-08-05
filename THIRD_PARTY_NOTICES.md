# Third-party notices

## miniz (tinfl) -- `third_party/miniz/`

Vendored from https://github.com/richgel999/miniz (`miniz_tinfl.c`,
`miniz_tinfl.h`, `miniz_common.h`, `miniz_tdef.h`, `miniz_zip.h`, `miniz.h`).
Only `miniz_tinfl.c` is compiled into Rpa7z (the zlib/deflate-aware inflate
implementation, used to decompress the RPA index blob); the other headers
are present only because `miniz_tinfl.c` includes the umbrella `miniz.h`,
which in turn declares the deflate/zip APIs we never call or link.

License: MIT (see `third_party/miniz/LICENSE`).

```
Copyright 2013-2014 RAD Game Tools and Valve Software
Copyright 2010-2014 Rich Geldreich and Tenacious Software LLC
```

`third_party/miniz/miniz_export.h` is **not** from upstream miniz -- it's a
one-line stand-in for the CMake-generated export header miniz normally
ships with, since we only ever build tinfl as a static object with no
dllexport/dllimport decoration needed.

## 7-Zip plugin ABI -- `src/sdk/Abi.h`

This project implements 7-Zip's native plugin interface (`IInArchive` and
related COM interfaces) so that `Rpa7z.dll` can be loaded by 7-Zip itself.
Doing that requires reproducing ABI facts that are part of that public,
documented, stable interface: interface GUIDs, vtable/method order and
signatures, calling convention, and the numeric values of well-known
property IDs (`kpidPath`, `kpidSize`, ...).

`src/sdk/Abi.h` and `src/sdk/ComBase.h` do **not** vendor 7-Zip's own SDK
source files (e.g. `CPP/7zip/Archive/IArchive.h`, `CPP/7zip/PropID.h`,
`CPP/Common/MyCom.h` from https://github.com/ip7z/7zip). Those files default
to LGPL-2.1-or-later per 7-Zip's own `DOC/License.txt` (any file without an
explicit "public domain" notice in the file itself). Instead, `Abi.h` is an
independently-authored, from-scratch header containing only the facts
needed for interoperability (GUID values, method order, property-ID
numbering) -- verified against the public ip7z/7zip source during
development, not copied from it. `ComBase.h`'s COM ref-counting helper
(`AddRef`/`Release`/`QueryInterface`) is a standard, generic pattern written
independently, not derived from 7-Zip's `MyCom.h`.

Facts (GUIDs, calling order, numeric IDs) required for binary
interoperability with another program's stable public interface are not
protectable expression; the specific wording/structure of 7-Zip's own
header files is, which is why those files are not reproduced here. This
project is not affiliated with or endorsed by 7-Zip or Igor Pavlov.

## Ren'Py / RPA archive format

No Ren'Py or unrpa source is vendored. The RPA header/index format facts
this project relies on (magic strings, offset/key encoding, XOR
obfuscation, prefix+length semantics) were verified against:

- `launcher/game/archiver.rpy` in https://github.com/renpy/renpy (the
  authoritative writer)
- https://github.com/Lattyware/unrpa (a widely-used independent reader,
  used here only as a second check on the writer's behavior)

during development, and are reimplemented from scratch in `src/RpaArchive.cpp`.
