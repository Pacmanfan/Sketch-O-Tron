# Etch A Sketch (classic, No. 33700) reference models - sources

Retrieved 2026-11-23. All files were downloaded anonymously (no account, no login) from
Printables via the download links the site issues to anonymous visitors. Download links are
time-limited (24 h) redirects to `files.printables.com`; the URLs below are the ones that were
served on the retrieval date.

**No model of the exact No. 33700 was found.** Nothing found anywhere names the 33700 part
number. The body model below is a hobbyist model of "an etch a sketch" (classic red full-size
shape) and must be treated as an approximation until checked against the physical toy.

Files are untrusted third-party data. Bounding boxes were measured by parsing the files
(3MF/STL vertices, STEP vertex points, DXF entities); nothing was opened in a CAD package.

## 1. Body model (approximation, not confirmed 33700)

Directory: `printables-153135-uamo/`

- Source page: https://www.printables.com/model/153135-etch-a-sketch-3d-model
- Title / author: "Etch-a-Sketch 3D Model" by Printables user **uamo** (handle `oarnaur`), published 2022-03-21
- Page summary (whole description): "Dimensionally accurate model of an etch a sketch". No model number, no statement of how it was measured.
- License as stated on page: **Creative Commons - Public Domain** (CC0)

| File | Size (bytes) | Direct URL | Type |
|---|---|---|---|
| `cnc-etch-a-sketch.step` | 2,566,003 | https://files.printables.com/media/prints/153135/stls/1439044_c3f723d6-9fe0-470d-8e75-bf8debe381c2/cnc-etch-a-sketch.step | STEP AP214, mm, Fusion 360 export ("CNC Etch A Sketch v19"), 6 solids |
| `etch-a-sketch.3mf` | 508,069 | https://files.printables.com/media/prints/153135/stls/1439043_125526ca-4d9c-4514-88fb-609d3b613f99/etch-a-sketch.3mf | 3MF mesh, mm, 6 named objects, 35,448 triangles |
| `preview.png` | 253,674 | https://media.printables.com/media/prints/153135/images/1439045_54406f5a-2f77-465d-bb16-a7df4a8a957b/screen-shot-2022-03-20-at-85524-pm.png | Page's render of the model |

Measured (STEP and 3MF agree exactly; units mm; origin is the left knob axis):

| Feature | Value |
|---|---|
| Overall bounding box incl. knobs | 227.50 x 186.00 x 42.80 |
| Body only ("Main Red thing" + "Back Plate") | 227.50 x 186.00 x 31.90 (red shell 25.40 + back plate 6.50) |
| Knob outer diameter | 28.29 (fine knurled, 90 flutes) |
| Knob height | 12.35 (top is 10.90 above the front face) |
| Knob centre-to-centre | 190.38 |
| Knob axis to left/right body edge | 18.56 |
| Knob axis to bottom body edge | 18.56 |
| Knob shaft diameter | 5.70 (plain round in the model) |
| Body corner radius (plan view) | 2.0 |

Judgement:
- Full scale (1:1, mm). It is smaller than the commonly quoted ~241 x 191 x 38 mm (9.5 x 7.5 in):
  width 227.5 vs 241 (-5.6 %), height 186 vs 191 (-2.6 %). It is close to a retailer listing for the
  Spin Master classic (22.86 x 18.73 x 4.45 cm, seen in a web search snippet, not verified at source).
  Which figure matches a real 33700 is NOT verified - measure the toy.
- The knob diameter (28.29) is corroborated by the two independent adapter designs below (both use a 28.3 mm bore).
- Simplified model: flat-ish shell, plain screen recess, no back-side detail, logo or feet. The
  back plate has 4 holes (dia 6/10 counterbore) and a ~60-63 mm central opening that look like
  the author's own additions for a CNC project (the STEP is named "CNC Etch A Sketch"), not toy features.
- Knob spacing (190.38), knob height and shaft diameter are single-source and unverified.

## 2. Knob adapters / stepper couplers (secondary)

### 2a. `printables-656401-spencer-lee/`

