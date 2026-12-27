#include <Arduino.h>
#include <Arduino_FreeRTOS.h>

// put function declarations here:
//int myFunction(int, int);

//void setup() {
  // put your setup code here, to run once:
//  int result = myFunction(2, 3);
//}

//void loop() {
  // put your main code here, to run repeatedly:
//}

// put function definitions here:
//int myFunction(int x, int y) {
//  return x + y;
//}


//Upgrade 1: Bare-Metal Register Control (Zero digitalWrite or delay)

// Set P111 corresponds to Bit 11 of Port 1 on the Renesas RA4M1
//#define LED_PIN_MASK (1U << 11)

//void setup() {
//  Serial.begin(115200);

  //Set P111 direction to OUTPUT directly via the Port Direction Register (PDR)
//  R_PORT1->PDR |= LED_PIN_MASK;
//}

//void loop(){
//  static uint32_t last_tick = 0;
//  uint32_t now = millis();

  //Non-blocking 500ms timer (never freeze the CPU with delay())
//  if (now - last_tick >= 500) {
//    last_tick = now;

    //Toggle P111 directly in the Port Output Data Register (PODR)
//    R_PORT1->PODR ^= LED_PIN_MASK;

//    Serial.print("[Register Write] R_PORT1->P0DR = 0x");
//    Serial.println(R_PORT1->PODR, HEX);
//  }
//}

//P111 corresponds to Bit 11 of Port 1 (Built-in LED)
#define LED_PIN_MASK (1U << 11)

//Data Structure passed safely between FreeRTOS tasks
typedef struct {
  uint32_t timestamp_ms;
  float accel_x;
  float accel_y;
  float accel_z;
  float temp_c;
} TelemtryPacket_t;

//Global FreeRTOS Queue handle
QueueHandle_t xTelemtryQueue;


//----------------------------------------------------------------------------
// TASK 1 (Producer): Simulates 20 Hz MPU-6050 sampling & toggles hardware LED
//----------------------------------------------------------------------------
void vSensorTask(void *pvParameters){
  (void)pvParameters;
  TickType_t xLastWakeTime = xTaskGetTickCount();
  const TickType_t xFrequency = pdMS_TO_TICKS(50); //50ms = 20Hz sample rate

  uint8_t led_counter = 0;
  float phase = 0.0f;

  for (;;){
    // 1. Toggle hardware LED every 10 samples (500ms) via direct register write 
    if (++led_counter >= 10){
      led_counter = 0;
      R_PORT1->PODR ^= LED_PIN_MASK;
    }
    // 2. Generate synthetic IMU waves (we will swap this for I2C MPU-6959 reads)
    TelemtryPacket_t packet;
    packet.timestamp_ms = millis();                
    packet.accel_x = sinf(phase) * 1.0f;           //Simulated +/- 1.0g wave
    packet.accel_y = cosf(phase) * 0.5f;           //Simulated +/- 0.5g wave
    packet.accel_z = 9.81f + (sinf(phase * 2.0f) * 0.1f); //Gravity + noise
    packet.temp_c = 24.5f + (sinf(phase * 0.2f) * 0.5f); // Simulated die temp
    phase += 0.15f;

    // 3. Push packet into thread-safe FreeRTOS queue (do not block if full)
    xQueueSend(xTelemtryQueue, &packet, 0);

    // 4. Sleep until exact next 50ms hardware tick
    vTaskDelayUntil(&xLastWakeTime, xFrequency);
  }
}

//-------------------------------------------------------------------------
// TASK 2: (Consumer): Waits for queued packets and streams over USB Serial
//-------------------------------------------------------------------------
void vTelemtryTask(void *pvParameters){
  (void)pvParameters;
  TelemtryPacket_t rxPacket;

  for(;;) {
    // Block efficiently (0% CPU usage) unitl a packet arrives in the queue
    if (xQueueReceive(xTelemtryQueue, &rxPacket, portMAX_DELAY) == pdPASS){
      // Output clean CSV format: timestamp,ax,ay,az,temp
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

void setup(){
  Serial.begin(115200);
  while (!Serial && millis() < 3000) {
    ; // Wait briefly for USB Serial connection 
  }

  // Configure P111 as output via Port Direction Register 
  R_PORT1->PDR |= LED_PIN_MASK;

  // Create a queue capable of holding 10 telemtryPacket_t structs
  xTelemtryQueue = xQueueCreate(10, sizeof(TelemtryPacket_t));

  if(xTelemtryQueue != NULL) {
    //Create Sensor Task (Higher Priority: 2, Stack: 512 words)
    xTaskCreate(vSensorTask, "SensorTask", 512, NULL, 2, NULL);

    //Create Telemtry Task (Lower Priority: 1, Stack: 512 words)
    xTaskCreate(vTelemtryTask, "TelemtryTask", 512, NULL, 1, NULL);

    //Start the FreeRTOS real-tiem scheduler
    vTaskStartScheduler();
  }
}

void loop() {
  //Never Reached once vTaskStartScheduler() takes control of the CPU
}