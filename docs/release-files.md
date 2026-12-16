<!-- release-files -->
## Files in this release

| File | Platform | Architecture | What it is |
|---|---|---|---|
| `Rpa7z.dll` | Windows | x86-64 | The 7-Zip plugin on its own (copy it into 7-Zip's `Formats` folder) |
| `Rpa7zSetup-<version>.exe` | Windows | x86-64 | Installer for the plugin (needs administrator) |
| `SHA256SUMS` | any | any | SHA-256 of the files above |
| `*.cosign.bundle` | any | any | cosign signature bundle for the file with the same name |

There is no 32-bit, arm64 or Linux build. The plugin needs 64-bit 7-Zip on Windows.