- Source page: https://www.printables.com/model/656401-stepper-mount-for-etch-a-sketch
- Title / author: "Stepper Mount for Etch A Sketch" by **Spencer Lee**, published 2023-12-06
- License as stated: **Creative Commons - Attribution** (CC BY)
- What it is: stepper motor mounts that clamp on the toy, plus a coupler that clamps on the motor shaft and press-fits over the stock knob. Not a model of the toy. The page does not say which Etch A Sketch model it fits.
- Direct URL base: `https://files.printables.com/media/prints/656401/stls/`

| File | Size (bytes) | URL suffix | Measured bounding box (mm) |
|---|---|---|---|
| `motor-coupler.stl` | 565,884 | `5284984_63238bc8-2676-41be-bf6f-67dddaebed3f_7f5fbf14-fe52-4300-9f91-2d4784686e1d/motor-coupler.stl` | 30.96 dia x 23.81; knob socket ~28.3 dia x ~8 deep then tapering; motor bore ~5.2 dia |
| `motor-mount.stl` | 344,584 | `5284986_d1bcb8b0-fc60-4b18-afd8-7573485c6937_f448332a-153c-415f-8dc0-ecbc14b142dc/motor-mount.stl` | 60.33 x 63.50 x 50.80 |
| `motor-mount-mirrored.stl` | 344,384 | `5284983_3c4e55a3-8ad7-4fa9-9d8d-f63b9607d70e_50050f78-aa18-4d16-8983-388c4e83f077/motor-mount-mirrored.stl` | 60.33 x 63.50 x 50.80 |
| `back-plate.stl` | 59,684 | `5284987_140a44af-80e6-492a-b17d-c168555f2b9d_0e80015d-e6bd-44b8-b212-6b318e727650/back-plate.stl` | 247.65 x 6.35 x 50.80 |
| `back-plate.dxf` | 23,859 | `5284988_babadf71-d20c-4fc9-a5b2-8512fc9456b6_28f54bbf-d700-4bda-9445-7e3688816a2f/back-plate.dxf` | 9.75 x 2.00 **inch** (DXF units are inches) |
| `front-plate.stl` | 39,084 | `5284985_cf6d2502-147b-48c5-a7e5-f0181b107376_46dcb8bd-4c98-4e0d-85bd-785ad271db16/front-plate.stl` | 146.05 x 6.35 x 50.80 |
| `front-plate.dxf` | 22,395 | `5284989_7e079648-01ca-4f9e-a5bb-66839d10ff91_8a5c13bc-01f1-40c8-984b-1e21688add75/front-plate.dxf` | 5.75 x 2.00 inch |

Not downloaded from this page: the SolidWorks sources (`Motor Mount.SLDPRT`, `Motor Mount Mirrored.SLDPRT`,
`Motor Coupler.SLDPRT`, `Front Plate.SLDPRT`, `Back Plate.SLDPRT`, `Full Assy.SLDASM`) - freely available, skipped as proprietary binaries.

Note: the 247.65 mm (9.75 in) back plate spans the toy with the motor mounts at its ends, which
hints at a body wider than the 227.5 mm of model 1, but the assembly was not reconstructed, so this
is NOT a verified body width.

### 2b. `printables-1893415-bricks-and-brains/`

- Source page: https://www.printables.com/model/1893415-knob-caps-for-an-etch-a-sketch-lego-gear-and-band
- Title / author: "Knob caps for an Etch A Sketch: LEGO gear and band versions" by **Bricks and Brains**, published 2026-10-28
- License as stated: **Creative Commons - Attribution** (CC BY)
- Author's stated fit: "knob 28 mm diameter, 14 mm tall (measure yours first). Bore 28.3 mm (0.3 mm clearance)"; cap sits on the face of the toy. Described as for "a classic Etch A Sketch"; no model number.

