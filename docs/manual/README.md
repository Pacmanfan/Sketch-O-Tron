# Sketch-O-Tron user manual

`index.html` is the user manual: fitting the device to the Etch A Sketch,
safety, first setup, the simple mode step by step, sending a picture from a
phone, every full-mode screen, the browser interface, setting up and
calibrating a machine (including the machine tests), the memory card,
troubleshooting and specifications. It is one self-contained page with no
outside resources, because the device's Wi-Fi has no internet. Open it from
this folder in any browser, or print it.

The pictures in `img/` are generated:

```bash
python3 docs/manual/build_manual.py              # touchscreen + browser screenshots, CAD previews
python3 docs/manual/build_manual.py --no-web     # without the browser test (no Node/Chrome)
python3 docs/manual/build_manual.py --cad-only   # only the pictures of the device (OpenSCAD)
```

They come from `sketch-o-tron-sim screenshots`, the browser test
(`tests/web/e2e.mjs`) and OpenSCAD: the pictures of the device use the
cameras of the CAD previews (`hardware/cad/build.py`) but the owner's colours
(`look = "owner"` in `hardware/cad/config.scad`: red body, clamps and gears,
silver gear covers, black letters on red), while the previews and the build
guide keep a colour per printed part. Rebuild them when a screen or the
device changes; the text in `index.html` is written by hand and is changed
with them.

## On the device

Copy this folder, as `manual`, to the root of the memory card (the device
must be off when the card goes in or out):

```bash
python3 docs/manual/build_manual.py --no-web --copy-to /media/$USER/CARD
```

With Wi-Fi on, the manual is then at `http://192.168.4.1/manual/`, and the
browser interface shows a **User manual** link (`GET /api/v1/device` reports
`"manual": true`). The web server serves only this folder's file types
(HTML, CSS, JS, images, video, JSON, text) and names (`docs/API.md`,
section 1). It is not built into the firmware: the application partition is
nearly full (1.90 of 2 MB).
