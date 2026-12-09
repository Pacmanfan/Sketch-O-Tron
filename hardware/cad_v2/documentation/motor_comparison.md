# V2 motor comparison: the owned motor against NEMA 14 candidates

SOT-MECH-011, brief section 5.2. This is **published data only**: nothing was bought,
measured or run. It was collected on 2026-12-05 from the documents listed at the end.

* **D** marks a manufacturer's datasheet or page; **L** a reseller's copy or listing.
  StepperOnline's own site refused automated access, so its values are from rebranded
  copies of its datasheets and are marked L.
* Torque read off a published curve is good to about ±0.5 N·cm.
* "rev/s" is the motor shaft speed.
* **n.p.** means not published.

**This report selects nothing.** The brief forbids choosing a motor on holding torque or size.
The choice needs the knob torques (`measurements_required.md`, M-B) and the owned motor's
rating (M-C1, M-C4). Until both exist, the owned motor stays the reference, and the V2 motor
mounts are to take either size.

**Decided, 2026-12-08.** The owner chose the owned motors for V2 (REQ-CHAT-20261208-001: "the
same motors that we're using now - the nema 17 size instead of the smaller 14 ones"). The
comparison below is kept as the record of what was looked at. The concept's motor bays take
the owned motor; a NEMA 14 would fit the same bay on a carrier of its own (not drawn).

## The operating point today

From `gear_calculations.md`: the drawing runs at 120 units/s, which is 480 half-steps/s. At the
motor that is **1.2 rev/s (72 rpm)**, assuming a 1.8° step. The motor turns 1.256 times per
knob turn. At 150 units/s (1.5 rev/s) one axis lost about 5 mm along the screen's edges.

With a higher reduction at the same drawing speed, the motor turns faster:

| Reduction | Motor speed at 120 units/s |
|---|---|
| 1.63 (NEMA 14, covered knob gear) | 1.56 rev/s |
| 2.29 (NEMA 14, bare knob gear) | 2.19 rev/s |

So the torque that matters is the **pull-out torque at 1 to 2.5 rev/s at 12 V in half step**,
not the holding torque.

## 1. The owned motor (NEMA 17 class)

| | Value | Source |
|---|---|---|
| Body | 41.75 mm square, 37.75 mm long, boss Ø22 × 2, shaft Ø5 × 20 | [V] owner |
| Mounting holes | 31 mm square, M3: **assumed** | [P] |
| Model, holding torque, current, resistance, inductance, step angle | **unknown** | measure: M-C1, M-C2, M-C4 |
| Driver setting | A4988 at 12 V, half step; VREF not measured | [F] / unknown |

**Bracket from motors of similar size.** These are not the owned motor; they show the range a
short NEMA 17 usually covers.

| Model | Body length, mm | Holding, N·cm | A | Ω | mH | Rotor, g·cm² | Pull-out, published curve | Src |
|---|---|---|---|---|---|---|---|---|
| StepperOnline 17HS13-0404S | 34 | 26 | 0.4 | 30 | 37 | 38 | n.p. | L [g] |
| Trinamic QSH4218-35-10-027 | 33.5 | 27 | 1.0 | 5.3 | 6.6 | 35 | 22 at 1.25 rev/s, 20 at 2.5 (24 V, 1 A, half step) | D [h] |
| Trinamic QSH4218-41-10-035 | 38 | 35 | 1.0 | 4.5 | 7.5 | 54 | 28 at 1.25 rev/s, 30 at 2.5 (24 V, 1 A, half step) | D [h] |
| SOYO SY42STH38-1684A | 38 | 36 | 1.68 | 1.65 | 3.2 | n.p. | about 29 at 1.25 rev/s (24 V, 1.68 A, half step) | D [i] |

## 2. NEMA 14 candidates

Common to all of these:

* 1.8° step;
* 35.2 mm maximum square;
* 4 × M3 holes on a **26 mm** square;
* a Ø22 × 2 boss;
* a Ø5 shaft (`config_v2.scad` `m14_*`).

| Model | Body, mm | Holding, N·cm | A | Ω | mH | Rotor, g·cm² | Mass, g | Shaft; M3 depth | Pull-out near 1–2 rev/s (curve conditions) | Src |
|---|---|---|---|---|---|---|---|---|---|---|
| StepperOnline 14HS10-0404S | 26 | 14 | 0.4 | 30 | 30 | 12 | 140 | Ø5 × 20.5, D-cut; n.p. | 7.4 at 1.25, 9.6 at 2.5 (24 V, 0.4 A, half step) | L [a] |
| SOYO SY35ST28-0504A (Pololu 1208) | 28 | 9.8 | 0.5 | 20 | 13.5 | 10 | 125–140 | Ø5 × 21, D-cut; 3.5 | about 7.4 at 1.25 (24 V, 0.5 A, half step) | D [b] |
| Nanotec SC3518S1204-A | 30 | 10 | 1.2 | 1.7 | 1.5 | 11 | 150 | Ø5 × 24; 3 | chart not readable | D [c] |
| **StepperOnline 14HS13-0804S** | 34 | 18 | 0.8 | 6.8 | 10 | 14 | 170–190 | Ø5 × 24, D-cut; 4.5 | **12.7 at 1, 13.2 at 1.5–2 (12 V, 0.8 A, half step)**: the only published 12 V half-step curve | L [d] |
| SOYO SY35ST36-1004A (Pololu 1209) | 36 | 13.7 | 1.0 | 2.7 | 4.3 | 14 | 180 | Ø5 × 21, D-cut; 3.5 | about 9.5 at 0.75–2 (24 V, 1.0 A, half step) | D [b] |
| Moons' 14HY8002 (2008 catalogue) | 37 | 10 | 0.85 | 5.5 | 5 | 20 | 210 | Ø5 × 24; 3.5 | about 6.5 at 1, 7.8 at 2 (12 V, full step) | D [e] |
| Oriental Motor PKP233D15A | 37 | 20 | 1.5 | 1.62 | 1.5 | 24 | n.p. | flat; n.p. | about 19 at 1–2 (24 V, 1.5 A, its own driver) | D [f] |
| Nanotec SC3518M1204-A | 39.5 | 18 | 1.2 | 2.5 | 2.9 | 20 | 180 | Ø5 × 24; 3 | chart not readable | D [c] |

* **0.9° parts.** The Moons' 14HA0004N (28 mm, 8.5 N·cm, about 7 N·cm at 1–2 rev/s, 12 V
  full step) [e] is one. A 0.9° motor doubles the step events per turn: 960 events/s for
  today's 1.2 rev/s, near the bus limits (`gear_calculations.md`, section 2).
