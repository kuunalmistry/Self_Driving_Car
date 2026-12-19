# IRIS-CV1 setup: flash both boards and drive

Assumes Arduino IDE, the **esp32 2.0.11** boards package and the vendor libraries are
already installed (see the earlier first-time setup). Nothing is wired to the laptop when
driving: USB is only used for flashing.

```
 firmware/iris_main/   -> main ESP32 on the car shield (hotspot, motors, sensors, dashboard)
 firmware/iris_cam/    -> ESP32-CAM (joins the hotspot, streams video)
 dashboard/index.html  -> the control page (also built into iris_main)
 tools/                -> Python: autopilot (lane follow + park), lane_vision, pilot, drive_test, cam_test, carlink, mock_car
```

## 1. Set the Wi-Fi name and password (do this first)
The password must be the **same in two files** and at least 8 characters:
- `firmware/iris_main/config.h`: `AP_SSID`, `AP_PASS`
- `firmware/iris_cam/iris_cam.ino`: `WIFI_SSID`, `WIFI_PASS`

Fixed addresses (no searching needed):
| Device | Address |
|---|---|
| Main ESP32 / dashboard | `http://192.168.4.1/` |
| Control socket | `ws://192.168.4.1:81/` |
| Camera | `http://192.168.4.100/`, video at `http://192.168.4.100:81/stream` |

To change the camera address, edit `CAM_IP` in **both** `iris_cam.ino` and `config.h`.

## 2. Install two extra libraries
**Sketch → Include Library → Manage Libraries…**, then search for and install:
- **WebSockets** by *Markus Sattler*
- **ArduinoJson** by *Benoit Blanchon* (version **7.x**)

Keep the vendor **ESP32Servo** zip you installed earlier. Don't also install a different ESP32Servo.

## 3. Flash the main ESP32
1. **Unplug the camera's 4-wire cable from the shield's UART header.** It probably shares
   the serial lines used for uploading and can block the upload. Plug it back in afterwards.
2. Connect the main ESP32 by USB. Battery switch: either position.
3. **File → Open** `firmware/iris_main/iris_main.ino`. The `config.h`, `drive_math.h` and
   `dashboard_html.h` tabs open with it.
4. Tools: **Board = ESP32 Dev Module**, **Port** = `/dev/cu.usbserial-…` (or `cu.wchusbserial-…`),
   **Upload Speed = 115200**.
5. Click **Upload**. If it hangs on `Connecting....___`, hold the **BOOT** button until the
   percentages start.
6. Open **Tools → Serial Monitor** at **115200** and press the board's reset (EN) button. You should see:
   `iris-main 1.0 ready. Join Wi-Fi "IRIS-CV1" and open http://192.168.4.1/`, plus two beeps.

## 4. Flash the ESP32-CAM
Arduino IDE settings for the camera:

| Setting | Value |
|---|---|
| Board | **AI Thinker ESP32-CAM** (under esp32) |
| Partition Scheme | **Huge APP (3MB No OTA/1MB SPIFFS)** |
| PSRAM | **Enabled** (if the menu exists; the AI Thinker board has it on by default) |
| Upload Speed | 115200 (460800 is fine if it works) |
| Port | the camera's USB port (a new `/dev/cu.usbserial-…` / `cu.wchusbserial-…`) |

1. **Unplug the 4-wire cable** from the camera.
2. Connect the camera to the laptop:
   - **If you have a USB base board (ESP32-CAM-MB):** seat the camera on the base and plug
     the base in by USB. It usually enters upload mode automatically. If upload hangs on
     `Connecting...`: **hold IO0** on the base, **press and release RST** on the camera, then
     release IO0.
   - **If you have a USB-serial adapter with jumper wires:** wire adapter **5V → 5V**,
     **GND → GND**, adapter **TX → U0R**, adapter **RX → U0T**, and add a jumper **IO0 → GND**
     (this is the "GPIO0 to GND" step that puts the board in upload mode). Press RST.
3. **File → Open** `firmware/iris_cam/iris_cam.ino`, then click **Upload**.
4. After `Hard resetting via RTS pin...`: if you used the IO0→GND jumper, **remove it**. Then press **RST**.
5. Serial Monitor at **115200**. With the main ESP32 powered on, you should see:
   `[wifi] connected. CAM IP: 192.168.4.100  stream: http://192.168.4.100:81/stream`.
   If the main board is off, it prints `could not join yet ... will keep retrying`. That's normal.
6. Put the camera back on the car and reconnect the 4-wire cable (it powers the camera).

## 5. Drive
1. Battery **ON**. You'll hear two beeps from the main board. Give the camera ~10 s to join.
2. On the laptop or phone, join Wi-Fi **IRIS-CV1**. It will say "no internet". Stay connected.
   On phones, turn off mobile data, or accept "keep using this network".
3. Open **http://192.168.4.1/**. The HUD shows **LINK UP** at the top right, and the video fills
   the screen. "NO SIGNAL" means the camera isn't reachable yet.
   - Alternatively, open `dashboard/index.html` straight from the laptop. It connects to 192.168.4.1 by default.
