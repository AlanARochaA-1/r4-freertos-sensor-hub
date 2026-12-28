# Real-Time Embedded Sensor Hub & HIL Test Suite (Arduino UNO R4 WiFi)

An end-to-end embedded telemetry system built on the **Renesas RA4M1 (32-bit Arm Cortex-M4)** microcontroller using **FreeRTOS**, direct memory-mapped register control, a **Python live telemetry dashboard**, and an automated **Hardware-in-the-Loop (HIL) `pytest` suite**.

## System Architecture
- **Firmware (`src/main.cpp`):**
  - Direct register manipulation (`R_PORT1->PDR` / `R_PORT1->PODR`) for deterministic GPIO status control.
  - Preemptive **FreeRTOS** multitasking separating deterministic `vTaskDelayUntil` data acquisition (`vSensorTask`) from asynchronous UART framing and command parsing (`vTelemetryTask`).
  - Thread-safe inter-task communication via `xQueueCreate` (`TelemetryPacket_t`).
  - Bidirectional ASCII command interface (`PING`, `START`, `STOP`, `RATE=<1-100>`).
- **Host Telemetry Dashboard (`python_dashboard/`):**
  - Real-time `pyserial` packet parser with ring-buffer (`collections.deque`) plotting in `matplotlib` and automated timestamped CSV logging.
- **Automated HIL Verification (`tests/test_hil_firmware.py`):**
  - Automated `pytest` suite validating command latency, queue flushing, dynamic FreeRTOS sample-rate reconfiguration, and error handling directly against physical hardware.

## How to Run
1. Flash firmware via PlatformIO (`pio run -t upload`).
2. Run HIL hardware verification: `py -m pytest -v`
3. Launch live telemetry dashboard: `py python_dashboard/telemetry_reciever.py`