| File | Size (bytes) | Direct URL | Measured |
|---|---|---|---|
| `knob-cap-gear40t.stl` | 303,984 | https://files.printables.com/media/prints/3e5dfeb2-ebbb-465a-91cc-2589ea99aba5/stls/14260955_bf80c90d-2221-4ef9-8806-0cabaf828314_e16ed0ce-762f-4101-a853-9a9af534c21a/knob-cap-gear40t.stl | 41.39 x 41.39 x 17.00 mm; bore 28.3 dia x 15 deep; 40T module 1 gear |
| `knob-cap-lipped-band.stl` | 256,084 | https://files.printables.com/media/prints/8df9d3e9-4425-4bc6-8c5c-bdc2fa70a633/stls/14260956_a711efb9-f87b-45d9-bdc4-18e5de973aa1_5fe3f61f-6ad9-469e-b4f1-1f8cd90b7ce7/knob-cap-lipped-band.stl | 35.30 x 35.30 x 16.30 mm; bore 28.3 dia |

Discrepancy to note: this author states the knob is 14 mm tall; model 1 has the knob 12.35 mm tall (10.9 mm proud of the face).

## 3. Candidates found but not downloaded

| Candidate | URL | Why not downloaded |
|---|---|---|
| NEMA 17 CNC Etch A Sketch (MotorGo LLC), CC BY-NC-SA, 15 STEP files (front/top clamps, back frame, stepper blocks, 18T/81T gears) | https://www.printables.com/model/1011848-nema-17-cnc-etch-a-sketch | Freely downloadable; skipped because of the two-adapter limit. Clamp parts wrap the toy body, so they would be a good cross-check of body size. |
| Every Flavor Robotics - Etch A Sketch Camera (MotorGo LLC), CC BY, 29 STEP files incl. "Helical 1M 66T - KNOB GEAR" | https://www.printables.com/model/884473-every-flavor-robotics-etch-a-sketch-camera | Same reason. |
| NikodemBartnik/CNC-Docking-Station-For-Etch-A-Sketch (`mechanics/gear knob.stl`, holder, support) | https://github.com/NikodemBartnik/CNC-Docking-Station-For-Etch-A-Sketch | No license in repo; two-adapter limit. Same project as MakerWorld model 2339626. |
| sui001/etchatron (GT2 40T/60T knob pulleys) | https://github.com/sui001/etchatron | No license in repo; two-adapter limit. |
| lucy-chapar/SketchyBot (front plate, back cover STLs, 28 MB assembly zip) | https://github.com/lucy-chapar/SketchyBot | Non-standard license, not reviewed; contents not inspected. |
| jeffreyburt/CNC-Etcha-a-Sketch (`full cad v22.stl`) | https://github.com/jeffreyburt/CNC-Etcha-a-Sketch | Downloaded, inspected, then deleted: contains only the motor rig (no toy body), motor spacing 130.8 mm, so it is for a different/smaller toy. No license. |
| Escher - Arduino Controlled Etch-a-Sketch; BenJackson CNC Etch-A-Sketch gears (Thingiverse) | https://www.stlfinder.com/model/escher-arduino-controlled-etch-a-sketch-8hI5RvAy/3124310 , https://makezine.com/2011/03/11/print-your-own-cnc-etch-a-sketch-gears/ | Seen only via aggregator/article; Thingiverse pages and licenses not inspected. Gear/bracket sets, not body models. |
| Rube Goldberg Etch-A-Sketch (GrabCAD, SolidWorks + STL) | https://stlfinder.com/model/rube-goldberg-etch-a-sketch-cjrGDP6f/630291 | GrabCAD requires a login to download. It is a custom gantry build, not the toy. |
| "Etch-A-Sketch (from Toy Story)" SketchUp model, 478 polygons, inches | https://embed-3dwarehouse-classic.sketchup.com/model/fa63a7582f4169e094931fa978f4cca3/Etch-A-Sketch-from-Toy-Story | 3D Warehouse download needs a sign-in; low-poly visual model, unlikely to be dimensionally faithful. |
| CNC A Sketch (MakerWorld) | https://makerworld.com/models/2339626 | MakerWorld download needs a login. |

## 4. Not verified

- That any file here represents No. 33700 specifically.
- The real toy's body size, knob spacing, knob height and shaft diameter (no physical measurement, no manufacturer drawing found).
- Thingiverse, GrabCAD, Thangs, MakerWorld, Cults3D, MyMiniFactory and Sketchfab were searched through a web search engine only, not through each site's own search; a body model could exist there that the search engine did not surface.
