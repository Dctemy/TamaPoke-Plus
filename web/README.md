# TamaPoke Plus web installer

A one-click page that flashes the firmware and loads the sprite packs (and optionally music) from the browser
(Chrome/Edge), with no Arduino or drivers. It uses [ESP Web Tools](https://esphome.github.io/esp-web-tools/) to
flash and **Web Serial** to send files to the board's storage with the firmware's `PUT` protocol (the same one as
`tools/send_sd.py`).

## Contents

- `index.html` - the page (flash, choose packs, send them).
- `manifest.json` - ESP Web Tools config (**generated**).
- `firmware/bootloader.bin`, `partitions.bin`, `boot_app0.bin`, `app.bin` - what the installer flashes, each at its
  own offset. They skip the NVS (`0x9000`-`0xE000`), so updating keeps the saved Pokémon, party, box and profile.
  Do **not** point the manifest at a merged image: it overwrites the NVS with `0xFF` and wipes the save. (**generated**)
- `packs/index.json` + `packs/region0..4.pack` - one sprite pack per region (Kanto, Johto, Hoenn, Sinnoh, Unova;
  normal + shiny; Kanto also carries `thumbs.bin`). **Generated** by `tools/build_web.py`.
- `packs/music.pack` - only if you build it yourself (see below); not published.

A pack is `"TPAK"`, u32 count, count x (u16 path length, path, u32 size), then the files back to back.

## Regenerate

After changing the firmware or the sprites:

```bash
# Arduino IDE 2: Sketch > Export Compiled Binary   (or: bash tools/build_web.sh, with arduino-cli)
python3 tools/build_web.py --version "Plus 1.1" --no-music
```

`--no-music` is for the public build. Without it, and with `music/battle.pcm` + `music/win.pcm` present (made with
`tools/make_music.py` from your own files), a "Battle music" option appears, for your own private copy of the page.
GitHub refuses files over 100 MB; the script warns if a pack gets close.

## Test locally

Web Serial and ESP Web Tools need a secure context: `https://` or `http://localhost`.

```bash
cd web && python3 -m http.server 8000
# open http://localhost:8000 in Chrome/Edge
```

## End-user flow

1. **Install firmware** - pick the USB port. Leave "Erase device" unticked to keep the save.
2. Tick the region packs you want.
3. **Connect board** (close the step-1 dialog first: only one program can use the port) and **Load selected packs**.
   Files already on the board with the same size are skipped.
4. Restart with the PWR button.

## Deploy (GitHub Pages)

Settings > Pages > Deploy from a branch > `main` / `(root)`. The installer is then at
`https://<user>.github.io/<repo>/web/`.

## Limitations

- Desktop **Chrome/Edge** only (Web Serial is not in Firefox/Safari).
- The 1.75C board has no SD card and stores sprites in a flash partition (see `PORTING.md`); the packs are meant for
  the SD-card boards.
