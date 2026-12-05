# Sketch-O-Tron on GitHub Pages

The user manual and the build guide are published on GitHub Pages:

* https://pacmanfan.github.io/Sketch-O-Tron/ — this folder's `index.html`
  (landing page);
* https://pacmanfan.github.io/Sketch-O-Tron/manual/ — `docs/manual/`;
* https://pacmanfan.github.io/Sketch-O-Tron/build/ — `docs/build/`.

The workflow `.github/workflows/pages.yml` assembles the site from these three
folders (leaving out the build scripts and READMEs) and deploys it whenever
one of them changes on `master`; it can also be run by hand (Actions → Pages →
Run workflow). The repository's Pages source must be set once to **GitHub
Actions** (Settings → Pages → Build and deployment → Source). It uses the
Node 24 majors of the Pages actions (`configure-pages@v6`,
`upload-pages-artifact@v5`, `deploy-pages@v5`); with the older
`upload-pages-artifact@v3` / `deploy-pages@v4` pair the deploy step failed with
"No artifacts named github-pages were found" although the upload had worked.

The pages are the same files as in the repository, so the build guide's links
to the manual (`../manual/index.html#...`) work there as they do locally.
Change the manual or the guide as usual (their READMEs say how the pictures
are generated); the site follows on the next push.
