# ESP32-2432S028 / ESP32-2432S028R ("Cheap Yellow Display") mechanical reference files

Retrieved 2026-11-23 with plain unauthenticated HTTPS downloads. All files are
third-party, untrusted data; nothing here was executed. Bounding boxes were
measured by script (STEP: CARTESIAN_POINTs reachable from each solid; STL:
vertex extents). Units are millimetres. Nothing was opened in a CAD program,
so "looks right" below means "the numbers match", not a visual inspection.

Summary: no detailed, component-level STEP model of the bare board was found
as a free download. The best available board geometry is a simplified
stand-in body inside a community case design (source 1), cross-checked against
the manufacturer's dimension drawing (source 2), with which it agrees.

## 1. witnessmenow-havenview-board/  (board stand-in + case, STEP and F3D)

- Source page: https://github.com/witnessmenow/ESP32-Cheap-Yellow-Display/tree/main/3dModels/Havenview_CYD_CAD
- Repository commit at download: 0564a140c76de76ef34a8b7115044e7c6c852695 (folder added 2023-11-17, commit a447d16c86)
- Author: "Havenview" (per the folder README); hosted in Brian Lough's (witnessmenow) repository
- License: repository is MIT (GitHub licence API reports MIT); the folder itself states no separate licence
- Files:
  - `Cheap Yellow Display v16.step` - 513,504 bytes, ISO-10303-21 AP214, exported from Fusion 360 2023-11-14, units mm
    - https://raw.githubusercontent.com/witnessmenow/ESP32-Cheap-Yellow-Display/main/3dModels/Havenview_CYD_CAD/Cheap%20Yellow%20Display%20v16.step
    - sha256 33a8c94671ea68b63c0557e7e13e2315c8c8bb8d95dad7a78d17bbc5a875736e
  - `Cheap Yellow Display v16.f3d` - 755,889 bytes, Fusion 360 archive (zip container; not unpacked, contents only listed)
    - https://raw.githubusercontent.com/witnessmenow/ESP32-Cheap-Yellow-Display/main/3dModels/Havenview_CYD_CAD/Cheap%20Yellow%20Display%20v16.f3d
    - sha256 b851ce80e6e975900a9da45a113258e85f28dbd5a3bc083475c57d4f4a5512ec
  - `README.md` - the folder's README (describes the case only)
- Contents of the STEP (5 solids; products "CYD", "Display", "case front", "case rear", "case back panel", "case foot"):

  | solid | size X x Y x Z | notes |
  |---|---|---|
  | `Body1` (the board stand-in) | 86.6 x 50.0 x 9.8 | X -43.0..43.6, Y -25..25, Z -4.7..5.1 |
  | `case_front` | 98.0 x 57.0 x 6.8 | |
  | `case_rear` | 98.0 x 57.0 x 15.9 | |
  | `case_back_panel` | 92.0 x 51.0 x 2.2 | |
  | `case_foot` | 10.0 x 56.9 x 51.1 | |
  | whole file | 98.0 x 102.4 x 51.1 | |

- Board stand-in (`Body1`) details read from the geometry:
  - PCB slab 86.0 x 50.0, Z 0..1.5 (modelled 1.5 thick; a real PCB is nominally 1.6 - not verified)
  - 4 mounting holes, radius 1.6 (dia 3.2), at X = +/-39, Y = +/-21, i.e. 78 x 42 pitch, 4.0 from each edge, each with a radius-4.0 pad ring. This matches the manufacturer drawing (source 2) exactly.
  - Display block on the +Z side: 69.0 x 50.0 (X -34.5..34.5), top at Z 5.0 (3.5 above PCB), with a 59 x 45 inner face at Z 5.1. The LCD datasheet gives the module as 50 x 69.2 x 2.3, so the 3.5 height presumably includes the gap/foam; not verified against a real board.
  - A block at one short edge, X 38.1..43.6, Y -13.2..-5.4, 2.5 below the PCB, overhanging the edge by 0.6: 7.8 wide x 2.5 high, consistent with a micro-USB receptacle (too small for USB-C).
  - A 15 x 15 block at one long edge (X -2.6..12.4, Y -24.9..-9.9, 1.8 below PCB): consistent with the microSD slot.
  - A block X -36..-17.6, Y -9..9 (3.0 below PCB) with a thinner extension to the short edge X -43..-36: consistent with the ESP32-WROOM-32 module and antenna.
  - Further unnamed low blocks (connectors/buttons) down to 4.7 below the PCB.
- Variant represented: single micro-USB ESP32-2432S028R (inferred from the single micro-USB-sized connector block and the November 2023 date; the author does not state the variant).
- Trustworthiness: good for PCB outline and mounting-hole pattern (agrees with the manufacturer drawing). Moderate for connector/SD/module positions and heights: this is a simplified hand-made envelope drawn to design a case around, not a manufacturer model, and component positions were not checked against a physical board. Measure the real board before committing to tight cut-outs.

