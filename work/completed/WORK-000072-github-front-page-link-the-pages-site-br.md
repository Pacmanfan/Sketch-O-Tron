# WORK-000072: GitHub front page: link the Pages site, bring the README and its documents up to date

**Test-Run:** 20261205T104716-4065636
**Status:** completed
**Type:** feature
**Request:** requests/processing/2026-12-05-we-also-need-to-link-the-https-req-chat-20261205-007.md
**Requirements:** SOT-NET-005
**Evidence:** VER-000074

## Scope

GitHub front page: link the Pages site, bring the README and its documents up to date

## Implementation

- `README.md` (the GitHub front page): the website link at the top; a "Where it stands" section replacing the pre-hardware status (motors "not yet on built hardware", attachment "being test-printed", "no motors are connected yet"); the documentation table with the online manual and build guide, KIOSK, GALLERY, CYD_CONFIGURATION, PERFORMANCE; the flash line points to the other board builds.
- `docs/GALLERY.md`: status paragraph (machine built and drawing; CAD still marked concept).
- `docs/KNOWN_LIMITATIONS.md`: browser use from a phone and its findings, the time estimate (configured speed, not the default machine), the V3 bring-up state, knob coupling, speed, drawing area and remaining hardware checks, from `hardware/electrical/v3/README.md` section 10 and `docs/PERFORMANCE.md`.
- `docs/requirements/sketch_o_tron.md`: SOT-NET-005 names the README link.
- Reviewed and current: `docs/site/index.html` (landing page), `docs/site/README.md`. The repository's About "Website" field is empty (GitHub API); setting it needs the owner's GitHub login (no `gh` or token on this machine), so it is left to the owner.

## Tests

- Documentation only: t2 static/process checks, doc_integrity PASS, drift_detect 0 FAIL.

## Regression impact and documentation

- No code. The GitHub front page changes on push.

## Traceability

REQ-CHAT-20261205-007 -> SOT-NET-005 -> WORK-000072 -> evidence (pending)

## Transitions

- 2026-12-05T15:46:12.962892+00:00 created in active by agent-dev-20261205003406-502352
- 2026-12-05T15:47:32.198791+00:00 active -> completed by agent-dev-20261205003406-502352
