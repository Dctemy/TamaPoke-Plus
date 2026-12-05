// imu.h - the QMI8658 motion sensor on the AMOLED boards (accelerometer only: enough for steps, shaking and tilt).
// Raw register access over the shared I2C bus; the address (0x6B or 0x6A) is probed, so a board without the
// chip simply reports "not present" and the motion features switch themselves off.
#pragma once
#include <stdint.h>
#include "board.h"

#if !defined(HAS_IMU)
#if defined(BOARD_GUITION_4848S040) || defined(BOARD_SPOTPEAR_BALL128)
#define HAS_IMU 0
#else
#define HAS_IMU 1
#endif
#endif

bool imuBegin();                              // true when the chip answered and is measuring
bool imuPresent();
// Reads the newest sample in g. false = no new sample (or the bus failed); never blocks for long.
bool imuRead(float &x, float &y, float &z);
