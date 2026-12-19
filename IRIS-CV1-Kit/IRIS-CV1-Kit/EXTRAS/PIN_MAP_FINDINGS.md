# QD001 V2 — Verified Pin Map & Drive Table (from vendor code)

Sources: `English/1.Tutorial/Arduino(Experienced  Learner)/3.Library File/ACB_SmartCar_V2.zip`
(library), `2.Program/4.4.2APPControlCar2/4.4.2APPControlCar2.ino` (full app firmware),
lesson sketches, the Python `ACB_SmartCar_V2.py`, and the Arduino tutorial PDF (p.35-38).

## !! Correction to the handover (§4)
The V2 kit library does NOT drive a 74HC595. The main ESP32 sends motor commands over a
**UART (SoftwareSerial) at 9600 baud on GPIO17 (TX)** to a motor-controller chip on the shield.
GPIO16 is declared as RX but nothing is read back. The 74HC595 pins (5/18/17/16/19) come from
the older QA052 V1.0 docs and conflict with this (16/17 are the UART here).

The constants `Forward=163` etc. ARE the old 595 direction bytes (M1F=128 M1B=64 M2F=32
M2B=16 M3F=2 M3B=4 M4F=1 M4B=8). The V2 library only uses them as IDs for the move.

### Motor packet (5 bytes, per motor)
`[motor 1..4] [dir 1|2] [speed 0..100] '\r' '\n'`
- Motors 1,2 (left side): dir 1 = forward, 2 = reverse
- Motors 3,4 (right side, mirrored): dir 2 = forward, 1 = reverse
- Speed: Arduino lib = map(|s|,0..255 → 0..100), forced to 0 if it equals 40.
  Python lib = 40 + |s|*60/255 (i.e. 40..100), 40 → 0. That suggests ~40 is the stall deadband.

Motor positions (tutorial p.35): **M1 = front-left, M2 = rear-left, M3 = front-right, M4 = rear-right.**

## Pin map (main ESP32)
| GPIO | Function | Source |
|---|---|---|
| 17 | UART TX → motor controller (9600) | ACB_SmartCar_V2.h |
| 16 | UART RX (declared, unused) | ACB_SmartCar_V2.h |
| 13 | Ultrasonic TRIG | `Ultrasonic.Init(13,14)` in 3.1 / 4.4.2 |
| 14 | Ultrasonic ECHO | same |
| 35 | Line sensor LEFT (analog, ADC1) | 3.4.1 / 3.5 / 4.4.2 |
| 36 | Line sensor MIDDLE (analog) | 3.5 / 4.4.2 |
| 39 | Line sensor RIGHT (analog) | 3.4.1 / 3.5 / 4.4.2 |
| 33 | Buzzer (driven with `tone()`) | 2.4.1 / 4.4.2 |
| 12 | LED left | 2.2.1 |
| 2  | LED right | 2.2.1 |
| 25 | Servo (ultrasonic pan, SG90; centre = 90°) | 3.3.1 / 4.4.2 |
| 4  | IR receiver (not needed) | 4.1 |
| 26 | 2nd servo, add-on only (not used) | 4.4.2 |
| 32 | Shooter, add-on only (not used) | 4.4.2 |

Line threshold: analog >= 2000 = black line; >= 4000 on all = off the ground.

## Drive table
| Move | ID / old 595 byte | M1 FL | M2 RL | M3 FR | M4 RR |
|---|---|---|---|---|---|
| Forward | 163 | + | + | + | + |
| Backward | 92 | − | − | − | − |
| Strafe left | 106 | − | + | + | − |
| Strafe right | 149 | + | − | − | + |
| Rotate CW (right) | 172 | + | + | − | − |
| Rotate CCW (left) | 83 | − | − | + | + |
| Diagonal fwd-left | 34 | 0 | + | + | 0 |
| Diagonal fwd-right | 129 | + | 0 | 0 | + |
| Diagonal back-left | 72 | − | 0 | 0 | − |
| Diagonal back-right | 20 | 0 | − | − | 0 |
| Stop | 0 | 0 | 0 | 0 | 0 |

## Topology
- Main ESP32 hosts the AP (`ESP32-CAR` / `12345678`, 192.168.4.1) and a raw TCP server on
  port 100 (binary frames `0xFF 0x55 len …`). It bridges UART0 (USB serial) into that TCP socket.
- No ESP32-CAM firmware or camera code exists in the vendor folder; 4.4.2 includes
  `esp_camera.h` but never uses it. The tutorial calls the camera an "extension".
- Photos show the ESP32-CAM on the front bracket, fed by a 4-wire cable from the shield.

## Not confirmed
1. Which motor driver the physical shield has (UART chip vs 74HC595).
2. ESP32-CAM wiring: power only, or also UART to the main ESP32?
3. ESP32-CAM pinout (assumed AI-Thinker) and its current firmware.
4. Usable speed range / deadband of the motor chip.
5. LED left/right assignment (12 vs 2) and real line-sensor values on your track.
