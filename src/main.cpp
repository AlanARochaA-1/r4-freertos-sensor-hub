#include <Arduino.h>
#include <Arduino_FreeRTOS.h>

#define LED_PIN_MASK (1U << 11)

typedef struct {
  uint32_t timestamp_ms;
  float accel_x;
  float accel_y;
  float accel_z;
  float temp_c;
} TelemetryPacket_t;

QueueHandle_t xTelemetryQueue;

// Shared configuration variables controlled by PC commands
volatile bool g_streaming_enabled = true;
volatile uint32_t g_sample_period_ms = 50; // Default: 20 Hz

// ---------------------------------------------------------------------------
// TASK 1 (Producer): Samples sensor at dynamic rate when streaming is enabled
// ---------------------------------------------------------------------------
void vSensorTask(void *pvParameters) {
  (void)pvParameters;
  TickType_t xLastWakeTime = xTaskGetTickCount();
  uint8_t led_counter = 0;
  float phase = 0.0f;

  for (;;) {
    // Read current period safely
    TickType_t xFrequency = pdMS_TO_TICKS(g_sample_period_ms);

    if (g_streaming_enabled) {
      if (++led_counter >= 10) {
        led_counter = 0;
        R_PORT1->PODR ^= LED_PIN_MASK;
      }

      TelemetryPacket_t packet;
      packet.timestamp_ms = millis();
      packet.accel_x = sinf(phase) * 1.0f;
      packet.accel_y = cosf(phase) * 0.5f;
      packet.accel_z = 9.81f + (sinf(phase * 2.0f) * 0.1f);
      packet.temp_c  = 24.5f + (sinf(phase * 0.2f) * 0.5f);
      phase += 0.15f;

      xQueueSend(xTelemetryQueue, &packet, 0);
    } else {
      // Turn LED solid OFF when paused
      R_PORT1->PODR &= ~LED_PIN_MASK;
    }

    vTaskDelayUntil(&xLastWakeTime, xFrequency);
  }
}

// ---------------------------------------------------------------------------
// Helper: Parses incoming host commands terminated by '\n'
// ---------------------------------------------------------------------------
void processHostCommand(String cmd) {
  cmd.trim();
  cmd.toUpperCase();

  if (cmd == "PING") {
    Serial.println("ACK:PONG");
  } else if (cmd == "START") {
    g_streaming_enabled = true;
    Serial.println("ACK:STARTED");
  } else if (cmd == "STOP") {
    g_streaming_enabled = false;
    xQueueReset(xTelemetryQueue); // Flush stale packets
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

// ---------------------------------------------------------------------------
// TASK 2 (Consumer & Command Handler): Sends telemetry & checks incoming UART
// ---------------------------------------------------------------------------
void vTelemetryTask(void *pvParameters) {
  (void)pvParameters;
  TelemetryPacket_t rxPacket;
  String rxBuffer = "";

  for (;;) {
    // 1. Check for incoming commands from PC without blocking
    while (Serial.available() > 0) {
      char c = (char)Serial.read();
      if (c == '\n') {
        processHostCommand(rxBuffer);
        rxBuffer = "";
      } else if (rxBuffer.length() < 64) {
        rxBuffer += c;
      }
    }

    // 2. Wait up to 10ms for a telemetry packet (keeps command response fast)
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
  xTelemetryQueue = xQueueCreate(10, sizeof(TelemetryPacket_t));

  if (xTelemetryQueue != NULL) {
    xTaskCreate(vSensorTask, "SensorTask", 512, NULL, 2, NULL);
    xTaskCreate(vTelemetryTask, "TelemetryTask", 512, NULL, 1, NULL);
    vTaskStartScheduler();
  }
}

void loop() {}