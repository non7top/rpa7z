# assets

`rpa7z.ico` is the shipped icon. It's embedded into `Rpa7z.dll` as a
resource (see `src/Rpa7z.rc`), used by the installer's UI, and pointed at by
the `.rpa` file association's `DefaultIcon` registry value.

It carries 8 frames -- 16, 24, 32, 48, 64, 96, 128 and 256px, all 32bpp with
alpha -- each hand-tuned at its own size rather than downscaled from one
master, so the folder shape stays readable at 16px where the character art
necessarily loses detail.

## Design sources (.psd) are deliberately not in this repo

The layered Photoshop sources are kept outside version control. They total
several MB, and git stores a whole new copy of a binary file on every
revision, so committing them would permanently grow every clone of a repo
whose actual build output is a ~250KB DLL. Nothing in the build reads them
either -- only the exported `.ico` is a build input.

Keep them wherever you keep design work. If they ever need to be
version-controlled, put them in a separate git-lfs-backed repo rather than
here.

## Re-exporting the icon

Photoshop's `.ico` export writes every frame as an uncompressed BMP/DIB,
which for a full 16..256px set runs ~410KB -- larger than the entire DLL it
gets embedded into. `optimize_ico.py` rebuilds such a file, re-encoding the
frames that get smaller as PNG (Windows has read PNG-compressed frames
inside `.ico` since Vista, well below this project's Win7+ target) and
leaving the small frames as DIBs, where PNG overhead would exceed the raw
pixels. That cut the current icon 410KB -> 157KB with all 8 frames
pixel-identical (PNG is lossless; verified frame-by-frame after rebuilding).

It needs Pillow, so run it in a container rather than installing anything on
the host:

```
docker run --rm -v "$PWD:/work" -w /work debian:12-slim bash -c \
    'apt-get update -qq && apt-get install -y --no-install-recommends -qq python3-pil >/dev/null
     python3 assets/optimize_ico.py exported.ico assets/rpa7z.ico'
```
