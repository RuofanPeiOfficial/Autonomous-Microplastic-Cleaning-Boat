# Autonomous Microplastic Cleaning Boat: Build Plan and Bill of Materials (draft)

Companion to `main_frame_v2.scad`. Numbers marked (est.) are my estimates. Verify them before spending money.

## 1. Constraints that drive the choices
- Boat: 300 x 450 mm, two XPS hulls 450 x 60 x 50 mm, 180 mm open channel for the cone and net.
- Printer: Bambu Lab H2S. Build volume is about 340 x 320 x 340 mm (verify on Bambu's site). Every part in the current CAD fits without splitting. The longest are the 300 mm beam and deck.
- Weight (est.): about 1.2 kg all-up. The two hulls hold about 2.7 L, so the boat should float with a draft of about 2 cm. Keep the total under 2 kg.

## 2. Power budget (est.)
| Item | Draw |
|---|---|
| Arduino Uno + GPS + compass + sensors | about 0.5 W |
| Two thrusters, cruising at about 30% throttle | about 3 to 5 W |
| Total cruising | about 4 to 6 W |

- Solar: an 8 W panel gives about 25 Wh/day in good sun (8 W x 4.5 h x 0.7).
- Battery: 2S2P 18650 pack, about 44 Wh. That is roughly 7 hours of cruising.
- Result: expect about 5 to 6 hours of motion per sunny day. More panel area means more run time, but only 280 x 160 mm fits on the deck.

## 3. Bill of materials

### Structure (from the README)
| Item | Qty / spec |
|---|---|
| XPS insulation foam | One sheet at least 50 mm thick, enough for 2 pieces of 450 x 60 x 50 mm |
| Titebond III waterproof glue | 1 bottle |
| Cotton fabric (for the PMF hull skin) | About 0.5 m² (the README doesn't define "PMF". Please confirm the method.) |
| 3D warp-knitted spacer fabric (filter) | About 30 x 30 cm. Check the mesh/pore size against your target particle size. |
| Filament | 400 to 500 g of **PETG or ASA** (not PLA: it softens in sun and degrades in water). The H2S is enclosed, so ASA prints fine. |
| M3 screws, nuts, heat-set inserts | Assorted. **Screws won't hold in foam.** Glue 3 mm plywood or printed pads into each hull top where the beams bolt on. |
| Zip ties and 3 mm O-ring cord | For the cone strap slots and cable routing |

### Electronics
| Item | Spec / notes |
|---|---|
| Arduino Uno R3 | The board the mount is designed for |
| Screw-terminal shield for the Uno | Easier, safer wiring than jumper wires |
| Motor driver | **TB6612FNG** (1.2 A per channel, up to 13 V). Avoid L298N: it wastes about 2 V as heat. |
| GPS | u-blox NEO-6M or NEO-M8N, with antenna |
| Compass | QMC5883L (or HMC5883L) |
| Obstacle sensor | JSN-SR04T (waterproof ultrasonic). HC-SR04 only if kept dry. |
| Power monitor | INA219 (battery voltage and current) |
| Buck converter | 5 V, at least 2 A (battery to Uno and sensors) |
| Leak sensor | Simple 2-probe sensor inside the enclosure |
| Radio kill switch / telemetry | HC-12 or a small RC receiver, so you can stop the boat remotely |
| Fuse and switch | 5 A blade or inline fuse, plus a waterproof main switch |
| Wiring | Silicone wire 22 AWG, cable glands, waterproof connectors, conformal coating |

### Power
| Item | Spec / notes |
|---|---|
| Battery | 2S2P 18650 Li-ion (4 x 3000 mAh cells, protected, from a reputable brand) in a holder with a 2S BMS |
| Solar charge controller | **CN3722-based 2S MPPT module** (needs a panel above about 9 V) |
| Solar panel | 12 V nominal (about 18 V open circuit), 5 to 8 W, **at most 280 x 160 mm**. Send me the exact size before you buy. |

### Propulsion (open decision)
- **Option A (recommended to start):** 2 x brushed DC gearmotors, 6 to 12 V, 25 mm diameter (for example 25GA370 class), with 40 to 50 mm 3-blade props. You must waterproof the shaft with an O-ring, marine grease and a sealed motor pod. This is the main leak risk, so test it in a bucket first.
- **Option B:** ready-made small waterproof thrusters, which cost more but remove the shaft-seal risk.
- Do not buy motors until I have the final motor diameter. The cradle in the CAD is parametric (`motor_d`).

## 4. Print list (H2S, PETG/ASA, 0.2 mm layers, 4 walls, 30% gyroid)
| Part | Qty |
|---|---|
| front_beam | 1 |
| electronics_deck | 1 |
| lid | 1 |
| motor_mount | 2 |
| sensor_mount | 1 |
| solar_post | 4 |
| cone (110 mm mouth, 50 mm tail, 190 mm long; print mouth-down, no supports) | 1 |
| cone_cup (removable collection cup, 2 mm pin lock) | 1 |
| cone_saddle (holds the cone tail up with zip ties) | 1 |
| Main frame (README's H-shaped version) | Replaced by the beam and deck design above, unless you want the README's H frame instead |

## 4b. Electronics and firmware
- Wiring, pin map and starter code: `Firmware/boat_controller/boat_controller.ino`.
- Uno pins: HC-12 on D0/D1, GPS on D8/D9 (AltSoftSerial), motor driver on D4–D7 and D11–D13, ultrasonic on A0/A1, leak probe on A2, I²C (compass and INA219) on A4/A5.
- The sketch hasn't been compiled or run on hardware yet.

## 5. Open questions and risks
1. Cone: its axis sits on the estimated waterline (22 mm draft), so the lower half skims the surface layer, and the mouth bottom hangs about 33 mm below the hulls. Re-check the waterline after the float test and change `draft` in the CAD to match. Sew the spacer fabric onto the ribs with fishing line through the 1.8 mm holes. You will also need a 2 mm pin (a cut paperclip or brass rod) for the cup.
2. Hull mounting: the frame needs rigid pads on the foam.
3. Waterproofing: the enclosure lid needs a gasket (foam tape or a printed TPU gasket), and cables need glands.
4. Legal and safety: check local rules for autonomous boats. Add a physical kill switch.
5. Please confirm what "PMF" means in the README and whether the real hull dimensions in your STL match 450 x 60 x 50 mm.

## 6. Suggested order of work
1. Print the frame parts and bench-test the Arduino, GPS, compass and motor driver on a table.
2. Build and seal the motor pods. Test them in a bucket.
3. Build the hulls, then do a float test with weights and no electronics.
4. Add electronics, then do a low-speed pond test.
5. Add the cone and filter, then test drag and run time.
