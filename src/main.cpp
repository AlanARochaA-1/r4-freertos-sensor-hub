#include <Arduino.h>
#include <Arduino_FreeRTOS.h>
#include "mpu6050_driver.h"

#define LED_PIN_MASK (1U << 11)

typedef struct {
  uint32_t timestamp_ms;
  float accel_x;
  float accel_y;
  float accel_z;
  float temp_c;
} TelemetryPacket_t;

QueueHandle_t xTelemetryQueue;
MPU6050Driver imu;
bool g_imu_connected = false;

volatile bool g_streaming_enabled = true;
volatile uint32_t g_sample_period_ms = 50; // Default: 20 Hz

// ---------------------------------------------------------------------------
// TASK 1 (Producer): Reads physical MPU-6050 over I2C (or falls back if unplugged)
// ---------------------------------------------------------------------------
void vSensorTask(void *pvParameters) {
  (void)pvParameters;
  TickType_t xLastWakeTime = xTaskGetTickCount();
  uint8_t led_counter = 0;
  float phase = 0.0f;
  MPU6050_Data_t imuData;

  for (;;) {
    TickType_t xFrequency = pdMS_TO_TICKS(g_sample_period_ms);

    if (g_streaming_enabled) {
      if (++led_counter >= 10) {
        led_counter = 0;
        R_PORT1->PODR ^= LED_PIN_MASK;
      }

      TelemetryPacket_t packet;
      packet.timestamp_ms = millis();

      if (g_imu_connected && imu.readAll(imuData)) {
        // Real physical MPU-6050 readings
        packet.accel_x = imuData.accel_x_g;
        packet.accel_y = imuData.accel_y_g;
        packet.accel_z = imuData.accel_z_g;
        packet.temp_c  = imuData.temp_c;
      } else {
        // Fallback synthetic signal if sensor is unplugged
        packet.accel_x = sinf(phase) * 1.0f;
        packet.accel_y = cosf(phase) * 0.5f;
        packet.accel_z = 1.0f + (sinf(phase * 2.0f) * 0.05f);
        packet.temp_c  = 24.5f + (sinf(phase * 0.2f) * 0.5f);
        phase += 0.15f;
      }

      xQueueSend(xTelemetryQueue, &packet, 0);
    } else {
      R_PORT1->PODR &= ~LED_PIN_MASK;
    }

    vTaskDelayUntil(&xLastWakeTime, xFrequency);
  }
}

void processHostCommand(String cmd) {
  cmd.trim();
  cmd.toUpperCase();

  if (cmd == "PING") {
    Serial.println("ACK:PONG");
  } else if (cmd == "STATUS") {
    Serial.println(g_imu_connected ? "ACK:IMU_ONLINE" : "ACK:IMU_SIMULATED");
  } else if (cmd == "START") {
    g_streaming_enabled = true;
    Serial.println("ACK:STARTED");
  } else if (cmd == "STOP") {
    g_streaming_enabled = false;
    xQueueReset(xTelemetryQueue);
    Serial.println("ACK:STOPPED");
  } else if (cmd.startsWith("RATE=")) {
    int hz = cmd.substring(5).toInt();
    if (hz >= 1 && hz <= 100) {
      g_sample_period_ms = 1000 / hz;
      Serial.print("ACK:RATE=");
      Serial.println(hz);
    } else {
      Serial.println("ERR:INVALID_RATE");
    }
  } else if (cmd.length() > 0) {
    Serial.println("ERR:UNKNOWN_CMD");
  }
}

void vTelemetryTask(void *pvParameters) {
  (void)pvParameters;
  TelemetryPacket_t rxPacket;
  String rxBuffer = "";

  for (;;) {
    while (Serial.available() > 0) {
      char c = (char)Serial.read();
      if (c == '\n') {
        processHostCommand(rxBuffer);
        rxBuffer = "";
      } else if (rxBuffer.length() < 64) {
        rxBuffer += c;
      }
    }

    if (xQueueReceive(xTelemetryQueue, &rxPacket, pdMS_TO_TICKS(10)) == pdPASS) {
      if (g_streaming_enabled) {
        Serial.print(rxPacket.timestamp_ms);
        Serial.print(",");
        Serial.print(rxPacket.accel_x, 3);
        Serial.print(",");
        Serial.print(rxPacket.accel_y, 3);
        Serial.print(",");
        Serial.print(rxPacket.accel_z, 3);
        Serial.print(",");
        Serial.println(rxPacket.temp_c, 2);
      }
    }
  }
}

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 3000) {
    ;
  }

  R_PORT1->PDR |= LED_PIN_MASK;

  // Attempt to initialize physical MPU-6050 over I2C
  g_imu_connected = imu.begin(Wire);

  xTelemetryQueue = xQueueCreate(10, sizeof(TelemetryPacket_t));
  if (xTelemetryQueue != NULL) {
    xTaskCreate(vSensorTask, "SensorTask", 512, NULL, 2, NULL);
    xTaskCreate(vTelemetryTask, "TelemetryTask", 512, NULL, 1, NULL);
    vTaskStartScheduler();
  }
}

void loop() {}