* **Thermal data.** SOYO, Nanotec, Oriental and both StepperOnline copies publish class B
  insulation with an 80 °C temperature rise; Moons' gives none.

## 3. Fit with the A4988 at 12 V

From the Allegro datasheet and Pololu's carrier page [j]:

* 8–35 V, ±2 A;
* about 1 A per phase without a heat sink;
* mixed decay, about 1 µs minimum on-time, 30 µs off-time;
* in half step the coils alternate between 100 % and 71 % of the current limit;
* VREF = 8 × I × Rcs, with Rcs = 0.068 Ω on carriers made since 2017.

Two **rules of thumb** (not datasheet values) show how each candidate suits 12 V:

* **Supply headroom.** Trinamic's manual recommends a supply of at least twice I × R.
  * 14HS10-0404S (I × R = 12 V) and SY35ST28 (10 V) are below that at 12 V: the chopper cannot
    regulate, so they run as voltage-driven motors.
  * 14HS13-0804S (5.4 V) is just at the limit.
  * SY35ST36, the SC3518 parts and PKP233 are comfortable.
* **Where torque starts to fall.** Roughly at V / (2 L I) full steps per second.
  * 14HS13-0804S: about 750, which is 3.75 rev/s. Its curve agrees.
  * SY35ST36 and 14HY8002: about 1400.
  * SC3518S and PKP233: about 4000.
  * Today's 1.2 rev/s is 240 full steps/s. A 2.3 reduction would ask for about 440.

**Current.**

* 0.4 to 1.0 A parts run at full rating without a heat sink.
* The 1.2 A Nanotec parts and the 1.5 A PKP233 would be turned down to about 1 A, which leaves
  roughly 83 % and 67 % of their rated torque, or they would need cooling.
* The low-inductance parts (1.5 mH) ripple more under the A4988's fixed off-time: about 75 mA
  against 11 mA at 10 mH.

**Electrical fit at 12 V on the existing drivers:**

* best: 14HS13-0804S;
* also good: SY35ST36-1004A;
* weak: 14HY8002 (10 N·cm);
* poor: 14HS10-0404S and SY35ST28 (high resistance);
* needs derating or cooling: the SC3518 parts and PKP233.

## 4. What the data says about the brief's idea, before any measurement

The knob torque available is the motor's torque at speed × the reduction × the gear efficiency
(unknown). Comparing per unit of efficiency, with published pull-out figures, gives the table
below. These are **published curves at their stated conditions**, often 24 V, and not the
owned motor, so read it only for the ranking.

