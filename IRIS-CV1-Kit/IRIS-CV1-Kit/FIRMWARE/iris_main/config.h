// =====================================================================
//  IRIS-CV1 main ESP32 — ALL tunable settings live in this file.
// =====================================================================
#pragma once
#include <stdint.h>

#define FW_VERSION "iris-main 1.3"

// ---------- Wi-Fi (the car is the hotspot) ----------
#define AP_SSID        "IRIS-CV1"
#define AP_PASS        "iriscv1-change-me"   // >= 8 characters. Must match iris_cam.ino.
#define AP_CHANNEL     6
#define AP_MAX_CLIENTS 6                     // camera + laptop + phone + spare

// Fixed IP the camera gives itself (set in iris_cam.ino). Only used to tell
// the dashboard where the video is. Keep the two files in sync.
#define CAM_IP         "192.168.4.100"

#define HTTP_PORT 80   // dashboard page:   http://192.168.4.1/
#define WS_PORT   81   // control socket:   ws://192.168.4.1:81/

// ---------- 5-gear speed system ----------
// Gear = throttle CEILING on a 0..100 scale (index 0 unused).
static const uint8_t GEAR_CEIL[6] = {0, 20, 40, 60, 80, 100};
#define DEFAULT_GEAR   3
#define AUTO_MAX_GEAR  3      // gear cap in "auto" (laptop CV) and on-board modes

// Stall band: motors don't turn below ~40, so any nonzero throttle is mapped
// to MOTOR_MIN..MOTOR_MAX:  motor = MOTOR_MIN + throttle/100 * (MOTOR_MAX-MOTOR_MIN)
#define MOTOR_MIN      40
#define MOTOR_MAX      100
// A single wheel asked for less than this fraction of full is held at 0, so a
// slightly-off-axis joystick doesn't kick an idle wheel up to MOTOR_MIN.
#define WHEEL_DEADZONE 0.10f

// If a wheel spins the wrong way on the real car, flip it here
// (order: M1 front-left, M2 rear-left, M3 front-right, M4 rear-right).
static const bool MOTOR_INVERT[4] = {false, false, false, false};

// ---------- Safety ----------
#define CMD_TIMEOUT_MS   500  // no drive message for this long -> stop (manual/auto)
#define MOTOR_REFRESH_MS 250  // re-send current motor speeds while moving

// ---------- Telemetry ----------
#define TELEMETRY_MS     100  // sensor report to every connected client (10 Hz)

// ---------- Pins (from vendor code, see PIN_MAP_FINDINGS.md) ----------
#define MOTOR_TX_PIN 17       // UART -> motor chip, 9600 baud
#define MOTOR_RX_PIN 16
#define MOTOR_BAUD   9600
#define TRIG_PIN     13
#define ECHO_PIN     14
#define LINE_L_PIN   35
#define LINE_C_PIN   36
#define LINE_R_PIN   39
#define BUZZER_PIN   33
#define LED_L_PIN    12
#define LED_R_PIN    2

// ---------- Sensors ----------
#define LINE_BLACK       2000 // analog >= this = black line under the sensor
#define LINE_OFFROAD     4000 // all three >= this = car lifted off the ground
#define ULTRA_PERIOD_MS  60   // HC-SR04 needs >= 60 ms between pings
#define ULTRA_TIMEOUT_US 25000 // ~4 m max; keeps a missing echo from freezing the loop

// ---------- Camera tilt servo ----------
// Shield "Servo" header, row 26 (orange signal wire). Checked on the real car.
#define TILT_PIN        26
// These are only the starting values. Calibrate on the car from the dashboard
// (TOOLS > TILT SETUP): the real lowest / highest / straight-ahead angles are saved
// in the car's memory and replace these.
#define TILT_MIN        40     // default safe range until calibrated
#define TILT_MAX        140
#define TILT_DEFAULT    90     // default "straight ahead" until calibrated
#define TILT_SPEED_DPS  90     // normal speed, degrees/second (smooth = no current spikes)
#define TILT_SETUP_DPS  40     // slower speed while the full range is unlocked for setup
#define TILT_INVERT     0      // default direction until calibrated (1 = servo angle up = camera down)
#define TILT_MIN_SPAN   10     // lowest and highest must be at least this many degrees apart

// ---------- Self-braking (joystick, auto and track driving) ----------
// Forward motion is blocked when the ultrasonic sees something closer than BRAKE_CM,
// and eased off between BRAKE_CM and BRAKE_CM * BRAKE_SLOW_ZONE. Sideways, rotate and
// reverse always work so you can drive away. Distance + on/off are adjustable from the
// dashboard and saved in the car.
#define BRAKE_CM         20
#define BRAKE_SLOW_ZONE  2.0f

// ---------- On-board modes (throttle fractions of the capped gear) ----------
#define TRACK_FWD        1.0f
#define TRACK_TURN       1.0f
#define TRACK_NUDGE      0.35f // extra rotation when the line is under centre + one side
#define TRACK_SEARCH_MS  1500  // line lost: keep turning the last way this long, then stop

#define AVOID_CM         25    // obstacle closer than this -> stop and look around
#define AVOID_FWD        1.0f
#define AVOID_LOOK_MS    350   // the ultrasonic is fixed, so the car turns ~45 deg to "look" each way
#define AVOID_TURN_MS    500

#define FOLLOW_BACK_CM   15    // closer than this: back off
#define FOLLOW_HOLD_CM   20    // 15..20: hold still
#define FOLLOW_SLOW_CM   25    // 20..25: approach slowly
#define FOLLOW_MAX_CM    50    // beyond this: nothing to follow, stop
