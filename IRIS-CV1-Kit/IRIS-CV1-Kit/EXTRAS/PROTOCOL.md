# IRIS-CV1 control protocol

One WebSocket on the main ESP32: **`ws://192.168.4.1:81/`**. Every message is a small
JSON object with a type field `t`. The dashboard and Python (`tools/carlink.py`) send
**exactly the same messages**. Several clients can connect at once; the last command wins.

## Laptop/phone → car

| Message | Meaning |
|---|---|
| `{"t":"drive","vx":0,"vy":0.8,"w":0}` | Drive. Each value is −1..1 as a fraction of the current gear's ceiling. `vy` + = forward, `vx` + = strafe right, `w` + = rotate clockwise. Combine freely (mecanum). **Send at least every 300 ms while moving**: after 500 ms with no drive message the car stops by itself. Ignored while an on-board mode (track/avoid/follow) is running. |
| `{"t":"stop"}` | Stop now. Since 1.3 it also leaves **every** mode (auto/lane/park/track/avoid/follow) and goes back to manual. |
| `{"t":"gear","g":3}` | Gear 1–5 (ceilings 20/40/60/80/100). Boot default: 3. |
| `{"t":"mode","m":"auto"}` | `manual` (all 5 gears), `auto` (laptop CV driving; gear capped at 3), `track` (line follow), `avoid` (obstacle avoid), `follow` (keep ~15–20 cm behind your hand / an object), `lane` (lane following, driven by `tools/autopilot.py` on the laptop; gear capped at 3), `park` (find a taped slot and park in it, also by the laptop). The car drives itself in track/avoid/follow; in auto/lane/park the laptop sends `drive`. |
| `{"t":"led","on":true}` | Both LEDs on/off. Leave out `on` to toggle. |
| `{"t":"buzz","hz":880,"ms":250}` | Beep (100–5000 Hz, 10–2000 ms). |
| `{"t":"wheel","m":1,"v":0.6}` | Wheel test: spin one wheel (1 FL, 2 RL, 3 FR, 4 RR). Same 500 ms rule as drive. |
| `{"t":"tilt","a":75}` | Camera tilt servo (pin 26): absolute angle, clamped to `TILT_MIN..TILT_MAX` (default 40–140, 90 = centre). Moves smoothly; the last angle is remembered after power-off. |
| `{"t":"tilt","d":5}` | Tilt relative: + = camera **up**, − = down. |
| `{"t":"tilt","preset":"center"}` / `{"t":"tilt","preset":"lane"}` | Go to centre / to the saved lane-view angle. |
| `{"t":"tilt","save":"lane"}` | Save the current angle as the lane-view preset (the OpenCV script should call `preset:"lane"` before driving). |
| `{"t":"tilt","unlock":true}` / `false` | Tilt setup: unlock the full 0–180° range (moves slower), or lock back to the calibrated range. |
| `{"t":"tilt","set":"high"}` / `"low"` / `"center"` | Save the current angle as the camera's highest / lowest / straight-ahead position (stored in the car). "Up" direction is worked out from highest vs lowest. |
| `{"t":"tilt","resetCal":true}` | Back to the default calibration (40° / 90° / 140°). |
| `{"t":"brake","on":true,"cm":20}` | Self-braking on/off and distance (5–100 cm, stored in the car). Forward driving eases off from 2× the distance and stops at it; sideways, rotate and reverse always work. Applies to manual, auto, track and lane modes (not park: parking drives close to the slot's back line on purpose). |
| `{"t":"pilot","state":"tracking","mode":"lane","lines":2,"obj":0,"off":-0.12}` | Status from the laptop autopilot (any fields, ≤ ~300 bytes). The car echoes it to every client as `tele.pilot` for 1.5 s, so the phone can show what the laptop is doing. |
| `{"t":"ping","id":123}` | Car replies `{"t":"pong","id":123}` (used for the RTT display). |

## Car → laptop/phone

`hello` is sent once on connect:
```json
{"t":"hello","fw":"iris-main 1.3","camIp":"192.168.4.100","gears":[20,40,60,80,100],"autoMaxGear":3,"timeoutMs":500,
 "tilt":{"min":40,"max":140,"center":90,"invert":0}}
```

`tele` is sent 10 times a second to every client:
```json
{"t":"tele","dist":42.5,"line":[0,1,0],"lineRaw":[610,3120,580],"lifted":false,
 "gear":3,"effGear":3,"mode":"manual","motors":[76,76,76,76],"led":false,
 "tilt":90,"tiltTarget":90,"laneTilt":null,"sta":2,"up":123456}
```
- `dist`: ultrasonic distance in cm, or `null` when there's no echo (nothing within ~4 m).
- `line`: 1 = black line under the L / C / R sensor. `lineRaw`: the raw 0–4095 readings.
- `lifted`: all line sensors read "nothing", i.e. the car is off the ground.
- `effGear`: the gear actually in use (capped at 3 in auto and the on-board modes).
- `motors`: signed speeds actually sent to M1 FL, M2 RL, M3 FR, M4 RR (motor scale; 0 or ±40..100).
- `sta`: devices joined to the hotspot (the camera counts as one).
- `tilt` / `tiltTarget`: current and requested camera angle; `laneTilt`: saved lane-view angle or `null`.
- `tiltCal`: `{min,max,center,up,low,high,unlocked}` the calibrated tilt range.
- `brk`: self-braking is blocking forward motion right now; `brkOn`, `brkCm`: its settings.
- `pilot`: the last `pilot` status from the laptop (younger than 1.5 s), else `null`.

`{"t":"err","msg":"..."}` means a message was rejected.

## Speed maths (firmware `drive_math.h`)
1. Mecanum mix: FL = vy+vx+w, RL = vy−vx+w, FR = vy−vx−w, RR = vy+vx−w, then scaled
   down together if any wheel is over 1.
2. A wheel under 10 % is held at 0 (so a slightly crooked joystick doesn't nudge an idle wheel).
3. Throttle = |wheel| × gear ceiling (0..100).
4. Motor = 0 if throttle is 0, otherwise 40 + throttle/100 × 60. That puts every moving wheel in
   the 40–100 band where the motors actually turn. Full-stick top speeds: G1 52, G2 64, G3 76, G4 88, G5 100.

## Camera (ESP32-CAM, 192.168.4.100)
- `http://192.168.4.100:81/stream`: MJPEG video. **One viewer at a time**: the camera serves one connection.
- `http://192.168.4.100/kick`: ends the stream currently being served, so the next viewer takes over.
  Returns the stream number ("gen") the next viewer will get. The dashboard calls this before opening the video.
- `http://192.168.4.100/status`: JSON with `framesize`, `quality`, `vflip`, `hmirror`, `gen` (stream being served,
  -1 = none), `frames` (frames sent on it), `rssi`, `up` (ms since the camera started).
- `http://192.168.4.100/control?framesize=qvga&quality=12&vflip=1&hmirror=0`: change settings **on the running
  stream** (no reconnect needed). `framesize`: `qqvga`/`qvga`/`cif`/`vga`/`svga`. Also `led=0|1`.
  Settings last until the camera restarts; power-on defaults are in `iris_cam.ino` (`FLIP_VERTICAL 1`, `MIRROR 0`, QVGA, max 15 fps).
- `http://192.168.4.100/capture`: one JPEG.
