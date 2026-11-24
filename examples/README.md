# Examples

* `artwork/` — four of the synthetic regression images (see
  `tests/image_regression/make_images.py`), usable for trying the simulator
  or the browser upload.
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
