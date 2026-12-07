# The built-in art gallery

Sketch-O-Tron comes with a gallery of pictures chosen to draw well on an Etch
A Sketch: subjects such as animals, plants, buildings, space, machines, faces
and patterns, an **Algorithm Showcase** whose pictures show what each look
does, **Calibration & Test** charts for checking a machine, and four sets of
line art drawn for the toy (**One-Line Classics**, **Vehicles**,
**Landmarks**, **Seasonal**). It is browsed
in the simple mode (`docs/KIOSK.md`, step 1 Picture, **Gallery**).

Requirements SOT-GAL-001..008 (`docs/requirements/sketch_o_tron.md`), design
ADR-000212 and ADR-000213 (line drawings), requests REQ-CHAT-20261205-008 (the owner's prompt:
`docs/ART_GALLERY_PROMPT.md`), REQ-CHAT-20261205-016 and REQ-CHAT-20261206-006
(the line art drawn for the toy).

![Subjects](images/kiosk/kiosk-8-gallery-subjects.png) ![Pictures](images/kiosk/kiosk-8-gallery-pictures.png) ![One picture](images/kiosk/kiosk-8-gallery-picture.png)

## Putting it on the card

The gallery is the folder `gallery` in the root of the memory card. It is
built on a computer (Python 3 with Pillow, and librsvg through PyGObject for
the vector pictures) and needs the desktop build for its analysis
(`build/debug/sot-art-lab`, `docs/BUILD_AND_TEST.md`):

```bash
python3 tools/gallery/build_gallery.py                                  # -> build/gallery (55 pictures, 9.9 MB), build/gallery-analysis
python3 tools/gallery/build_gallery.py --copy-to /media/$USER/CARD      # and copy it to CARD/gallery
```

Switch the device on with the card in. The device only reads the folder; to
change the gallery, copy a new one over it. The simulator uses it the same
way: `sketch-o-tron-sim --card DIR` with the folder in `DIR/gallery`.

## How it is used

* **Gallery** on the Picture screen: subjects (six to a page, with their
  number of pictures) → a subject's pictures (four to a page: thumbnail,
  name, difficulty) → one picture large with its difficulty, description and
  the looks it suits → **Next: Style**.
* **Next: Style** imports a copy of the picture into the library through the
  normal import (the copy is linked to its source: `gallery:<id>`), saves its
  best look as its conversion (the first recommended look this firmware has;
  **Lines** when it has none of them, as for every new picture, ADR-000215)
  and opens the Style screen at that look. The three looks (Lines, Pattern,
  Crosshatch) are still a tap away, **Lines** first: a picture's own line drawing when it has one, else
  the line drawing made on the device. Nothing moves before **Start drawing**.
* Choosing the same picture again uses the same copy; a deleted copy is made
  again when it is chosen. The copy is an ordinary picture from then on.
* **Default pictures.** At every start, the gallery's *starter* pictures
  that have not been added before are added to the library, the first
  starter shown first: a newer gallery copied to the card brings its new
  starters at the next start. Each starter is added once; a deleted one is
  not added again, and one that could not be added is tried again at the
  next start. A store that finds the gallery on its first start gets the
  starters instead of the four generated samples; a gallery without
  starters leaves the samples. A factory reset forgets which starters were
  added (`/cfg/gallery-starters`).

**Line drawings.** Each of the owner's 24 pictures also has a line drawing,
made on a computer by `tools/vectorize/vectorize.py` (`tools/vectorize/README.md`):
centre lines for thin ink, outlines and hatching for broad ink, and lines
with hatched tones for shading, routed as one continuous line that crosses as
little paper as possible. Each drawing was searched for and measured through the
device's own pipeline against the original: on average 94.6 accuracy, with at
least 95.8 % of each drawn line within 0.5 mm of the picture's ink and at least
94.6 % of the ink within 0.5 mm of a line (`examples/gallery/svg/measures.tsv`;
the side-by-side page is `build/vectorize/compare/index.html`). The copy of
such a picture keeps its drawing, and its first look is **Lines**, which draws
it as it is; the other looks convert the picture as before. A copy added before
its picture had a drawing gets it once, at the next start, with Lines as its look.
A look chosen for it later is kept. The same goes for a picture that an older
firmware seeded from the gallery's own files without linking it (the owner's
pictures first put on the board as PNGs): at a start it is recognised by its
name, size and picture, linked to its gallery picture and given the drawing; it
gives up that PNG, which the gallery holds (REQ-CHAT-20261205-020). A picture of
your own that only shares a name is left alone. The owner's pictures on the
board turned out to be linked already (the older firmware wrote the link but
did not read it back) and to hold such a PNG as well: a linked copy with a PNG
gives it up in the same way when its stored picture is still the gallery's,
and then gets the drawing (REQ-CHAT-20261205-021).

