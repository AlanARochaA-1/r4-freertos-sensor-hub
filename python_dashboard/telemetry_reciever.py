import csv
import time
from collections import deque
from datetime import datetime
import serial
import matplotlib.pyplot as plt
import matplotlib.animation as animation

# --- Configuration ---
SERIAL_PORT = "COM3"
BAUD_RATE = 115200
WINDOW_SIZE = 100  # Number of live samples shown on screen (100 samples @ 20Hz = 5 seconds)

# Generate a unique CSV log filename for this test run
log_filename = f"telemetry_log_{datetime.now().strftime('%Y%m%d_%H%M%S')}.csv"

# Ring buffers (deques) for fast, fixed-memory live plotting
timestamps = deque(maxlen=WINDOW_SIZE)
accel_x = deque(maxlen=WINDOW_SIZE)
accel_y = deque(maxlen=WINDOW_SIZE)
accel_z = deque(maxlen=WINDOW_SIZE)
temp_c = deque(maxlen=WINDOW_SIZE)

packet_count = 0
dropped_packets = 0

# Open Serial Port
print(f"[INFO] Connecting to {SERIAL_PORT} at {BAUD_RATE} baud...")
ser = serial.Serial(SERIAL_PORT, BAUD_RATE, timeout=0.1)
time.sleep(2.0)  # Allow Arduino auto-reset to finish
ser.reset_input_buffer()

# Open CSV File for Data Logging
csv_file = open(log_filename, mode="w", newline="")
csv_writer = csv.writer(csv_file)
csv_writer.writerow(["pc_timestamp", "mcu_uptime_ms", "accel_x_g", "accel_y_g", "accel_z_g", "temp_c"])
print(f"[INFO] Logging telemetry to {log_filename}. Close the plot window to stop.")

# --- Set Up Live Matplotlib Dashboard ---
plt.style.use("dark_background")
fig, (ax1, ax2) = plt.subplots(2, 1, figsize=(10, 6), sharex=True)
fig.canvas.manager.set_window_title("UNO R4 WiFi - FreeRTOS Real-Time Telemetry")

line_ax, = ax1.plot([], [], label="Accel X (g)", color="#00ffcc", linewidth=1.5)
line_ay, = ax1.plot([], [], label="Accel Y (g)", color="#ff6699", linewidth=1.5)
line_az, = ax1.plot([], [], label="Accel Z (g)", color="#ffcc00", linewidth=1.5)
ax1.set_ylabel("Acceleration (g)")
ax1.set_ylim(-2.5, 12.0)
ax1.grid(True, alpha=0.2)
ax1.legend(loc="upper right")

line_temp, = ax2.plot([], [], label="Die Temp (°C)", color="#66b3ff", linewidth=1.8)
ax2.set_ylabel("Temp (°C)")
ax2.set_xlabel("MCU Uptime (seconds)")
ax2.set_ylim(20.0, 32.0)
ax2.grid(True, alpha=0.2)
ax2.legend(loc="upper right")


def update_plot(frame):
    global packet_count, dropped_packets

    # Read all waiting lines in the serial buffer so the plot never lags behind
    while ser.in_waiting > 0:
        try:
            raw_line = ser.readline().decode("utf-8", errors="ignore").strip()
            if not raw_line:
                continue

            parts = raw_line.split(",")
            if len(parts) != 5:
                dropped_packets += 1
                continue

            mcu_ms = int(parts[0])
            ax_val = float(parts[1])
            ay_val = float(parts[2])
            az_val = float(parts[3])
            t_val = float(parts[4])

            # Append to ring buffers
            timestamps.append(mcu_ms / 1000.0)
            accel_x.append(ax_val)
            accel_y.append(ay_val)
            accel_z.append(az_val)
            temp_c.append(t_val)

            # Log to CSV
            csv_writer.writerow([datetime.now().isoformat(), mcu_ms, ax_val, ay_val, az_val, t_val])
            packet_count += 1

        except ValueError:
            # Handles partial first line if we connected mid-transmission
            dropped_packets += 1

    if len(timestamps) > 1:
        t_list = list(timestamps)
        line_ax.set_data(t_list, list(accel_x))
        line_ay.set_data(t_list, list(accel_y))
        line_az.set_data(t_list, list(accel_z))
        line_temp.set_data(t_list, list(temp_c))

        ax1.set_xlim(t_list[0], t_list[-1])
        ax1.set_title(f"Live IMU Telemetry | Packets Received: {packet_count} | Corrupted/Partial: {dropped_packets}")

    return line_ax, line_ay, line_az, line_temp


ani = animation.FuncAnimation(fig, update_plot, interval=40, blit=False, cache_frame_data=False)

try:
    plt.tight_layout()
    plt.show()
finally:
    ser.close()
    csv_file.close()
    print(f"[INFO] Clean shutdown. Saved {packet_count} packets to {log_filename}.")
