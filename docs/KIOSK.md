# Using Sketch-O-Tron: the simple mode

Sketch-O-Tron starts in its simple mode: three steps, large buttons, no
settings. Everything else is in **full mode**, behind the gear at the top
right. The pictures below are the touchscreen itself (simulator, 320 × 240).

The strip at the top shows where you are: **1 Picture · 2 Style · 3 Draw**.
Back is always at the bottom left, the next step at the bottom right
(amber).

## 1 Picture

![Picture](images/kiosk/kiosk-1-picture.png)

* ◀ ▶ or a tap on the picture show the other pictures. The amber frame and
  ✓ mark the picture chosen last.
* **Next: Style** takes the picture shown.
* **Gallery** opens the built-in gallery (below).
* **Phone** adds your own picture (below). Without Wi-Fi (a board built
  without it) there is only **Gallery**.

### Gallery

![Subjects](images/kiosk/kiosk-8-gallery-subjects.png) ![Pictures](images/kiosk/kiosk-8-gallery-pictures.png) ![One picture](images/kiosk/kiosk-8-gallery-picture.png)

The pictures that come with Sketch-O-Tron, in subjects (with an **Algorithm
Showcase** and **Calibration & Test** charts): a subject's pictures show
their thumbnail, name and difficulty (Easy, Medium, Advanced); one picture
shows what it is and the looks it suits. **Next: Style** adds a copy to the
pictures (once) and opens Style at its best look. The gallery is a folder on
the memory card (`docs/ART_GALLERY.md`); without it the screen says how to
add it.

### From phone

![From phone: the code that joins the Wi-Fi](images/kiosk/kiosk-6-phone-waiting.png) ![A phone has joined: the code of the address](images/kiosk/kiosk-6-phone-joined.png) ![Received](images/kiosk/kiosk-6-phone-received.png)

1. Tap **Phone**. Sketch-O-Tron switches on its own Wi-Fi network (no
   password, no internet).
2. Point your phone's camera at the QR code on the screen and accept
   joining the network. (Or join the network shown, in the phone's Wi-Fi
   settings.)
3. When the phone has joined, the screen says "Phone joined" and shows a
   new QR code. Scan it too: it opens the address shown. (Or type the
   address in the phone's browser.)
4. Upload a picture in the page that opens.
5. "Picture received" appears. Tap **Continue**: the Wi-Fi switches off and
   the picture opens in Style.

There is one code at a time. The first one joins the Wi-Fi; it holds the
network's name and that it has no password. The second one holds exactly
the address shown. If the phone leaves the network, the first code comes
back. The name and the address stay on the screen all the time.

**Cancel** also switches the Wi-Fi off. Sketch-O-Tron never needs Wi-Fi for
anything else.

## 2 Style

![Style](images/kiosk/kiosk-2-style.png)

A new picture starts on **Lines**. **Tap the picture** to see it drawn in the next look:

| Look | What it draws |
|---|---|
| Lines | one line drawing of the picture: its outlines and its shadows hatched, as one continuous line. For a picture that has its own line drawing (the owner's gallery pictures, an uploaded SVG) that drawing as it is; for any other, a line drawing made by Sketch-O-Tron (its detail follows the free memory; a note says when it was less). No buttons to adjust |
| Pattern | lines with a regular pattern |
| Crosshatch | crossed lines for the shadows |

After Crosshatch a tap goes back to Lines. The owner kept these three
(REQ-CHAT-20261205-017); a picture saved with one of the looks this screen
had before (Photo, Halftone, One line, Line art, Sketch, Outline + shading)
opens on Lines. The full mode still has every algorithm and profile.

* The buttons on the right change that look: tap to step through their
  choices.
* **Detail** at the bottom: Low, Normal or High (not for Lines).
* The picture is the real path the stylus will follow. While it is being
  prepared, a bar runs under it.
* **Next: Draw** when you like it.

## 3 Draw

![Draw](images/kiosk/kiosk-3-draw-ready.png)

1. **Start point.** If it says "Set it", tap it. Move the dot to the
   top-left corner of the toy's screen with the arrows, then tap **Start
   here**.
   * Tap an arrow to move a little, hold it to keep going.
   * When a start point is known and the stylus is elsewhere (after a
     drawing, or after switching on) it says **Home**: tap it and the stylus
     goes back to the start, which draws a line. The start point screen shows
     the same **Home** button whenever a start point is set and the stylus is
     elsewhere.
   * **Switching on.** If the machine was stopped normally before it was
     switched off, it remembers the start point and where the stylus is:
     the note says "Kept from the last stop. Tap Home." Tap **Home**, erase,
     and draw. If the power went off while it was moving, or a setting of
     the machine was changed, it does not trust the old place and asks for
     the start point again ("Set it"). Turning the knobs by hand while it is
     off moves the stylus where the machine cannot see it: then set the
     start point again (after Home, tap the tile, which shows "Set ✓", and
     move the dot to the corner). See SOT-POS-003.

   ![Start point](images/kiosk/kiosk-3b-start-point.png)
2. **Erase screen.** Shake the toy until the screen is clean, then tap 2 so
   it says "Done". Sketch-O-Tron cannot see the screen: this is your answer.
   If the stylus moves again, you will be asked again.
3. **Start drawing.**

If it says **Too big for the drawing area**, the drawing area set in full
mode is smaller than the drawing. Ask whoever looks after the machine.

## Drawing

![Drawing](images/kiosk/kiosk-4-drawing.png)

* **Pause** and **Resume**.
* **Stop** ends the drawing for good; it asks first.
* Keep the toy still.
* The time left is shown only when Sketch-O-Tron can know it.

When it is done: **Draw again** draws the same picture once more (start
point and erasing first), and **New picture** goes back to step 1. If the
power went off during a drawing, the drawing is not continued: start it
again.

## Full mode

**Hold the gear** at the top right for 2 seconds, then tap **Open**.

Full mode has everything:
* all algorithms and settings;
* the picture library;
* saved drawings;
* manual control;
* calibration;
* diagnostics.

**Simple mode** at the top of its main screen comes back here. Settings,
System, **Start in simple mode** chooses which mode Sketch-O-Tron starts in.

Drawings made in the simple mode are tidied automatically: each picture
keeps its latest one. Drawings saved in full mode, and drawings of favourite
pictures, are never removed.
