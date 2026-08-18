# One Wheel Overboard

A single-wheel board. You lean, an inclinometer measures by how much, an ESP32 turns that
angle into a throttle voltage, and an 800 W brushless hub motor on a 48 V pack does the
rest — good for something around 50 km/h, which is a lot of speed to be standing on a
plank for.

Regenerative braking was prised out of a controller that officially does not have it.
The first ride proved the point of version 2: with no speed feedback, a standing start is
far more violent than it should be.

`Embedded` · `Power electronics` · `ESP32` · 2025

![The assembly: deck lifted off, the wheel in its cut-out, and the electronics on the aluminium frame either side of it](media/design.png)

*The assembly: deck lifted off, the wheel in its cut-out, and the electronics on the aluminium frame either side of it.*

The frame is aluminium extrusion, the deck is plywood on top of it, and everything else —
pack, controller, DC-DC, ESP32 — sits in the two bays the wheel leaves free.

| Designed | Built |
| --- | --- |
| ![Assembled CAD, deck screwed down](media/assembled_3d.png) | ![The real board](media/finished_static.png) |

---

## Contents

| Path | What it is |
| --- | --- |
| [`firmware/onewheel.ino`](firmware/onewheel.ino) | The v1 sketch: ADC → moving average → dead band → throttle DAC, plus the reversal protocol |
| [`firmware/archive/`](firmware/archive) | Earlier copy of the sketch, kept for history (has an off-by-one in the ring buffer wrap) |
| [`hardware/inclinometer_filter.png`](hardware/inclinometer_filter.png) | Schematic of the SCA61T front end |
| [`media/`](media) | Photos of the build and the two test videos |

---

## Reading the lean

The sensor is an **SCA61T-FAHH1G-1**, a Murata ±30° single-axis inclinometer with an
8–28 Hz bandwidth and a ratiometric analog output — a part meant for machines that need an
angle they can trust, not a gyro that has to be integrated. It sits at mid-scale when the
board is level, and the whole control problem becomes *how far is this voltage from the
middle*.

![SCA61T inclinometer](media/SCA61-FAHH1G1_inclinometer.png)

Its output is filtered before it reaches the ESP32: 5k11 in series, 10 nF to ground, and
100 nF across the supply.

![Inclinometer filter schematic](hardware/inclinometer_filter.png)

The ESP32 samples it with the 12-bit ADC and keeps a **500-sample moving average**, which
is the real filter: at one sample per 10 ms loop, that is a long, heavy average, and it is
what stops a single bump on the road from being read as a command.

![ESP32](media/esp32.png)

That is the analog output, and it is the half of the sensor version 1 uses. The same part
also speaks SPI — SCK, MOSI, MISO, CSB are all on the package — and version 2 reads it
that way instead: the angle arrives as a digital word rather than as a voltage, so it
stops depending on the supply rail and on how quiet the ADC's front end is, and the
sensor's own status and self-test registers come with it. An analog line running down a
plank next to 48 V of motor cable is not the place to keep a measurement you are steering by.

---

## The control, such as it is

It is deliberately simple, and its limits are the reason there is going to be a version 2:

- **Dead band** of ±0.1 V around the middle, so a board that is merely standing still asks
  for nothing.
- **Proportional**: the distance from the middle, times six, clamped to the ADC range —
  lean further, ask for more.
- **Safety cutoff** at ±0.8 V, where the throttle is cut outright rather than saturated:
  past that angle the board is not being ridden, it is falling over.
- **Reversal protocol**, because a hub motor asked to change direction while it is still
  turning is a short circuit with extra steps. Crossing the middle zeroes the throttle,
  asserts the brake, refills the whole average buffer with the mid value, and starts a 2 s
  timer; only after a further 700 ms is throttle allowed again in the new direction.

### Pinout (v1)

| Pin | Direction | Function |
| --- | --- | --- |
| `A6` | in | Inclinometer analog output (12-bit ADC) |
| `A0` | out | Throttle to controller (10-bit DAC) |
| `1` | out | Reverse line — HIGH = forward |
| `2` | out | Brake line — **active low** |

▶️ **[Bench test](media/test_desk.mp4)** — the board on the desk, the wheel free, the
throttle following the tilt.

All of it is **open loop**. Nothing in this version knows how fast the wheel is turning, so
the same lean asks for the same power whether the board is stationary or already doing
40 km/h — and 800 W arriving at a standstill is exactly as abrupt as that sounds.

There *is* a ramp, and it is also open loop: the 500-sample average cannot follow a sudden
lean, the demand is scaled down before it is written, and after a direction change the
throttle is held at zero for another 700 ms — so power builds over about a second instead
of arriving all at once. It is smoother than nothing and it is not enough. Shaping the rise
without knowing the speed is guessing, and the guess is wrong at both ends: gentle enough
for a standing start is sluggish at speed, and brisk enough at speed throws you off the
back from stationary. That is the argument for closing the loop, not a preference.

---

## Braking the controller was not supposed to do

The motor controller is a generic 800 W brushless unit — 36/48/64 V, throttle input
1.1–4.2 V, and a brake line that its documentation only ever describes as an *open brake*:
cut the drive and coast.

![The controller and its loom](media/dc_motor_controller.png)

*The controller and the loom it comes with, half of it labelled only in Chinese.*

Regenerative braking is right there in the silicon and simply not documented. What the
manual describes is an open brake: pull the brake input low and the controller stops
driving, so the board coasts and the energy goes into the tyre and the air. The hardware
can do the other thing — hold the motor against its own back-EMF and push the current back
up the phase legs into the pack — but nothing in the paperwork says how to ask for it.

