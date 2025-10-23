#include <WiFi.h>
#include <PubSubClient.h>

const char* WIFI_SSID = "Secret";
const char* WIFI_PASS = "55555555";

const char* MQTT_SERVER = "broker.emqx.io";
const int MQTT_PORT = 1883;
const char* CLIENT_ID = "esp32_motor_client";

const char* TOPIC_CTRL  = "anggamys/motor/control";   // "ON" / "OFF"
const char* TOPIC_SPEED = "anggamys/motor/speed/set"; // 0–255 (langsung PWM)
const char* TOPIC_RPM   = "anggamys/motor/speed/rpm"; // publish RPM

WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);

const int LED_PIN = 2;
const int MOTOR_IN1 = 27;
const int MOTOR_IN2 = 26;
const int MOTOR_EN  = 12;

const int PWM_FREQ = 30000;
const int PWM_CHANNEL = 0;
const int PWM_RES = 8;   // 0–255
int dutyCycle = 200;     // default = 200 (~78%)

const byte PIN_RPM = 13;
volatile unsigned long pulseCount = 0;
unsigned long lastMeasure = 0;

// ISR sensor RPM
void IRAM_ATTR countPulse() {
  pulseCount++;
}

// WiFi & MQTT
void connectWiFi() {
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("WiFi: ");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.printf("\nTerhubung ke WiFi, IP: %s\n", WiFi.localIP().toString().c_str());
}

void connectMQTT() {
  while (!mqtt.connected()) {
    Serial.print("MQTT: ");
    if (mqtt.connect(CLIENT_ID)) {
      Serial.println("Terhubung");
      mqtt.subscribe(TOPIC_CTRL);
      mqtt.subscribe(TOPIC_SPEED);
    } else {
      Serial.print("Gagal rc=");
      Serial.println(mqtt.state());
      delay(2000);
    }
  }
}

// Kontrol motor
void motorOn() {
  digitalWrite(MOTOR_IN1, HIGH);
  digitalWrite(MOTOR_IN2, LOW);
  delay(10); // stabilisasi arah
  ledcWrite(PWM_CHANNEL, dutyCycle);
  digitalWrite(LED_PIN, HIGH);
  Serial.printf("Motor ON (PWM=%d)\n", dutyCycle);
}

void motorOff() {
  digitalWrite(MOTOR_IN1, LOW);
  digitalWrite(MOTOR_IN2, LOW);
  ledcWrite(PWM_CHANNEL, 0);
  digitalWrite(LED_PIN, LOW);
  Serial.println("Motor OFF");
}

void setSpeed(int value) {
  value = constrain(value, 0, 255);
  dutyCycle = value;
  ledcWrite(PWM_CHANNEL, dutyCycle);
  Serial.printf("Kecepatan diatur ke %d\n", dutyCycle);
}

// Callback MQTT
void onMessage(char* topic, byte* payload, unsigned int length) {
  String msg;
  for (unsigned int i = 0; i < length; i++) msg += (char)payload[i];
  msg.trim();

  Serial.printf("[%s] %s\n", topic, msg.c_str());

  if (strcmp(topic, TOPIC_CTRL) == 0) {
    if (msg.equalsIgnoreCase("ON")) motorOn();
    else if (msg.equalsIgnoreCase("OFF")) motorOff();
  } 
  else if (strcmp(topic, TOPIC_SPEED) == 0) {
    int pwmValue = msg.toInt();
    setSpeed(pwmValue);
  }
}

// Setup
void setup() {
  Serial.begin(115200);
  pinMode(LED_PIN, OUTPUT);
  pinMode(MOTOR_IN1, OUTPUT);
  pinMode(MOTOR_IN2, OUTPUT);
  pinMode(MOTOR_EN, OUTPUT);
  pinMode(PIN_RPM, INPUT_PULLUP);

  ledcSetup(PWM_CHANNEL, PWM_FREQ, PWM_RES);
  ledcAttachPin(MOTOR_EN, PWM_CHANNEL);
  ledcWrite(PWM_CHANNEL, 0);

  attachInterrupt(digitalPinToInterrupt(PIN_RPM), countPulse, RISING);

  connectWiFi();
  mqtt.setServer(MQTT_SERVER, MQTT_PORT);
  mqtt.setCallback(onMessage);
  connectMQTT();

  Serial.println("Sistem siap menerima perintah MQTT (ON/OFF & 0–255).");
}

// Loop utama
void loop() {
  if (WiFi.status() != WL_CONNECTED) connectWiFi();
  if (!mqtt.connected()) connectMQTT();
  mqtt.loop();

  unsigned long now = millis();
  if (now - lastMeasure >= 1000) {
    detachInterrupt(digitalPinToInterrupt(PIN_RPM));
    float rpm = pulseCount * 60.0; // 1 detik = 1/60 menit
    pulseCount = 0;
    attachInterrupt(digitalPinToInterrupt(PIN_RPM), countPulse, RISING);

    char msg[12];
    dtostrf(rpm, 0, 2, msg);
    mqtt.publish(TOPIC_RPM, msg);
    Serial.printf("RPM: %.2f\n", rpm);

    lastMeasure = now;
  }
}