4. Controls: joystick or **W A S D / arrows** to move and strafe, the **⟲ ⟳** side buttons or **Q E** to rotate,
   **1–5** or the G1–G5 stack for gears, **Space / STOP** to stop, **L** for LED, **H** for buzzer.
   TRACK / AVOID / FOLLOW toggle the on-board modes. Press again, or STOP, to leave a mode.
   **TOOLS** (or **T**) opens the wheel test, the video fill/fit switch and the event log.
   **⚙** sets the car and camera addresses. On a phone, turn it **sideways** for the best layout.
   **Camera tilt** (servo on pin 26): the TILT column next to the gears, with ▲ / ▼ (hold to keep moving), drag the
   slider, **R / F** keys, **CTR** or **C** to centre. TOOLS → *Lane view* saves an angle for lane-keeping.
   If ▲ moves the camera **down**, set `TILT_INVERT 1` in `config.h`. To allow more travel, widen
   `TILT_MIN` / `TILT_MAX` a few degrees at a time and check the camera doesn't hit the chassis.
   **Camera picture**: TOOLS → CAMERA has **FLIP ↕** (upside-down) and **MIRROR ↔** (left/right), each showing ON/OFF.
   The power-on default is set in `iris_cam.ino` (`FLIP_VERTICAL`, `MIRROR`).

### First-drive checklist
- [ ] Lift the car. Open **TOOLS → Wheel test** and hold **FWD** for each wheel. Each wheel
      should roll the car forward. If one runs backwards, set that wheel's entry in
      `MOTOR_INVERT` in `config.h` to `true` and re-upload.
- [ ] On the floor: forward, back, strafe left and right, rotate, diagonals. Strafing should be
      straight sideways. If the car strafes but drifts diagonally or rotates, tell me which way.
- [ ] Try all 5 gears. Gear 1 must still move. If it doesn't, raise `MOTOR_MIN` (e.g. 45).
- [ ] Close the tab while driving: the car must stop within about half a second.
- [ ] Video and driving at the same time: this is the actual fix.

## 6. Python (laptop)
On the IRIS-CV1 network:
```bash
python3 tools/drive_test.py --gear 2
```
This runs the car through every move, then checks it stops by itself. No installs needed.

```bash
pip3 install opencv-python numpy
```
```bash
python3 tools/cam_test.py
```
This shows the camera in OpenCV with FPS. **Close the dashboard tab first**, because the camera allows one viewer.

### Lane follow + parking (laptop autopilot)
LANE FOLLOW and PARK run on the laptop: it needs the camera's video, and the ESP32 is too small for this vision work.
```bash
pip3 install -r tools/requirements.txt
```
```bash
python3 tools/autopilot.py
```
(Windows: `py -m pip install -r tools\requirements.txt`, then `py tools\autopilot.py`.)

Leave it running with the laptop on the IRIS-CV1 Wi-Fi, then press **LANE FOLLOW** or **PARK** on the phone (or L / P in the laptop window).
- The laptop takes the video and shows its working: the left line (yellow), the right line (cyan), the lane centre (green line), the steering dot, and any obstacles (red boxes) or parking slot (SLOT box).
- The phone shows **VIDEO ON LAPTOP** plus the laptop's status.
- **STOP** or any other mode hands the video back to the phone by itself (or reload the page).
- Before the first run: TOOLS → aim the camera at the floor a little ahead of the car, then SAVE LANE VIEW. The autopilot uses that angle, and tilts to LOWEST while lining up a parking slot.
- Nothing is fixed: lane width, tape colour and slot size are measured live. The tape only needs to contrast with the floor.
- Tuning (speed, steering strength, obstacle distances, parking timings) is in the constants at the top of `tools/pilot.py`.
- Test it without the car: `python3 tests/sim_autopilot.py` (10 simulated drives, saves pictures with `--save`).

Without the car (for UI and script testing):
```bash
python3 tools/mock_car.py
```
Then open http://localhost:8000/, or run `python3 tools/drive_test.py --host 127.0.0.1`.

## 7. Changing things
- **Settings** (gears, stall band, timeouts, sensor thresholds, pins): `firmware/iris_main/config.h`, then re-upload.
- **Dashboard look**: edit `dashboard/index.html`, run `python3 tools/embed_dashboard.py`, then re-upload `iris_main`.
- **Video size and quality**: `START_FRAMESIZE` / `START_QUALITY` in `iris_cam.ino`, or live with
  `http://192.168.4.100/control?framesize=qvga`.

## Troubleshooting
| Problem | Fix |
|---|---|
| Dashboard says "camera not reachable" | Is another tab or `cam_test.py` already viewing it? (one viewer only). Do the passwords match? Check the camera's Serial Monitor. Open `http://192.168.4.1/status`: `sta` should be at least 2 (camera + you). |
| Camera joins but the laptop can't open `192.168.4.100` | The hotspot may be blocking device-to-device traffic. Tell me and I'll switch both boards to join a phone hotspot instead (two lines in each sketch). |
| Camera keeps rebooting on battery (`Brownout detector was triggered`) | Weak or low battery. Charge it first. As a last resort, set `DISABLE_BROWNOUT 1` in `iris_cam.ino`. |
| Video is laggy or choppy | Use `framesize=qvga`, or raise `quality` (e.g. 15–20). Keep the laptop within a few metres. |
| `camera init failed 0x105/0x20001` | Ribbon cable not seated, or the wrong Board selected (must be AI Thinker ESP32-CAM). |
| Car doesn't move but the dashboard is connected | Battery switch on? Check the `motors` numbers in the dashboard. Nonzero numbers but no movement means power or wiring; zeros mean you're in a mode or the command timed out. |
| Upload fails on either board | Unplug the 4-wire cable, use the BOOT / IO0 button, try 115200 upload speed, try another USB cable. |
