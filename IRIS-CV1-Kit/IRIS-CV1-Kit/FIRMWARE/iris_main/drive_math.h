// drive_math.h — pure math, no Arduino dependencies (unit-tested on the laptop).
//
// Converts a drive command (vx, vy, w in -1..1) + gear into four signed motor
// speeds on the motor chip's 0..100 scale, applying the 5-gear ceiling and the
// stall band (any wheel that should move gets at least MOTOR_MIN).
//
// Wheel order everywhere: 0 = M1 front-left, 1 = M2 rear-left,
//                         2 = M3 front-right, 3 = M4 rear-right.
// Sign conventions:  vy > 0 forward,  vx > 0 strafe RIGHT,  w > 0 rotate CLOCKWISE.
#pragma once
#include <math.h>
#include <stdint.h>

struct DriveParams {
  const uint8_t* gearCeil;   // gearCeil[1..5] = throttle ceiling on 0..100 scale
  uint8_t motorMin;          // lowest value that actually turns a wheel (stall band start)
  uint8_t motorMax;          // full speed (100)
  float wheelDeadzone;       // per-wheel fraction below which the wheel is held at 0
};

static inline float dm_clamp(float v, float lo, float hi) {
  return v < lo ? lo : (v > hi ? hi : v);
}

// throttle (0..100, already limited by the gear ceiling) -> motor speed (0 or motorMin..motorMax)
static inline int dm_throttleToMotor(float throttle, const DriveParams& p) {
  if (throttle <= 0.0f) return 0;
  float m = p.motorMin + (throttle / 100.0f) * (p.motorMax - p.motorMin);
  int out = (int)lroundf(m);
  if (out > p.motorMax) out = p.motorMax;
  return out;
}

// Mecanum mix. out[4] = signed motor speeds (-100..100).
static inline void dm_mix(float vx, float vy, float w, int gear, const DriveParams& p, int out[4]) {
  vx = dm_clamp(vx, -1, 1);
  vy = dm_clamp(vy, -1, 1);
  w  = dm_clamp(w,  -1, 1);

  // Same sign pattern as the vendor's Move() table (forward, strafe, rotate, diagonals).
  float wh[4];
  wh[0] = vy + vx + w;   // M1 front-left
  wh[1] = vy - vx + w;   // M2 rear-left
  wh[2] = vy - vx - w;   // M3 front-right
  wh[3] = vy + vx - w;   // M4 rear-right

  // Normalise so no wheel exceeds 1 while keeping the ratios (direction preserved).
  float mx = 1.0f;
  for (int i = 0; i < 4; i++) if (fabsf(wh[i]) > mx) mx = fabsf(wh[i]);

  if (gear < 1) gear = 1;
  if (gear > 5) gear = 5;
  float ceil = p.gearCeil[gear];

  for (int i = 0; i < 4; i++) {
    float f = wh[i] / mx;                         // -1..1
    if (fabsf(f) < p.wheelDeadzone) { out[i] = 0; continue; }
    int m = dm_throttleToMotor(fabsf(f) * ceil, p);
    out[i] = f > 0 ? m : -m;
  }
}
