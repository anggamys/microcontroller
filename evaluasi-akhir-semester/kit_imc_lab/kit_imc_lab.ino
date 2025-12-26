#include <WiFi.h>
#include <PubSubClient.h>

// WiFi & MQTT
const char* SSID   = "Secret";
const char* PASS   = "33333333";
const char* BROKER = "broker.emqx.io";

WiFiClient espClient;
PubSubClient mqtt(espClient);

// Pin Motor & Sensor
const int IN1     = 27;
const int IN2     = 26;
const int EN      = 12;
const int RPM_PIN = 13;
const int PPR     = 10;

// Motor & PWM
volatile unsigned long pulses = 0;
int dutyCycle = 200;
bool motorState = false;
const int MIN_PWM = 50;

// PID parameters
float targetRPM = 1200; // sekarang bisa diubah via MQTT
const float Kp = 0.5, Ki = 0.02, Kd = 0.005;
float integral = 0, prevErr = 0;

// Regresi adaptif
float a = 0.03, b = 40;
const float lr = 0.00002;

// Smoothing PWM
float pwmFiltered = 0;
const float alpha = 0.2;
const int MAX_DELTA_PWM = 8;

// ISR RPM
void IRAM_ATTR countPulse() {
  pulses++;
}

// Motor control
void motorOn() {
  digitalWrite(IN1, HIGH);
  digitalWrite(IN2, LOW);
  motorState = true;
  ledcWrite(0, max(dutyCycle, MIN_PWM));
  Serial.printf("Motor ON PWM=%d\n", dutyCycle);
}

void motorOff() {
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, LOW);
  motorState = false;
  ledcWrite(0, 0);
  Serial.println("Motor OFF");
}

// MQTT callback
void callback(char* topic, byte* payload, unsigned int length) {
  payload[length] = 0;
  String msg = String((char*)payload);
  msg.trim();

  if (String(topic) == "lab/pwm") {
    dutyCycle = constrain(msg.toInt(), 0, 255);
    if (motorState) ledcWrite(0, max(dutyCycle, MIN_PWM));
    Serial.printf("Set PWM: %d\n", dutyCycle);

  } else if (String(topic) == "lab/control") {
    if (msg.equalsIgnoreCase("ON")) motorOn();
    else if (msg.equalsIgnoreCase("OFF")) motorOff();

  } else if (String(topic) == "lab/target") {  // update target RPM via MQTT
    float t = msg.toFloat();
    if (t > 0) {
      targetRPM = t;
      Serial.printf("Target RPM updated: %.2f\n", targetRPM);
    }
  }
}

// Publish JSON data
void publishData(float rpm, int pwm) {
  char msg[128];
  snprintf(msg, sizeof(msg),
           "{\"rpm\":%.2f,\"pwm\":%d,\"target\":%.2f}",
           rpm, pwm, targetRPM);
  mqtt.publish("lab/status", msg, true);
}

// Setup
void setup() {
  Serial.begin(115200);

  pinMode(IN1, OUTPUT);
  pinMode(IN2, OUTPUT);
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, LOW);

  pinMode(RPM_PIN, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(RPM_PIN), countPulse, RISING);

  ledcSetup(0, 30000, 8);
  ledcAttachPin(EN, 0);
  ledcWrite(0, 0);

  WiFi.begin(SSID, PASS);
  Serial.print("Connecting WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(200);
    Serial.print(".");
  }
  Serial.println("\nWiFi connected");

  mqtt.setServer(BROKER, 1883);
  mqtt.setCallback(callback);
}

// Loop
unsigned long lastMeasure = 0;

void loop() {
  if (!mqtt.connected()) {
    if (mqtt.connect("clientMotor")) {
      mqtt.subscribe("lab/pwm");
      mqtt.subscribe("lab/control");
      mqtt.subscribe("lab/target");  // subscribe targetRPM
      Serial.println("MQTT connected & subscribed");
    }
  }
  mqtt.loop();

  unsigned long now = millis();
  if (now - lastMeasure >= 300) {
    noInterrupts();
    unsigned long count = pulses;
    pulses = 0;
    interrupts();

    float rpm = (count / (float)PPR) * (60.0 / ((now - lastMeasure) / 1000.0));

    float error = targetRPM - rpm;
    integral += error * 0.3;
    integral = constrain(integral, -500, 500);
    float deriv = error - prevErr;
    prevErr = error;
    float pidOut = Kp * error + Ki * integral + Kd * deriv;

    float pwmReg = a * rpm + b;
    float pwmTarget = 0.7 * pidOut + 0.3 * pwmReg;
    pwmTarget = constrain(pwmTarget, MIN_PWM, 255);

    pwmFiltered = alpha * pwmTarget + (1 - alpha) * pwmFiltered;
    int pwmStep = (int)pwmFiltered;

    int delta = pwmStep - dutyCycle;
    if (delta > MAX_DELTA_PWM) pwmStep = dutyCycle + MAX_DELTA_PWM;
    else if (delta < -MAX_DELTA_PWM) pwmStep = dutyCycle - MAX_DELTA_PWM;

    if (error > 5) {
      const float aggressiveGain = 0.2;
      pwmStep += (int)min(error * aggressiveGain, (float)(MAX_DELTA_PWM * 2));
    } else if (error < -5) {
      pwmStep -= (int)fmin(-error * 0.05, (float)MAX_DELTA_PWM);
    }

    dutyCycle = constrain(pwmStep, MIN_PWM, 255);
    if (motorState) ledcWrite(0, dutyCycle);

    float deltaPWM = dutyCycle - pwmReg;
    a += lr * deltaPWM * (rpm / 60.0);
    b += lr * deltaPWM;
    a = constrain(a, -1, 1);
    b = constrain(b, 0, 255);

    publishData(rpm, dutyCycle);
    Serial.printf("RPM=%.2f PWM=%d a=%.3f b=%.3f err=%.2f\n",
                  rpm, dutyCycle, a, b, error);

    lastMeasure = now;
  }
}