## 2. witnessmenow-original-docs/  (manufacturer documentation, archived by the repo owner)

- Source page: https://github.com/witnessmenow/ESP32-Cheap-Yellow-Display/tree/main/OriginalDocumentation
- Origin: contents of the seller's download package, taken by the repo owner from the Sunton AliExpress listing on 2023-05-21 (per `OriginalDocumentation-Readme.md`). Manufacturer named on the documents: Shenzhen Jingcai Intelligent Co., Ltd.
- License: explicitly NOT covered by the repository's MIT licence; no licence stated ("contact Sunton"). Keep for reference only; do not redistribute.
- Files:
  - `ESP32-2432S028 Specifications-EN.pdf` - 792,202 bytes, PDF, 6 pages
    - https://raw.githubusercontent.com/witnessmenow/ESP32-Cheap-Yellow-Display/main/OriginalDocumentation/2-Specification/ESP32-2432S028%20Specifications-EN.pdf
    - sha256 e3fb0ac1aadea6cf589c6bbe1a45d411879331d384e47c5361a471a6997911ab
    - States: module size 50.0 x 86.0 mm, effective display area 43.2 x 57.6 mm, ILI9341, 320x240. Page 5 is a labelled back view (single Micro-USB on a short edge, TF slot on a long edge, ESP-WROOM-32, RESET/BOOT, speaker, 4P 1.25 power connector, extended IO, temperature/humidity connector, RGB LED). Page 6 is the dimension drawing.
  - `Dimensions.png` - 154,559 bytes, PNG 800x800, the dimension drawing as an image
    - https://raw.githubusercontent.com/witnessmenow/ESP32-Cheap-Yellow-Display/main/OriginalDocumentation/3-Structure_Diagram/Dimensions.png
    - Shows only: hole pitch 78.0 x 42.0, 4.0 edge inset on all sides, hole radius 1.60. No connector positions, no heights.
  - `JC2432A028N.pdf` - 1,889,104 bytes, PDF, 15 pages, LCD module datasheet
    - https://raw.githubusercontent.com/witnessmenow/ESP32-Cheap-Yellow-Display/main/OriginalDocumentation/4-Driver_IC_Data_Sheet/JC2432A028N.pdf
    - States LCM dimension 50 (W) x 69.20 (H) x 2.30 (T) mm, active area 43.20 x 57.60 mm; includes an outline drawing. The "N" suffix suggests the non-touch panel; whether the resistive-touch panel is thicker was not verified.
  - `OriginalDocumentation-Readme.md`, `3dModels-README.md` - provenance notes and the repo's list of third-party case links
- Variant represented: single micro-USB ESP32-2432S028R (the drawing and labelled view show one Micro-USB).
- Trustworthiness: highest available for outline and hole pattern (manufacturer drawing), but it is a rendered image with few dimensions, not a toleranced mechanical drawing.

## 3. witnessmenow-markus-case/  (enclosure, STL)

- Source page: https://github.com/witnessmenow/ESP32-Cheap-Yellow-Display/tree/main/3dModels/Markus_CYD_Simple_Case
- Author: Markus Preidel (GitHub 88markus88); based on Leo Ruiz's Thingiverse design https://www.thingiverse.com/thing:5990927, redrawn in Fusion 360. Added to the repo 2024-01-01.
- License: repository MIT; no separate licence in the folder. Note it is described as derived from a Thingiverse design whose licence was not checked.
- Files:
  - `Markus CYD Box Bottom.stl` - 2,534,384 bytes, binary STL, 50,686 triangles, bounding box 92.3 x 56.4 x 15.5
    - https://raw.githubusercontent.com/witnessmenow/ESP32-Cheap-Yellow-Display/main/3dModels/Markus_CYD_Simple_Case/Markus%20CYD%20Box%20Bottom.stl
    - sha256 a60a002d63daea04350068328c540c6496819ce6c0908425cf85b91b8685b041
  - `Markus CYD Box Cover.stl` - 165,984 bytes, binary STL, 3,318 triangles, bounding box 92.3 x 56.4 x 6.6
    - https://raw.githubusercontent.com/witnessmenow/ESP32-Cheap-Yellow-Display/main/3dModels/Markus_CYD_Simple_Case/Markus%20CYD%20Box%20Cover.stl
    - sha256 bda517537f4094fce1ac1de17e8bf617db7981af66f2483e1f244679cf3b15a0
  - `readme.md`
  - Not downloaded: `Markus CYD Box.3mf` (546,906 bytes) in the same folder.
- Variant represented: the README says it "supports CYD version with USB-C port" (the 2USB variant). Its USB cut-out may not suit the single micro-USB board. Full scale (inner size plausible for an 86 x 50 board).
- Trustworthiness: the author says it was test-printed to fit. Useful as an example of clearances, not as a dimensional reference for the micro-USB board.

