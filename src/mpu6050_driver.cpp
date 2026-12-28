#include "mpu6050_driver.h"

bool MPU6050Driver::begin(TwoWire &wirePort) {
  _wire = &wirePort;
  _wire->begin();
  _wire->setClock(400000); // Fast-mode I2C (400 kHz)

  // 1. Verify chip identity via WHO_AM_I register (0x75)
  uint8_t who_am_i = readRegister(REG_WHO_AM_I);
  if (who_am_i != 0x68 && who_am_i != 0x70 && who_am_i != 0x72) {
    return false; // Sensor not connected or wiring issue
  }

  // 2. Wake up MPU-6050 (clear SLEEP bit in PWR_MGMT_1) and use PLL with X-gyro ref
  if (!writeRegister(REG_PWR_MGMT_1, 0x01)) return false;
  delay(10);

  // 3. Configure Digital Low-Pass Filter (DLPF_CFG = 3 -> ~44Hz bandwidth)
  writeRegister(REG_CONFIG, 0x03);

  // 4. Set Gyroscope full-scale range to +/- 250 deg/s (FS_SEL = 0)
  writeRegister(REG_GYRO_CONFIG, 0x00);

  // 5. Set Accelerometer full-scale range to +/- 2g (AFS_SEL = 0)
  writeRegister(REG_ACCEL_CONFIG, 0x00);

  return true;
}

bool MPU6050Driver::readAll(MPU6050_Data_t &data) {
  // Point internal register cursor to ACCEL_XOUT_H (0x3B)
  _wire->beginTransmission(MPU6050_ADDR);
  _wire->write(REG_ACCEL_XOUT_H);
  if (_wire->endTransmission(false) != 0) {
    return false; // Repeated start failed (bus error)
  }

  // Burst-read 14 consecutive bytes (Accel[6], Temp[2], Gyro[6])
  uint8_t bytesRead = _wire->requestFrom((uint8_t)MPU6050_ADDR, (uint8_t)14, (uint8_t)true);
  if (bytesRead != 14) {
    return false;
  }

  // Combine big-endian MSB and LSB pairs into signed 16-bit integers
  int16_t raw_ax   = (int16_t)((_wire->read() << 8) | _wire->read());
  int16_t raw_ay   = (int16_t)((_wire->read() << 8) | _wire->read());
  int16_t raw_az   = (int16_t)((_wire->read() << 8) | _wire->read());
  int16_t raw_temp = (int16_t)((_wire->read() << 8) | _wire->read());
  int16_t raw_gx   = (int16_t)((_wire->read() << 8) | _wire->read());
  int16_t raw_gy   = (int16_t)((_wire->read() << 8) | _wire->read());
  int16_t raw_gz   = (int16_t)((_wire->read() << 8) | _wire->read());

  // Convert raw ADC counts to physical units per MPU-6050 datasheet
  data.accel_x_g  = raw_ax / 16384.0f;
  data.accel_y_g  = raw_ay / 16384.0f;
  data.accel_z_g  = raw_az / 16384.0f;
  data.temp_c     = (raw_temp / 340.0f) + 36.53f;
  data.gyro_x_dps = raw_gx / 131.0f;
  data.gyro_y_dps = raw_gy / 131.0f;
  data.gyro_z_dps = raw_gz / 131.0f;

  return true;
}

bool MPU6050Driver::writeRegister(uint8_t reg, uint8_t value) {
  _wire->beginTransmission(MPU6050_ADDR);
  _wire->write(reg);
  _wire->write(value);
  return (_wire->endTransmission(true) == 0);
}

uint8_t MPU6050Driver::readRegister(uint8_t reg) {
  _wire->beginTransmission(MPU6050_ADDR);
  _wire->write(reg);
  if (_wire->endTransmission(false) != 0) {
    return 0xFF;
  }
  _wire->requestFrom((uint8_t)MPU6050_ADDR, (uint8_t)1, (uint8_t)true);
  return _wire->available() ? _wire->read() : 0xFF;
}
