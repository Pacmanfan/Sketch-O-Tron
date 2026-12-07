# Examples

* `artwork/` — four of the synthetic regression images (see
  `tests/image_regression/make_images.py`), usable for trying the simulator
  or the browser upload; and the owner's 24 pictures for the gallery
  (`*.jpeg`, `gallery/PROVENANCE.md`).
* `gallery/` — the built-in art gallery's data (`docs/ART_GALLERY.md`):
  `catalog.json` (every picture, its categories, description, source and
  licence), `PROVENANCE.md`, the vector art (`vector/*.svg`) and generated
  pictures (`generated/*.png`) written by `make_art.py`, the line drawings of
  the owner's pictures (`svg/<id>.svg`, `tools/vectorize/vectorize.py`) and the
  sixteen pictures of line art drawn for the toy (`svg/<id>.svg` as well,
  written by `make_line_art.py` from the drawing code in `line_art/`). The
  card's bundle is built from it by `tools/gallery/build_gallery.py`.
* `conversion_profiles/soft-portrait.json` — a user conversion profile in
  the format of `POST /api/v1/profiles` (keys not given keep their defaults;
  the full list is in `docs/IMAGE_PROCESSING.md`).
* `drawing_jobs/*.sotj` — drawing jobs produced from the artwork with the
  built-in profiles Portrait, Line Art, Logo and Landscape, and `*.png`
  renderings of their paths (grey = the screen, dark = everything the stylus
  draws, including the joining lines). Format: `docs/DRAWING_JOB_FORMAT.md`.
  They can be imported with `POST /api/v1/jobs/import` or the "Import job
  file" button of the browser interface.

Regenerate a job:

```bash
build/debug/sketch-o-tron-sim convert --image examples/artwork/portrait.png --profile "Portrait" --out out/
```
