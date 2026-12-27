import time
import pytest
import serial

PORT = "COM3"
BAUD = 115200

@pytest.fixture(scope="module")
def mcu():
    ser = serial.Serial(PORT, BAUD, timeout=0.5)
    time.sleep(2.0)  # Wait for RA4M1 reset
    ser.reset_input_buffer()
    yield ser
    # Ensure streaming is left ON after tests finish
    ser.write(b"START\n")
    ser.close()

def send_command_and_wait_ack(ser, cmd: str, expected_prefix: str, timeout: float = 1.5) -> str:
    ser.reset_input_buffer()
    ser.write(f"{cmd}\n".encode("utf-8"))
    deadline = time.time() + timeout
    while time.time() < deadline:
        line = ser.readline().decode("utf-8", errors="ignore").strip()
        if line.startswith(expected_prefix) or line.startswith("ERR:"):
            return line
    raise TimeoutError(f"Did not receive {expected_prefix} for command '{cmd}'")

def test_ping_handshake(mcu):
    resp = send_command_and_wait_ack(mcu, "PING", "ACK:")
    assert resp == "ACK:PONG"

def test_stop_and_start_streaming(mcu):
    assert send_command_and_wait_ack(mcu, "STOP", "ACK:") == "ACK:STOPPED"
    time.sleep(0.2)
    mcu.reset_input_buffer()
    time.sleep(0.3)
    # Verify zero telemetry lines arrive while stopped
    assert mcu.in_waiting == 0

    assert send_command_and_wait_ack(mcu, "START", "ACK:") == "ACK:STARTED"

def test_dynamic_sample_rate_change(mcu):
    assert send_command_and_wait_ack(mcu, "RATE=50", "ACK:") == "ACK:RATE=50"
    mcu.reset_input_buffer()
    time.sleep(1.0)
    lines = [l for l in mcu.read_all().decode("utf-8", errors="ignore").splitlines() if "," in l]
    # At 50 Hz over 1 second, expect roughly 45 to 55 valid CSV packets
    assert 42 <= len(lines) <= 58, f"Expected ~50 packets/sec, got {len(lines)}"
    # Restore default 20 Hz
    assert send_command_and_wait_ack(mcu, "RATE=20", "ACK:") == "ACK:RATE=20"

def test_invalid_command_error_handling(mcu):
    resp = send_command_and_wait_ack(mcu, "RATE=999", "ERR:")
    assert resp == "ERR:INVALID_RATE"