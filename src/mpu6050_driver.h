#ifndef MPU6050_DRIVER_H
#define MPU6050_DRIVER_H

#include <Arduino.h>
#include <Wire.h>

// MPU-6050 Default I2C Address (AD0 pin low/floating)
#define MPU6050_ADDR          0x68

// MPU-6050 Register Map
#define REG_SMPLRT_DIV        0x19
#define REG_CONFIG            0x1A
#define REG_GYRO_CONFIG       0x1B
#define REG_ACCEL_CONFIG      0x1C
#define REG_INT_ENABLE        0x38
#define REG_ACCEL_XOUT_H      0x3B  // Start of 14-byte burst read
#define REG_PWR_MGMT_1        0x6B
#define REG_WHO_AM_I          0x75

typedef struct {
  float accel_x_g;
  float accel_y_g;
  float accel_z_g;
  float temp_c;
  float gyro_x_dps;
  float gyro_y_dps;
  float gyro_z_dps;
} MPU6050_Data_t;

class MPU6050Driver {
public:
  bool begin(TwoWire &wirePort = Wire);
  bool readAll(MPU6050_Data_t &data);

private:
  TwoWire *_wire;
  bool writeRegister(uint8_t reg, uint8_t value);
  uint8_t readRegister(uint8_t reg);
};

#endif
