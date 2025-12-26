import json
import time
import matplotlib.pyplot as plt
from matplotlib.animation import FuncAnimation
import paho.mqtt.client as mqtt

# MQTT Broker
BROKER = "broker.emqx.io"
TOPIC = "lab/status"

# Buffer untuk data
rpm_data = []
pwm_data = []
target_data = []
time_data = []

MAX_POINTS = 200  # lebih panjang untuk rentang X

# MQTT callback
def on_connect(client, userdata, flags, rc, properties=None):
    print("Connected with result code", rc)
    client.subscribe(TOPIC)

def on_message(client, userdata, msg):
    try:
        data = json.loads(msg.payload.decode())
        rpm_data.append(data.get("rpm", 0))
        pwm_data.append(data.get("pwm", 0))
        target_data.append(data.get("target", 0))
        time_data.append(time.time())

        # batasi buffer
        if len(rpm_data) > MAX_POINTS:
            rpm_data.pop(0)
            pwm_data.pop(0)
            target_data.pop(0)
            time_data.pop(0)
    except Exception as e:
        print("Error parsing message:", e)

# MQTT setup
client = mqtt.Client(client_id="", userdata=None, protocol=mqtt.MQTTv311)
client.on_connect = on_connect
client.on_message = on_message
client.connect(BROKER, 1883, 60)
client.loop_start()

# Setup plot
plt.style.use("ggplot")
fig, (ax_rpm, ax_pwm) = plt.subplots(2, 1, figsize=(12, 6), sharex=True)

line_rpm, = ax_rpm.plot([], [], label="RPM", color="blue", linewidth=2)
line_target, = ax_rpm.plot([], [], label="Target RPM", color="green", linestyle="--", linewidth=2)
ax_rpm.set_ylabel("RPM")
ax_rpm.set_title("Monitoring Motor DC (ESP32)")
ax_rpm.legend()

line_pwm, = ax_pwm.plot([], [], label="PWM", color="red", linewidth=2)
ax_pwm.set_xlabel("Waktu (s)")
ax_pwm.set_ylabel("PWM")
ax_pwm.legend()

# Fungsi update grafik
def update(frame):
    if not time_data:
        return line_rpm, line_target, line_pwm

    t0 = time_data[0]
    x = [t - t0 for t in time_data]

    line_rpm.set_data(x, rpm_data)
    line_target.set_data(x, target_data)
    line_pwm.set_data(x, pwm_data)

    # Autoscale Y
    ax_rpm.relim()
    ax_rpm.autoscale_view()
    ax_pwm.relim()
    ax_pwm.autoscale_view()

    # X axis selalu dari 0 sampai durasi data terakhir
    ax_rpm.set_xlim(left=0, right=max(30, x[-1]))  # minimal 30 detik atau sesuai data
    ax_pwm.set_xlim(left=0, right=max(30, x[-1]))

    return line_rpm, line_target, line_pwm

ani = FuncAnimation(fig, update, interval=300, cache_frame_data=False)
plt.show()