The answer, found in some genuinely exotic forum threads about this family of controllers,
is that the mode is selected by a line that has to be **held at 5 V** rather than pulsed or
pulled low: sit that line at 5 V from the controller's own logic rail and the brake input
stops coasting and starts regenerating. It is a *level*, not a command — let it go and the
controller is back to an open brake on the next stop — which is why it was never found by
trying: nothing on that line does anything visible until it is held there while you brake.

![Finding the line: the controller opened up, pad by pad](media/locating_brake.png)

*Finding the line: the same controller opened up, pad by pad.*

The difference on a board this heavy is the difference between a brake and a suggestion.
It also means braking is not free thermal damage: the energy of stopping goes back into the
48 V pack instead of into a controller that has nowhere to put it.

---

## The power path

48 V and hundreds of amps in the peaks is the part that deserves respect, so the
high-voltage side is built like it:

- **10 AWG** throughout the battery-to-controller run;
- a high-current **fuse** and a **100 A battery cutoff switch**, so there is a way to break
  the circuit that does not involve a connector;
- a **capacitor bank** at the controller input, and therefore a **precharge**: a button that
  brings the bank up through a 10 Ω power resistor before the main switch closes, instead of
  welding the contacts with the inrush;
- a **discharge circuit** on the way down — a P-MOSFET dumping the bank through another
  10 Ω, so nothing is left sitting at 48 V after the board is switched off.

| Fuse | 100 A cutoff switch | LM2596 buck |
| --- | --- | --- |
| ![Fuse](media/fuse.png) | ![Battery cutoff switch](media/battery_cutoff_switch.png) | ![LM2596](media/LM2596_dcdc.png) |

The low-voltage side hangs off an **LM2596** buck converter, which is what feeds the ESP32
and the sensor from the same pack.

> ⚠️ This is a 48 V pack capable of hundreds of amps in the peaks, driving a machine you
> stand on at 50 km/h. Nothing here is a product. Precharge before you close the main
> switch, and do not rely on a connector as a disconnect.

---

## On the road, and the honest verdict

▶️ **[Road test](media/test_real.mp4)** — it works, and the standing start is far more
power than anyone asked for.

It rides. The tilt reads, the throttle follows, the brake brakes — and the power it makes
from a standing start is simply too much for a control loop this blind to shape. Maybe I
overdid it with the motor: 800 W in a wheel this size is a lot to put under a plank, and a
gentler one would have hidden the problem rather than solved it. But either go big or go
home — and the version that goes big is the one that makes closing the loop worth doing.

---

## Version 2

The next one closes the loop. There are two places the speed can come from, and both are
already in the loom: the motor's hall sensor lines, or the speed output the controller
provides. With either, throttle stops being a function of lean alone and becomes a function
of **lean and how fast the thing is already going** — which is the only honest way to make a
standing start civil without also making the top end useless. The inclinometer moves onto
**SPI** at the same time, so by the end of version 2 neither the input nor the feedback is
an analog voltage travelling next to a motor cable.

The ESP32 was chosen for what it has left over: **BLE and WiFi, both unused in this
version**. In version 2 they carry the tuning link and a speed display on the wrist, so the
board can be told what to do without a laptop and can say what it is doing without a screen
bolted to the deck.

---

## Problems I hit

**1 · 800 W arriving at a standstill.**
The control maps lean straight to throttle with no idea how fast the wheel is turning, so a
standing start gets the same power a rolling one does — and the first ride made that
unmistakable.
→ Version 1 limits it crudely: the demanded voltage is divided down before it is written,
there is a ±0.1 V dead band and a hard cutoff past ±0.8 V. Version 2 closes the loop —
speed from either the motor's hall lines or the controller's speed output, and a power limit
that is a function of speed rather than a constant.

**2 · Reversing a spinning hub motor.**
A hub motor commanded to reverse while it is still spinning is a short circuit with extra
steps, and the tilt signal crosses the middle every time the rider shifts their weight.
→ Crossing the middle is a *state change*, not a value change. The throttle is zeroed, the
brake asserted, the whole 500-sample average buffer refilled with the mid value so the old
direction cannot leak through it, and a 2 s timer started; throttle is only allowed again
700 ms after that timer expires, in the new direction.

**3 · Only an open brake, on paper.**
The controller's documentation offers only an open brake — cut the drive and coast. On a
board that weighs what this one does, coasting down from 50 km/h is not braking.
→ The hardware could do it all along; only the documentation could not. Holding one line at
5 V puts the controller into regenerative braking, so the energy goes back into the 48 V
pack instead of into the air.

**4 · Inrush, and a bank left charged.**
Closing a 48 V pack straight onto the controller's capacitor bank is an inrush that welds
switch contacts and throws a spark you can hear — and leaving the bank charged after
shutdown is a different way to get hurt.
→ A precharge and a discharge, both built around 10 Ω power resistors: a button brings the
bank up through the resistor before the main path closes, and a P-MOSFET dumps it back
through another one on the way down. Plus 10 AWG, a high-current fuse and a 100 A cutoff
switch, so the whole high-voltage side can be broken deliberately.

---

## Bill of materials (the parts that matter)

| Part | Detail |
| --- | --- |
| Hub motor | 800 W brushless, in-wheel |
| Controller | Generic 800 W brushless, 36/48/64 V, throttle 1.1–4.2 V |
| Battery | 48 V pack |
| Inclinometer | Murata SCA61T-FAHH1G-1, ±30°, 8–28 Hz, analog + SPI |
| MCU | ESP32 (12-bit ADC, 10-bit DAC) |
| DC-DC | LM2596 buck |
| Protection | High-current fuse, 100 A cutoff switch, 10 AWG, precharge + discharge on 10 Ω |
| Frame | Aluminium extrusion + plywood deck |
