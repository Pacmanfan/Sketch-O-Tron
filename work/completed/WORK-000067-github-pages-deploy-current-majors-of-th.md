# WORK-000067: GitHub Pages deploy: current majors of the Pages actions

**Test-Run:** 20261204T230029-577460
**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-04-try-to-get-that-web-pages-push-req-chat-20261204-003.md
**Requirements:** SOT-NET-005, SOT-MECH-009
**Evidence:** VER-000069

## Scope

GitHub Pages deploy: current majors of the Pages actions

## Implementation

- `.github/workflows/pages.yml`: GitHub Pages was enabled by the owner, and run 47475958854 (beb721b) uploaded the `github-pages` artifact (3993039 bytes) with `upload-pages-artifact@v3`, but `deploy-pages@v4` failed with "No artifacts named github-pages were found". The actions now use their current Node 24 majors: `checkout@v6`, `configure-pages@v6`, `upload-pages-artifact@v5`, `deploy-pages@v5` (releases checked on the GitHub API). The `.nojekyll` file is dropped: an artifact deployment is not run through Jekyll and `upload-pages-artifact` since v4 leaves dotfiles out.
- `docs/site/README.md`: names the action versions and the old failure.

## Tests

- No local test can run a GitHub workflow; the workflow parses as YAML, and the t2 run linked as **Test-Run:** covers the repository checks. The real check is the Pages run on GitHub after the push and the site answering at https://pacmanfan.github.io/Sketch-O-Tron/ (recorded in the evidence).

## Regression impact and documentation

- Affects only the Pages deployment; firmware, simulator and tests do not use the workflow. `docs/site/README.md` updated.

## Traceability

REQ-CHAT-20261204-003 -> SOT-NET-005, SOT-MECH-009 -> WORK-000067 -> evidence (pending)

## Transitions

- 2026-12-05T03:59:50.973865+00:00 created in active by agent-dev-20261204225933-f28013
- 2026-12-05T04:06:17.959408+00:00 active -> completed by agent-dev-20261204225933-f28013
