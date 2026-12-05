#include "imu.h"

#if HAS_IMU
#include <Arduino.h>
#include <Wire.h>

// QMI8658 registers used here
#define QMI_WHO_AM_I 0x00   // reads 0x05
#define QMI_CTRL1    0x02   // bit 6: address auto-increment
#define QMI_CTRL2    0x03   // accelerometer: full scale [6:4], output data rate [3:0]
#define QMI_CTRL7    0x08   // bit 0: accelerometer enable
#define QMI_STATUS0  0x2E   // bit 0: new accelerometer sample
#define QMI_AX_L     0x35   // 6 bytes, little endian
#define QMI_RESET    0x60   // 0xB0 = soft reset

static uint8_t gAddr = 0;
static bool gOk = false;
static uint8_t gFails = 0;
static uint32_t gRetryAt = 0;

static bool wr(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(gAddr); Wire.write(reg); Wire.write(val);
  return Wire.endTransmission() == 0;
}
static bool rd(uint8_t reg, uint8_t *buf, uint8_t n) {
  Wire.beginTransmission(gAddr); Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((int)gAddr, (int)n) != n) return false;
  for (uint8_t i = 0; i < n; i++) buf[i] = (uint8_t)Wire.read();
  return true;
}

bool imuBegin() {
  static const uint8_t kAddrs[2] = {0x6B, 0x6A};
  for (uint8_t a : kAddrs) {
    gAddr = a;
    uint8_t id = 0;
    if (!rd(QMI_WHO_AM_I, &id, 1) || id != 0x05) continue;
    wr(QMI_RESET, 0xB0);
    delay(20);
    bool ok = wr(QMI_CTRL1, 0x40);        // auto-increment reads
    ok &= wr(QMI_CTRL2, 0x16);            // +-4 g, 125 Hz (we read at ~25-50 Hz; the chip filters in between)
    ok &= wr(QMI_CTRL7, 0x01);            // accelerometer on, gyroscope off (saves power)
    delay(10);
    gOk = ok;
    Serial.printf("IMU QMI8658 at 0x%02X %s\n", gAddr, ok ? "ready" : "config failed");
    return gOk;
  }
  gOk = false;
  Serial.println("IMU not found (steps / shake / tilt off)");
  return false;
}

bool imuPresent() { return gOk; }

bool imuRead(float &x, float &y, float &z) {
  if (!gOk) return false;
  if (gFails >= 8 && (int32_t)(millis() - gRetryAt) < 0) return false;   // the bus is unhappy: back off 2 s
  uint8_t st = 0;
  if (!rd(QMI_STATUS0, &st, 1)) { if (++gFails >= 8) gRetryAt = millis() + 2000; return false; }
  gFails = 0;
  if (!(st & 1)) return false;
  uint8_t b[6];
  if (!rd(QMI_AX_L, b, 6)) { if (++gFails >= 8) gRetryAt = millis() + 2000; return false; }
  const float k = 1.0f / 8192.0f;         // LSB per g at +-4 g
  x = (int16_t)(b[0] | (b[1] << 8)) * k;
  y = (int16_t)(b[2] | (b[3] << 8)) * k;
  z = (int16_t)(b[4] | (b[5] << 8)) * k;
  return true;
}
#else
bool imuBegin() { return false; }
bool imuPresent() { return false; }
bool imuRead(float &, float &, float &) { return false; }
#endif
