# Provenance of the built-in gallery

Every picture of the gallery (`catalog.json`, ADR-000212), where it comes from and
under what terms. **Rule:** a picture whose licence is not confirmed is not published
(pushed to the public repository or distributed on a card for others) until the owner
has confirmed it may be.

## Pictures supplied by the owner (24)

Added by the owner to `examples/artwork/` on 2026-12-05 and labelled from their content
(REQ-CHAT-20261205-008). They arrived with long generated file names and no record of
their origin; the names they arrived with are listed so the source can be traced.
**Licence: the owner's own.** Their origin was not recorded when they arrived, so they
were first kept out of the public repository. On 2026-12-05 the owner confirmed that the
pictures are the owner's to publish ("those images are mine to publish",
REQ-CHAT-20261205-013), after being told that *Bird Tessellation* is in the style of
M. C. Escher's tessellations, whose works are under copyright. They have been in the
repository since then.

| File | Picture | Size received | Received as |
|---|---|---|---|
| `ancient-tree.jpeg` | Ancient Tree | 512x512 RGB, 77481 bytes | `1LDDgtLLsFqcnu9J-Ku-Y1rc…` |
| `bird-tessellation.jpeg` | Bird Tessellation | 1000x1000 RGB, 186822 bytes | `XPvzB1Wv4pODLkWnLU_80hDa…` |
| `butterfly.jpeg` | Butterfly | 2048x1595 L, 213569 bytes | `doUgPhq7aKX8yjSQqZvWbwRw…` |
| `cat.jpeg` | Cat | 1000x1000 RGB, 153185 bytes | `4gMIyU_BfnQCdr_CX_rXCCYi…` |
| `celtic-knot.jpeg` | Celtic Knot | 2048x1447 L, 558607 bytes | `5KZFlQfnb8hj2Z8R4n0Somp8…` |
| `city-skyline.jpeg` | City Skyline | 2048x1683 RGB, 277122 bytes | `DaY3zLYegJzf5If_QeJVZyzw…` |
| `eagle.jpeg` | Eagle | 2048x1799 RGB, 433682 bytes | `sWKdwz-iVVTuhGQM7wFXtufn…` |
| `elephant.jpeg` | Elephant | 800x800 RGB, 89609 bytes | `Mdc3Ye2PsmnFp-pWi2Jaq-ON…` |
| `fern.jpeg` | Fern | 2048x2048 L, 311978 bytes | `vCfMRFHreMIqReGNtQi_sESQ…` |
| `flower-of-life.jpeg` | Flower of Life | 2048x2048 L, 423515 bytes | `X81zI36-zY3KRmsyI4mSUaA0…` |
| `full-moon.jpeg` | Full Moon | 2296x1987 L, 372126 bytes | `ExGOoD8wD7TPFKe0pdsXX_D8…` |
| `gothic-cathedral.jpeg` | Gothic Cathedral | 1024x1024 RGB, 158262 bytes | `xcyxzGjZLCxscXcOPTSaQIjO…` |
| `impossible-triangle.jpeg` | Impossible Triangle | 400x400 RGB, 7299 bytes | `A2pjcppZ8TYQrFE9-pb-xox8…` |
| `lone-tree.jpeg` | Lone Tree | 2048x1365 L, 466460 bytes | `wS3MskyQTdp_r61DG9fHZfuj…` |
| `owl.jpeg` | Owl | 842x599 RGB, 177274 bytes | `lqfBDe_tA1IzC-0mkE8YxHOL…` |
| `pagoda.jpeg` | Pagoda | 1588x1588 RGB, 242275 bytes | `_LHAhMZUuFzK7n2fdkLRSyLb…` |
| `pinecone.jpeg` | Pinecone | 500x500 L, 35451 bytes | `au9potvYaUbyganIkcUBjBk9…` |
| `pocket-watch.jpeg` | Pocket Watch | 500x500 L, 52165 bytes | `3W10xvrayrq1TUQxRRWNUeeF…` |
| `profile.jpeg` | Profile | 800x566 RGB, 7082 bytes | `Dk7mhtDxCA4IhovsSgRZNtQk…` |
| `roses.jpeg` | Roses | 1497x2002 RGB, 418564 bytes | `1cqvobPWneKqmk93aTC9xibw…` |
| `saturn.jpeg` | Saturn | 540x500 L, 51588 bytes | `Nr9vL750l7_Y_NVrJyBlWnnA…` |
| `seashell.jpeg` | Seashell | 1920x1659 RGB, 356698 bytes | `BQ9_trHeZAKlQPr-1ODKXzVp…` |
| `spaceship.jpeg` | Spaceship | 4000x4000 RGB, 913740 bytes | `fPIjObnOYs1WxY_Y0FsF1i39…` |
| `stone-bridge.jpeg` | Stone Bridge | 800x800 RGB, 130713 bytes | `JExEw4udlfOain0pfzFklhgM…` |

## The project's own pictures (31)

Original work of this project, made by code in this repository; the same terms as the
project's own source:

* `vector/*.svg` and `generated/*.png`, written by `make_art.py`: the F-1 Jet, Mandala,
  Spirograph, Cafe Wall Illusion, the six calibration charts, Shaded Sphere, Clouds and
  Brick Wall;
* *Smooth Portrait* and *Logo*: `examples/artwork/portrait.png` and `logo.png`, two of
  the synthetic regression images of `tests/image_regression/make_images.py`;
* the line art drawn for the toy (16, REQ-CHAT-20261206-006, SOT-GAL-008), written by
  `make_line_art.py` from the drawing code in `line_art/` as `svg/<id>.svg`:

  | Set | Pictures | Drawn in |
  |---|---|---|
  | One-Line Classics | House, Maze, Sailboat, Lighthouse | `line_art/classics.py` |
  | Vehicles | Steam Locomotive, Vintage Car, Hot-Air Balloon, Biplane | `line_art/vehicles.py` |
  | Landmarks | Eiffel Tower, Big Ben, Golden Gate Bridge, Mount Fuji | `line_art/landmarks.py` |
  | Seasonal | Snowflake, Christmas Tree, Jack-o'-Lantern, Heart | `line_art/seasonal.py` |

  Every shape of these sixteen is written out as code (coordinates, curves and hatching)
  on 2026-12-06 by the project's coding assistant (an AI model, not a person) at the
  owner's request. Nothing was downloaded, traced, copied or looked up: no artwork, photo,
  logo or font outline was used as a source. The landmarks
  are drawn from general knowledge of the shape of the places themselves, which are
  buildings and a mountain in public view; no existing picture of them was followed.
  *Mount Fuji* is the project's own composition of the mountain with a wave (the
  mountain large and left of centre, the wave rising from the right corner); it does
  not reproduce Hokusai's print or any other. The maze is generated by the code
  (a random walk with a fixed seed). `python3 examples/gallery/make_line_art.py`
  draws all sixteen again, byte for byte.
