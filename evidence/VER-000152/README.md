# VER-000152: what is here (WORK-000133, REQ-CHAT-20261206-014, closing record)

Recorded on 2026-12-08. The logs are the coordinator's board runs of
2026-12-07 on the owner's ESP32-2432S028R with the fifth part's images
("fix5": the code of VER-000147's run, hashes in
`../VER-000147/images-fix5-sha256.txt`). Nothing was run again for this
record. Headless Chrome was the phone on the access point, the serial port
read beside it.

## Shipped libraries (`stock`)

| File | What |
|---|---|
| `board-2026-12-07-flash-fix5-stock.txt`, `board-2026-12-07-boot-fix5-stock.log` | the backup, the image written at 0x10000 (2,209,872 bytes), the start: "ready: free heap 135112, largest block 51188, ... libraries stock" |
| `board-2026-12-07-phoneflow-fix5-stock.log`, `-browser.log` | the session of two pictures: Cat and Pinecone planned from the page, no notice, no step failed; 64 requests, 63 answered (the favicon's 404); lowest free heap 4,496 bytes, 23 received frames refused in the radio's driver |
| `board-2026-12-07-phoneflow-fix5-stock-wide.log`, `-browser.log` | seven pictures in one session: four planned; Elephant and Stone Bridge ended with "Not enough memory to plan this drawing. ..."; the picture chosen next did not show that failure; lowest free heap 2,172 bytes. **Lines 22 to 24 of the browser log:** a 507 on the artwork list and then the notice "Cannot read properties of null (reading 'artworks')": REQ-AUTO-20261208-001 |
| `board-2026-12-07-page-fix5-stock.log` | the page server's starts and stops: no failed try; one start refused for a closed connection on the port, dropped, then listening |
| `board-2026-12-07-looks-fix5-stock.log` | Pattern and Crosshatch on four pictures, access point off and on: all converted |
| `board-2026-12-07-split-fix5-stock-after.log` | the Gallery steps after the session |

## Rebuilt libraries (`all`)

| File | What |
|---|---|
| `board-2026-12-07-flash-fix5-all.txt`, `board-2026-12-07-boot-fix5-all.log` | the backup (second try), the image written (2,223,360 bytes, sha256 e7822196...), the start: "ready: free heap 166144, largest block 77812, ... libraries all". No scripted session was run on it |

## The owner's phone

The owner, 2026-12-08: "phone tests went well." No log exists. The board's
application read back on 2026-12-08
(`hardware/backup/cyd-board-2026-12-08-before-heapmin-4MB.bin`, not in the
repository) is byte-identical to the rebuilt-libraries image above; that the
owner's session ran on it is an inference.

## Not shown by this record

The third to fifth part's scripted sessions with the rebuilt libraries; the
owner's session itself; anything about REQ-AUTO-20261208-001 beyond the three
log lines.
