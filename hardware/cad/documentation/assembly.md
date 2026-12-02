# Assembly, installation and service (revision 2)

Illustrations in `../exports/previews/`: `exploded.png`, `assembly_open.png`,
`detail_gear_left.png`, `detail_gear_right.png`, `detail_cyd.png`,
`detail_power.png`, `install.png`; for the clamps `clamp_exploded.png`,
`clamp_released.png`, `clamp_installed.png`, `clamp_section.png`.

![exploded](../exports/previews/exploded.png)

## Assembly sequence

Work with the body upside down for steps 1 to 4.

1. **CYD.** Put the board in tilted, card-slot edge first into the groove
   in the front wall, then lower it into the deck opening and onto its four
   mounts; four M3 x 4 screws into the threaded inserts (press the four short
   inserts into the mounts from below first, with a soldering iron). The screen ends up level with the deck
   top and the photoresistor under its light hole.
2. **Switch and jack.** Fit both in the front wall; wire them.
   **Name label** (`name_label_racing`, REQ-CHAT-20261201-001/-002), once the nuts are tight: glue
   it flat on the front wall, centred left to right (on the body's centre,
   not on the card slot, which is 4.9 mm off centre), with "3000" between
   the switch and the jack. Its top edge stays at least 1 mm below the card
   slot's finger recess. Thin double-sided tape or a few dots of
   gel superglue on the backing; keep glue off the edge so none squeezes out.
3. **Motors.** Push each motor into its pocket until its face is against
   the deck and its boss is in the deck bore, cable toward the front. Turn
   the body over and fix each motor with four countersunk M3 x 6 screws
   through the deck (heads flush; do this before the pinions go on, they
   cover the screws). Lead the cable through the port in the pocket wall into the centre
   section.
4. **Electronics.** Mount drivers and regulator on the base plate, connect,
   close the base plate with four countersunk screws. What goes where and
   every wire: `hardware/electrical/` (schematic, wire list, layout, and the
   power-up checklist to follow before the motors are plugged in).
5. Turn the body over. **Gears:** the herringbone teeth do not slide into
   mesh one gear at a time. Hold a pinion (insert already pressed into its
   hub) and its knob gear together, meshed, and lower the pair: the pinion
   onto the shaft with the insert over the ground flat, the knob gear into
   its bore in the deck. Set the pinion just clear of the deck, level with
   the knob gear, and tighten the clamping screw. They come off the same
   way, together.
6. **Gear covers (revision 4, REQ-CHAT-20261130-001): drop, slide, cap.**
   1. Hold the cover about 1.5 mm toward the toy from its place, with its
      three legs over the three slots, and lower it: the legs drop through
      and the rim sits on the deck.
   2. Slide it toward you until it stops (about 1.5 mm). The hooks on the
      legs are now under the deck.
   3. Press the shaft cap into the opening over the pinion. The cap's hollow
      fits round the pinion's hub, so the cover can no longer slide back: it
      is locked and cannot be lifted.

   To remove it: pull the cap out, slide the cover toward the toy, lift it
   off. Nothing bends, so nothing wears or breaks. Earlier covers did not
   lock or broke (revisions 2 and 3): print revision 4 and its caps.

## Wiring routes

```text
jack --> fuse --> switch --> 12 V terminal --> drivers, LM2596   front of the centre section, low on the base plate
motor leads --> front of the motor pocket --> cable port --> driver beside the port
CYD P3 / CN1 / soldered taps --> high, just under the board --> expander, drivers
```

The suggested arrangement and the reasons are in
`hardware/electrical/layout.png` and its `README.md` (section 6).

## Clamps

![clamp exploded](../exports/previews/clamp_exploded.png)

Per clamp (both sides use the same three parts; no tools, no hardware):

1. Turn the screw clockwise down through the thread in the top of the clamp
   frame until its head shows below the riser. The first time, run it right
   through and back once or twice.
2. Screw the pressure foot on: hold the knob, hold the foot flat face down
   under the screw's head and turn the foot clockwise (seen from above)
   about two and a half turns. The head's short thread is left-handed. When
   it is through, the foot drops a little and turns freely; it cannot be
   pulled off. (The screws and feet printed from `464bdf8` go into the new
   frames unchanged.)

To take the foot off again, hold the knob, pull the foot gently away from
the screw and turn it counter-clockwise (seen from above) until it comes
off. With the foot off, the screw turns out upward.

## Installing on the toy (no tools)

![install](../exports/previews/install.png)

1. Lay the toy flat, screen up, bottom edge toward you.
2. Hold the attachment above the toy's bottom edge, the two knob gears over
   the two knobs.
3. Lower it straight down, both clamps taken off, until its lower edge
   stands on the table. The toy, lying on the table, is then still about
   8 mm lower than its working height: the knob gears sit just over the tops
   of the knobs and do not grip them yet. The clamps lift the toy into
   place: as each jaw goes under the toy, the knobs rise into the sockets,
   and the toy's face comes up against the shoes under the ears. If a socket
   does not start, turn that knob a little. The gear covers and pinions
   must be fitted first: the knob pushing into its socket pushes the knob
   gear up, and only the cover's snaps and the pinion's mesh hold it down.

Then clamp it: see `clamp_system.md`. Removal: turn both clamp knobs back to their stop, pull both clamps off sideways, lift it straight up.

## Service

| To reach | Remove |
|---|---|
| Gears | gear cover (pull it off) |
| Knob gear | gear cover, then lift it out |
| Motor | gear cover, loosen the clamping screw, pull the pinion, four motor screws; the motor drops out underneath |
| microSD card | nothing: the opening in the front wall |
| Electronics, switch, jack, CYD, micro-USB | lift the attachment off, turn it over, base plate (4 screws) |
