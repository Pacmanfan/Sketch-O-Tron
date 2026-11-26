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
3. **Motors.** Push each motor into its pocket until its face is against
   the deck and its boss is in the deck bore, cable toward the front. Turn
   the body over and fix each motor with four countersunk M3 x 6 screws
   through the deck (heads flush; do this before the pinions go on, they
   cover the screws). Lead the cable through the port in the pocket wall into the centre
   section.
4. **Electronics.** Mount drivers and regulator on the base plate, connect,
   close the base plate with four countersunk screws.
5. Turn the body over. **Gears:** the herringbone teeth do not slide into
   mesh one gear at a time. Hold a pinion (insert already pressed into its
   hub) and its knob gear together, meshed, and lower the pair: the pinion
   onto the shaft with the insert over the ground flat, the knob gear into
   its bore in the deck. Set the pinion just clear of the deck, level with
   the knob gear, and tighten the clamping screw. They come off the same
   way, together.
6. **Gear covers:** press each on until its three tongues snap under the
   deck, then press the shaft caps in.

## Wiring routes

```text
jack --> switch --> regulator / drivers        front of the centre section, on the base plate
motor leads --> front of the motor pocket --> cable port --> drivers
CYD signals --> down at the rear of the centre section --> drivers
```

## Clamps

![clamp exploded](../exports/previews/clamp_exploded.png)

Per clamp (both sides use the same five parts; no tools, no hardware):

1. Slide the nut block into the window of the clamp frame from the side.
2. Put the screw down through the hole in the top of the frame and turn it
   clockwise through the nut block until its end shows below the frame.
   Keep turning until the knob stops on the frame.
3. Push the pressure pad onto the end of the screw, flat face down, and
   slide the retaining key into the pad's slot until it is flush. The fork
   of the key goes into the groove of the screw.
4. Turn the screw back until the pad stops under the nut block. The key is
   now inside the frame and cannot come out.

## Installing on the toy (no tools)

![install](../exports/previews/install.png)

1. Lay the toy flat, screen up, bottom edge toward you.
2. Hold the attachment above the toy's bottom edge, the two knob gears over
   the two knobs.
3. Lower it straight down, both clamps taken off. If a socket does not start,
   turn that knob a little. It is down when the shoes under the ears rest on
   the toy; the body's lower edge is then 8 mm below the toy's back.

Then clamp it: see `clamp_system.md`. Removal: turn both clamp knobs back to their stop, pull both clamps off sideways, lift it straight up.

## Service

| To reach | Remove |
|---|---|
| Gears | gear cover (pull it off) |
| Knob gear | gear cover, then lift it out |
| Motor | gear cover, loosen the clamping screw, pull the pinion, four motor screws; the motor drops out underneath |
| microSD card | nothing: the opening in the front wall |
| Electronics, switch, jack, CYD, micro-USB | lift the attachment off, turn it over, base plate (4 screws) |