**A newer gallery's drawings.** When a rebuilt gallery is copied to the card
with drawings made again (for example the 24 drawings remade for the strict
no-lift joins, REQ-CHAT-20261206-002), a copy drawn from its gallery picture's
drawing gets the new one at the next start. Its look and settings are kept,
and the log says "The line drawing of '<name>' (<id>) was replaced by the
gallery's newer one (<old> -> <new> bytes)". A drawing of another size is
noticed at every start. A drawing of the same size is compared byte by byte
once for each gallery index; a rebuilt index changes with its drawings, and
`/cfg/gallery-lines` keeps the index's fingerprint. A copy whose drawing
could not be copied (a full card) keeps its old one and is tried again at the
next start. The first start after the 7.4 MB of remade drawings are copied to
the card writes them all into the library on the card, once.

**Adding pictures needs no new firmware.** Put the picture in
`examples/artwork/` (or anywhere the catalog can name), add it to
`examples/gallery/catalog.json` (with `"starter": true` to have it among the
pictures on the Picture screen), run `tools/gallery/build_gallery.py
--copy-to <card>` and put the card back. The device reads whatever gallery is
on the card.

## Line art drawn for the toy

Sixteen pictures are the project's own drawings, made for the toy instead of
converted from a picture (SOT-GAL-008, REQ-CHAT-20261206-006). They are in four
subjects of their own: **One-Line Classics** (House, Maze, Sailboat,
Lighthouse), **Vehicles** (Steam Locomotive, Vintage Car, Hot-Air Balloon,
Biplane), **Landmarks** (Eiffel Tower, Big Ben, Golden Gate Bridge, Mount
Fuji) and **Seasonal** (Snowflake, Christmas Tree, Jack-o'-Lantern, Heart).
None is a starter yet: the owner picks three from the simulated sheets
(below), which then take the places of Fern, Profile and Full Moon among the
default pictures.

* **Drawn by code.** `examples/gallery/make_line_art.py` draws them from
  `examples/gallery/line_art/` (one file a set; `engine.py` is the drawing
  engine). A picture is described like a flat illustration: opaque shapes
  from the back to the front, an outline of one to four passes side by side
  (a bold line from a stylus of one width), and hatching for tone (rows about
  two units apart read as black). Nothing is traced or copied
  (`examples/gallery/PROVENANCE.md`).
* **One line.** The engine turns the picture into a single route: it cuts the
  lines where they meet, refuses a picture whose parts no ink connects, and
  walks every line once in a postman's tour. Where the tour must pass a line
  a second time it goes back exactly over it. The One-Line Classics differ:
  a second pass is drawn beside the first, never over it, so each of them is
  a single stroke that does not go back over itself.
* **One file.** `examples/gallery/svg/<id>.svg` is both the picture the
  gallery shows and the drawing: its shapes are written in the order they
  are drawn (`data-sot-order="as-written"`), each starting where the one
  before ended, at most 400 points a shape. The **Lines** look draws it as it
  is, so the device's planner joins nothing: it counts no bridge and no line
  over blank paper. The other two looks convert the stored picture as for any
  picture.
* **From the corner, inside the margin.** Every picture has a frame on the
  border of the area inside the margin (519 x 348 units on the owner's
  machine, 3:2) and fills it. The line starts at the frame's corner, where
  the stylus comes in from the origin, so nothing is drawn along the border
  before the picture; no point lies in the margin.
* **10 to 25 minutes.** Each takes 13 to 19 minutes by the pipeline's own
  estimate.

Measured on the owner's machine (559 x 388 units, edge safe zone 20) through
the device's own pipeline and limits: minutes, movements, length and accuracy
by `make_line_art.py --measure` (`sot-art-lab score-svg`, as SOT-GAL-007
measures a line drawing: precision and recall are 1.000 for all sixteen, the
rest of the score is tone and structure); blank paper and bridges by the join
rule's report (`SOT_JOIN_REPORT=<file> build/debug/sot_unit_tests
join_rule_blank_paper_of_every_look_is_measured`, the rows `line-art`). The
way in is 0 units for each.

| Set | Picture | Minutes | Movements | Line | Accuracy | Blank paper | Bridges |
|---|---|---:|---:|---:|---:|---:|---:|
| One-Line Classics | House (`house`) | 14.6 | 5545 | 12.7 m | 97.3 | 0 units | 0 |
| One-Line Classics | Maze (`maze`) | 17.1 | 3491 | 14.6 m | 97.7 | 0 units | 0 |
| One-Line Classics | Sailboat (`sailboat`) | 13.5 | 4532 | 12.8 m | 96.2 | 0 units | 0 |
| One-Line Classics | Lighthouse (`lighthouse`) | 14.6 | 4706 | 12.5 m | 97.6 | 0 units | 0 |
| Vehicles | Steam Locomotive (`steam-locomotive`) | 18.8 | 6585 | 15.7 m | 95.8 | 0 units | 0 |
| Vehicles | Vintage Car (`vintage-car`) | 16.8 | 4655 | 14.6 m | 96.0 | 0 units | 0 |
| Vehicles | Hot-Air Balloon (`hot-air-balloon`) | 15.2 | 4404 | 12.9 m | 96.5 | 0 units | 0 |
| Vehicles | Biplane (`biplane`) | 16.2 | 4676 | 14.1 m | 96.4 | 0 units | 0 |
| Landmarks | Eiffel Tower (`eiffel-tower`) | 13.8 | 3356 | 12.6 m | 95.6 | 0 units | 0 |
| Landmarks | Big Ben (`big-ben`) | 14.9 | 4037 | 13.0 m | 95.4 | 0 units | 0 |
| Landmarks | Golden Gate Bridge (`golden-gate-bridge`) | 14.7 | 4492 | 13.1 m | 96.1 | 0 units | 0 |
| Landmarks | Mount Fuji (`mount-fuji`) | 13.1 | 3694 | 12.3 m | 96.6 | 0 units | 0 |
| Seasonal | Snowflake (`snowflake`) | 17.7 | 3773 | 16.2 m | 94.4 | 0 units | 0 |
| Seasonal | Christmas Tree (`christmas-tree`) | 19.1 | 6373 | 15.1 m | 95.4 | 0 units | 0 |
| Seasonal | Jack-o'-Lantern (`jack-o-lantern`) | 17.4 | 4667 | 15.3 m | 95.0 | 0 units | 0 |
| Seasonal | Heart (`heart`) | 14.7 | 2859 | 14.6 m | 96.4 | 0 units | 0 |

```bash
python3 examples/gallery/make_line_art.py                  # draw all sixteen again -> examples/gallery/svg/<id>.svg (byte for byte)
python3 examples/gallery/make_line_art.py --measure        # through the device's pipeline -> examples/gallery/svg/measures.tsv
python3 examples/gallery/make_line_art.py --check          # the committed drawings keep the rules (Python alone; a test suite)
python3 examples/gallery/make_line_art.py --no-draw --sheets tmp/new-pictures/sheets --joins <the join rule's report>
```

The last writes a sheet a picture (the simulated drawing at twice the toy's
size, the same at about the toy's size, the picture as the touchscreen stores
it, and its figures) and `contact-sheet.png` with all sixteen. Drawing needs
numpy, scipy and shapely; measuring and the sheets need `sot-art-lab`, Pillow
and librsvg, like the gallery builder. `build_gallery.py` gives every one of
the sixteen the difficulty **Advanced**: the rule below measures what the
device's own conversions make of the stored picture (the movements of its
Lines look and the minutes of its Pattern look), not the picture's own
drawing.

## What is in it

`examples/gallery/catalog.json` is the gallery's data: per picture its id,
name, file, kind (raster, vector, generated), categories, description,
source and licence, and whether it is a starter; showcase pictures list the
looks they demonstrate. `examples/gallery/PROVENANCE.md` says where every
picture comes from.

* **The owner's pictures** (24, `examples/artwork/*.jpeg`), identified and
  labelled from their content, published by the owner (PROVENANCE.md).
* **Vector art** (`examples/gallery/vector/*.svg`): the F-1 jet, a mandala, a
  spirograph, the café-wall illusion and the six calibration charts (lines,
  circles, checkerboard, grey steps, resolution wedges, alignment marks).
  `examples/gallery/make_art.py` writes them; the builder rasterizes them at
  the stored size. On the device they are pictures like any other.
* **Line drawings** of the owner's pictures (`examples/gallery/svg/<id>.svg`,
  above), drawn by the device as they are (ADR-000213): the device reads their
  lines as strokes for its one planner; it renders no fills and has no second
  drawing engine.
* **Line art drawn for the toy** (16, `examples/gallery/svg/<id>.svg`, above):
  `examples/gallery/make_line_art.py` writes them; the file is the picture
  (kind `vector`, rasterized by the builder at the stored size) and its line
  drawing at once.
* **Generated pictures** (`examples/gallery/generated/*.png`): a shaded
  sphere, clouds and a brick wall, and two of the regression images (a
  smooth portrait and a logo).

To add a picture: put the file under `examples/`, add an entry to
`catalog.json` (an id of `a-z 0-9 _ -`, ASCII text: the touchscreen font has
no other characters), record its source in PROVENANCE.md and build again.

## Recommended looks and difficulty

The builder runs `sot-art-lab analyze` (`tools/art_lab/art_lab.cpp`): every
picture is converted with every look through the device's own pipeline and
limits, for the owner's machine (559 × 388 units, edge safe zone 20), the
path is rendered as the stylus line, and the result is scored against the
picture:

* **structure**: how well the drawing's light and dark follow the picture
  (for outline looks, its edges), a band-pass correlation;
* **tone**: how close the drawing's local darkness is to the picture's;
* score = 50 × structure + 50 × tone. Ink match and SSIM are reported for
  comparison.

The three best looks are recommended, best first (a showcase picture: its
own looks, best first). **Lines** is one of the looks measured: for a picture
without a line drawing it is the line drawing made on the device (at the tier
of the embedded limits' work memory, Tier 3), and it is recommended where it
scores best (in the current bundle, for 9 of the 15 generated pictures and
charts). A picture with a line drawing recommends **Lines** first, then its
two best other looks, and its minutes are the drawing's. The report
(`build/gallery-analysis/report.md`) lists such a picture's drawing and the
device's line drawing of it as two rows. The difficulty adds two measurements that do not
depend on that choice, each 0–2 points:

| Measurement | 0 | 1 | 2 |
|---|---|---|---|
| Outline detail: movements of the Lines look | under 1000 | under 4800 | 4800 or more |
| Tone to fill: minutes of the Pattern look | under 11.9 | under 27 | 27 or more |

Easy is 0–1 points, Medium 2, Advanced 3–4. The thresholds were fitted when
the Line art and Photo looks were retired (REQ-CHAT-20261205-017): 37 of the
39 pictures kept their difficulty (then 14 Easy, 11 Medium, 14 Advanced). The
Pattern look's minutes were 10.5 and 24 until its marks were drawn at full
height (REQ-CHAT-20261205-003): its drawings take 13 % longer and the two steps
with them, which again keeps 37 of the 39 (Cat and Ancient Tree go from Advanced
to Medium). The bundle built before the line art had 10 Easy, 11 Medium and 18 Advanced: the
Lines look's movements have grown since its joins go back over ink
(ADR-000220; by 23 % on the image regression's pictures, VER-000112), and the
outline steps were not refitted then. With the sixteen pictures of line art,
all Advanced by this rule, the bundle has 10 Easy, 11 Medium and 34 Advanced. The
gallery recommends only the device's three looks, Lines, Pattern and
Crosshatch; a showcase picture's catalog entry may still name a retired look,
which is skipped, and the device ignores a retired look in a gallery built
before. The minutes shown are those of
the first recommended look. Every score is in
`build/gallery-analysis/report.md`.

## The bundle on the card

| File | Content |
|---|---|
| `index.tsv` | the index, UTF-8 text, tab-separated, one record per line |
| `<id>.gray` | the picture: 8-bit grey, 160 pixels on the long side (the device's stored size), in the stored image format |
| `<id>.t.gray` | its thumbnail, at most 64 × 48, the same format |
| `<id>.svg` | its line drawing, when it has one (flag `svg`): read by the device as a stream, never whole (the largest, Celtic Knot, is 732 KB of the 24 drawings' 7.4 MB; it is copied whole and drawn under the device's limits, `app_largest_gallery_line_drawing_is_drawn_under_the_device_limits`). The sixteen of the line art add 1.4 MB, the largest 142 KB |
| `PROVENANCE.md` | copied from `examples/gallery/` |

The stored image format is the one the library keeps its pictures in
(`core/image/image.cpp`): `SOTG`, the width and the height as 16-bit
little-endian numbers, the pixels row by row (one byte each, 0 black, 255
white), and the CRC-32 (as zlib's) of everything before it, little-endian.
The device reads a picture straight into memory: no decoding, 25.6 KB for
the largest. Format 1 had PNG files; decoding them needed several large
blocks of memory at once and failed on the board, so a format-1 gallery is
refused with a request to build and copy it again.

`index.tsv`, format 2:

```text
#sot-gallery <TAB> 2 <TAB> <number of pictures>
C <TAB> key <TAB> label
P <TAB> id <TAB> categories(a,b) <TAB> name <TAB> easy|medium|advanced <TAB> minutes
  <TAB> looks(a,b,c) <TAB> raster|vector|generated <TAB> WxH <TAB> flags(starter,svg)
  <TAB> description <TAB> source <TAB> licence
```

Lines starting with `#` after the first are comments; records of another
type, fields after the last and flags it does not know are ignored (a later
version may add them: the flag `svg` is ignored by firmware older than the line
drawings, which then shows those pictures as before). The
device (`core/storage/gallery.*`) reads the index once and keeps only the
categories (at most 16; the bundle has 14) and 16 bytes per picture (at most 256; the bundle has 55); it reads a
page of records, a picture or a thumbnail when it is shown. A record it
cannot read is skipped and named in the log; an index of another kind or
another format leaves no gallery; a missing picture file is reported when it is
used. Nothing writes to the folder.