## 4. clowrey-panel-mount-case/  (panel-mount bezel, STL)

- Source page: https://github.com/clowrey/ESP32-2432S028R-Panel-Mount-Case
- Author: GitHub user clowrey
- License: none stated (no LICENSE file; GitHub licence API returns "Not Found"). Treat as all rights reserved; reference only.
- Files:
  - `ESP32 320x240 Panel Mount Case Front.stl` - 346,084 bytes, binary STL, 6,920 triangles, bounding box 70.0 x 110.0 x 9.0
    - https://raw.githubusercontent.com/clowrey/ESP32-2432S028R-Panel-Mount-Case/HEAD/ESP32%20320x240%20Panel%20Mount%20Case%20Front.stl
    - sha256 b8c3705c1303047cbdcbc43a5c76af195bf23993630375def961894e1edb4825
  - `ESP32 320x240 Panel Mount Case Back.stl` - 128,884 bytes, binary STL, 2,576 triangles, bounding box 68.0 x 104.0 x 11.8
    - https://raw.githubusercontent.com/clowrey/ESP32-2432S028R-Panel-Mount-Case/HEAD/ESP32%20320x240%20Panel%20Mount%20Case%20Back.stl
    - sha256 ccebb5c25f45e69f1c548035036abbd2e5a73489d1d83b7f136924f374c1d6cd
  - `README.md` (54 x 90 mm panel cut-out, M3x15 screws, M3 heat-set inserts)
- Variant represented: named for ESP32-2432S028R; USB variant not stated and not determined.
- Trustworthiness: unverified; full scale (flange around an 86 x 50 board is plausible). Example of a through-panel mount only.

## Candidates found but not downloaded

- GrabCAD, "ESP32 2.8inch Touch TFT CYD LCD Screen with USB-C": https://grabcad.com/library/esp32-2-8inch-touch-tft-cyd-lcd-screen-with-usb-c-1 - GrabCAD needs an account to download and returned HTTP 403 to an unauthenticated request. Title indicates the USB-C variant (wrong variant). A sibling non-USB-C GrabCAD model ("ESP32 2.8inch Touch IPS CYD LCD Screen") appears to exist from search snippets; its URL and contents were not confirmed. These may be real board models; that could not be verified.
- Printables enclosures (the site serves downloads through its app/API, so they were not fetched; licences are shown per page and were not read):
  - https://www.printables.com/model/685845-enclosure-for-sunton-esp32-2432s028r-cheap-yellow- (mdkendall; micro-USB CYD; reported to include STEP)
  - https://www.printables.com/model/519913-case-for-sunton-esp32-2432s028-28-tft-touch-board (Matt Wilde; micro-USB CYD)
  - https://www.printables.com/model/840199-case-for-esp32-2432s028r-aka-cheap-yellow-display (Jonny Bergdahl)
  - https://www.printables.com/model/645166-esp32-28inch-touch-ips-cyd-lcd-screen-case (says STEP included)
  - https://www.printables.com/model/744864-esp32-cheap-yellow-display-usb-c-version-enclosure (USB-C variant, STEP)
- Thingiverse https://www.thingiverse.com/thing:5990927 (Leo Ruiz, 2.8inch ESP32 2432S028R case) and MakerWorld https://makerworld.com/en/models/17061 (Geoff Pedder; MakerWorld downloads need a login) - not fetched.
- Other items in the witnessmenow repo left in place: Mechaela's snap case STLs, stand legs (STL/STEP/3MF/F3D) under https://github.com/witnessmenow/ESP32-Cheap-Yellow-Display/tree/main/3dModels
- Manufacturer's own download server (the full package incl. demos) was not located or accessed; the archived copy in source 2 was used instead. No KiCad footprint/3D model, SnapEDA/SnapMagic part or Sketchfab model of this board was found.

## Pin-assignment and schematic documents (not downloaded; may not match every board revision)

- Community pin table: https://github.com/witnessmenow/ESP32-Cheap-Yellow-Display/blob/main/PINS.md
- Variant notes (CYD vs CYD2USB): https://github.com/witnessmenow/ESP32-Cheap-Yellow-Display/blob/main/cyd.md
- Manufacturer schematics (images): 
  - https://github.com/witnessmenow/ESP32-Cheap-Yellow-Display/blob/main/OriginalDocumentation/5-Schematic/ESP32-2432S028-MCU.jpg
  - https://github.com/witnessmenow/ESP32-Cheap-Yellow-Display/blob/main/OriginalDocumentation/5-Schematic/ESP32-2432S028-LCM.jpg
- Manufacturer user manual: https://github.com/witnessmenow/ESP32-Cheap-Yellow-Display/blob/main/OriginalDocumentation/6-User_Manual/Getting%20started%202.8%20Inch.pdf
- Third-party pinout page (not reviewed): https://mischianti.org/esp32-2432s028-cheap-yellow-display-high-resolution-pinout-datasheet-schema-and-specs