| Configuration | Reduction | Motor speed at 120 units/s | Pull-out | At the knob (× reduction) |
|---|---|---|---|---|
| A NEMA 17 like QSH4218-35, as built | 1.256 | 1.2 rev/s | about 22 (24 V) | about 28 |
| A NEMA 17 like QSH4218-41, as built | 1.256 | 1.2 rev/s | about 28 (24 V) | about 35 |
| 14HS13-0804S in front of the toy, covered knob gear | 1.633 | 1.56 rev/s | about 13 (12 V) | about 21 |
| 14HS13-0804S, bare knob gear | 2.292 | 2.19 rev/s | about 13 (12 V) | about 30 |
| SY35ST36-1004A, bare knob gear | 2.292 | 2.19 rev/s | about 9.5 (24 V) | about 22 |

All torques are in N·cm.

1. **A NEMA 14 does not obviously give more knob torque.**
   * With the ratio that this layout allows under a cover (1.63), the best published NEMA 14
     at 12 V reaches *less* at the knob than a typical short NEMA 17 does today.
   * Only near the bare-gear ratio of about 2.3 does it come level.
   * At that ratio the motor makes 876 step events/s at 120 units/s, above the 720 at which
     lag was seen on the owner's 100 kHz bus.
2. **What a NEMA 14 does buy is size.**
   * A 35.2 mm body brings the motor about 3.3 mm closer to the knob.
   * It frees about 8 mm in front of each motor, which is room for the left-side switch and
     USB (`gear_calculations.md`, section 6).
   * A 26–30 mm body lowers the motor-set deck by 8–12 mm, to about the toy's face: the
     slimmer fascia.
3. **Rotor inertia does not matter here.**
   * At the configured acceleration (25 rad/s² at the motor), a rotor of 10–54 g·cm² needs
     0.003–0.014 N·cm.
   * The load is the toy's friction, which is exactly what is not measured.
4. **Other people's builds** (other toys, not measurements of ours) [k]:
   * Directly coupled 280 mA steppers lacked torque above about 500 steps/s.
   * The knobs "stiffened" at points and stalled marginal motors.
   * 42 N·cm NEMA 17s on A4988s were "plenty".

   That is consistent with a margin that matters, and with the loss seen at 150 units/s.

**How to decide.** Measure the peak knob torque (M-B) and apply a safety factor; the brief asks
for one, and 2 is a common starting point for steppers. Then, for each candidate, require:

pull-out torque at the motor speed of the chosen ratio and top speed × ratio × η ≥ peak knob torque × safety factor.

The ratio also has to stay inside the step-rate limits (`gear_calculations.md`, section 4).
Keep the owned motor whenever no NEMA 14 passes. The brief says so, and the modular mounts
keep the option open.

## Sources

* [a] https://www.oyostepper.com/images/upload/File/14HS10-0404S.pdf and `_Torque_Curve.pdf`
* [b] https://www.pololu.com/file/0J688/SY35ST28-0504A.pdf, https://www.pololu.com/file/0J689/SY35ST36-1004A.pdf, https://www.pololu.com/product/1208, https://www.pololu.com/product/1209
* [c] https://www.nanotec.com/fileadmin/files/Datenblaetter/Schrittmotoren/SC3518/SC3518S1204-A.pdf, https://www.nanotec.com/fileadmin/files/Datenblaetter/Schrittmotoren/SC3518/SC3518M1204-A.pdf
* [d] https://www.oyostepper.com/images/upload/File/14HS13-0804S.pdf and `_Torque_Curve.pdf`; https://www.tindie.com/products/stepperonline/nema-14-stepper-motor-18ncm-255ozin/
* [e] Moons' hybrid stepper catalogue (2008), reseller copy: https://cdn.shopify.com/s/files/1/0180/7671/files/Moons-hybrid-steppermotors.pdf
* [f] https://www.orientalmotor.com/products/pdfs/2018-2019/A/2-Phase-PKP-Series.pdf (p. A-64)
* [g] https://www.oyostepper.com/images/upload/File/17HS13-0404S.pdf
* [h] Trinamic QSH4218 manual V1.03 (third-party mirror): https://mikrocontroller.net/attachment/184494/C300_QSH4218_manual.pdf
* [i] https://www.pololu.com/file/0J714/SY42STH38-1684A.pdf
* [j] https://www.pololu.com/file/0J450/A4988.pdf, https://www.pololu.com/product/1182
* [k] Cornell ECE 4760/5725 student projects (2004, 2009, 2023): https://people.ece.cornell.edu/land/courses/ece4760/FinalProjects/s2004/jml66/EAS_final.htm, https://people.ece.cornell.edu/land/courses/ece4760/FinalProjects/s2009/kk383_sl486/kk383_sl486/index.html, https://courses.ece.cornell.edu/ece5990/ECE5725_Spring2023_Projects/3%20Saturday%20May%2013/8%20Etch%20a%20Sketcher/Etch-a-sketch/index.html
