<!--
  README sections for the CAD and electronics.
  Paste these under "Main Components" (CAD) and replace the empty "Electronics" and "Code" headings.
  Image links assume you upload the files to these repo paths:
    CAD/main_frame_v2.scad, CAD/STL/*.stl
    Circuit/wiring_diagram.png, Firmware/boat_controller/boat_controller.ino, Firmware/wokwi/
-->

## CAD Design

The 3D-printed parts are modeled in [OpenSCAD](https://openscad.org/) as one parametric file, [`CAD/main_frame_v2.scad`](CAD/main_frame_v2.scad). Every dimension is a named variable at the top of the file, so changing a motor size, battery size or the waterline updates every part that depends on it.

![Full boat assembly, bow view](CAD/01_assembly_bow_view.png)

*Full assembly seen from the bow. The translucent blue blocks are the XPS foam hulls, the grey sheet is the estimated waterline, and the clear panel is a placeholder for the solar panel.*

### Layout

- **Hulls:** two XPS foam pontoons, 450 × 60 × 50 mm, spaced to give an overall width of 300 mm. They leave a 180 mm open channel down the middle of the boat.
- **Front (bow):** a cross-beam ties the hulls together and carries the obstacle sensor.
- **Middle:** the cone-shaped collection system hangs in the open channel between the hulls.
- **Back (stern):** the electronics deck ties the hulls together and holds the sealed electronics box, the solar panel and the two motors.

### Printed parts

All parts fit the Bambu Lab H2S build plate (about 340 × 320 mm) in one piece. Print in **PETG or ASA**: PLA softens in sunlight and breaks down in water.

| Part | Qty | What it does |
|---|---|---|
| Cone | 1 | Filter frame shaped like a basking shark's open mouth: 110 mm mouth, 50 mm tail, 190 mm long. Rings and ribs leave open windows that are covered with 3D warp-knitted spacer fabric, sewn on through the 1.8 mm holes along each rib. A grille across the mouth keeps out leaves and sticks. |
| Collection cup | 1 | Slides onto the cone's tail and is held by a 2 mm pin. Microplastics collect here; remove the pin to empty it. |
| Tail saddle | 1 | Bar across the hull tops that holds the narrow end of the cone up with zip ties. |
| Front beam | 1 | Keeps the hulls parallel at the bow. A raised rib stiffens it and cutouts save filament. |
| Electronics deck | 1 | Rear deck with a walled box for the Arduino, battery and motor driver, plus cable holes and four posts for the solar panel. |
| Lid | 1 | Closes the electronics box. Use a foam or TPU gasket to keep spray out. |
| Motor mount | 2 | Holds one round motor at the back of each hull. |
| Sensor mount | 1 | Holds an HC-SR04-style ultrasonic sensor facing forward on the front beam. |
| Solar post | 4 | Raise the solar panel 70 mm above the deck. |

STL files for every part are in [`CAD/STL/`](CAD/STL/). To export a part yourself, set `part` at the top of the `.scad` file (for example `part = "cone";`), then press F6 and choose File › Export › STL.

| | | |
|---|---|---|
| ![Cone](CAD/part_cone.png) | ![Electronics deck](CAD/part_electronics_deck.png) | ![Front beam](CAD/part_front_beam.png) |
| Cone | Electronics deck | Front beam |

### How the collection system works

1. **Skims the surface layer.** The cone's centerline sits at the waterline, so its lower half takes in the top ~5 cm of water, where floating plastics such as polyethylene and polypropylene collect.
2. **Ram intake.** Like a basking shark, the boat swims forward with its mouth open, and water flows into the cone.
3. **Cross-flow filtration.** Water leaves sideways through the spacer fabric, and particles larger than its pores stay inside. Because the flow runs along the fabric instead of straight into it, particles are swept toward the tail instead of clogging the mesh.
4. **Collection.** The narrowing cone carries particles back into the cup on the tail.

### Design notes

- Screws don't hold in XPS foam, so glue a 3 mm plywood or printed pad into each hull top where a beam bolts on.
- The 22 mm waterline is an estimate for a boat of about 1.2 kg. After a float test, change `draft` in the `.scad` file and the cone moves to match.
- The motor cradle (`motor_d`), battery cradle and solar posts are sized for placeholder parts until the final components are chosen.

## Electronics

The boat is controlled by an **Arduino Uno R3**, runs on a solar-charged 2S Li-ion battery, and navigates by GPS and compass.

![Wiring diagram](Circuit/wiring_diagram.png)

### Components

| Component | Part | Purpose |
|---|---|---|
| Microcontroller | Arduino Uno R3 | Runs the navigation and safety code |
| Motor driver | TB6612FNG | Drives the two motors; speed and direction for each |
| Motors | 2 × DC motor (to be chosen) | Propulsion; steering by running them at different speeds |
| GPS | u-blox NEO-6M or NEO-M8N | Position for waypoint navigation |
| Compass | QMC5883L | Heading |
| Obstacle sensor | JSN-SR04T (waterproof ultrasonic) | Detects objects ahead |
| Battery monitor | INA219 | Battery voltage and current |
| Leak sensor | Two bare probe wires | Detects water inside the electronics box |
| Radio | HC-12 | Commands and status to and from shore |
| Battery | 2S2P 18650 Li-ion with BMS | About 44 Wh of storage |
| Solar | 12 V, 5–8 W panel + CN3722 MPPT charger | Recharges the battery |
| Power | 5 A fuse, main switch, 5 V buck converter | Protection and a clean 5 V supply |

### Power

Solar panel → solar charger → battery and BMS → fuse and main switch → INA219 → split:

- **Battery voltage (6.4–8.4 V)** goes straight to the motor driver's `VM` input.
- **A buck converter** makes 5 V for the Uno's `5V` pin and every module.

Keeping the motors on their own supply stops motor noise from resetting the Arduino. The Uno is fed through its `5V` pin, not `VIN`, because a 2S battery drops below the 7 V that `VIN` needs. **All grounds connect together.**

### Pin map

| Uno pin | Connects to | Notes |
|---|---|---|
| D0 / D1 | HC-12 TX / RX | Hardware serial. Unplug the HC-12 while uploading code. |
| D4, D7 | TB6612 AIN2, AIN1 | Left motor direction |
| D5 | TB6612 PWMA | Left motor speed (PWM) |
| D6 | TB6612 PWMB | Right motor speed (PWM) |
| D11, D12 | TB6612 BIN1, BIN2 | Right motor direction |
| D13 | TB6612 STBY | Enables the motors; the onboard LED lights when they are live |
| D8 / D9 | GPS TX / RX | AltSoftSerial (fixed pins). Use a voltage divider on D9 if the GPS RX is 3.3 V only. |
| A0 / A1 | Ultrasonic TRIG / ECHO | |
| A2 | Leak probe | Analog reading |
| A4 / A5 | Compass + INA219 SDA / SCL | Shared I²C bus |

## Code

The firmware is [`Firmware/boat_controller/boat_controller.ino`](Firmware/boat_controller/boat_controller.ino).

**Libraries** (Arduino IDE › Tools › Manage Libraries): `TinyGPSPlus`, `AltSoftSerial`, `QMC5883LCompass`, `Adafruit INA219`.

The boat is always in one of five modes:

| Mode | What happens |
|---|---|
| `IDLE` | Motors off, waiting for a `GO` command |
| `RUN` | Steers toward each GPS waypoint in turn, then repeats the route |
| `AVOID` | Something is closer than 80 cm: pivots away for 1.5 s, then continues |
| `HOME` | Battery below 6.9 V or a `HOME` command: returns to the launch point |
| `FAULT` | Leak detected or battery below 6.4 V: motors off |

**Steering:** the code compares the GPS bearing to the next waypoint with the compass heading. If the target is to the right, the left motor speeds up and the right motor slows down. There is no rudder.

**Radio commands** (sent from a second HC-12 on shore): `GO`, `STOP`, `HOME`, and `S` for status. The boat also reports its mode, position, heading, battery and sensor readings every 2 seconds.

**Before the first run:** replace the placeholder waypoints with real coordinates (the boat refuses `GO` until you do), and run the compass library's calibration example.

### Simulation

A simulation version in [`Firmware/wokwi/`](Firmware/wokwi/) runs the same control logic in [Wokwi](https://wokwi.com). Wokwi has no GPS, compass or battery monitor, so a small built-in model moves a pretend boat around a 40 m square route. Two LEDs show the motor speeds, a knob stands in for the battery and a switch stands in for the leak probe. To run it, create a new Arduino Uno project on Wokwi, paste in `sketch.ino` and `diagram.json`, and press play.

> **Status:** draft. The firmware hasn't been run on real hardware yet, and component sizes in the CAD are placeholders until the battery, motors and solar panel are chosen.
