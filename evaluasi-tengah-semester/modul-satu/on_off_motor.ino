const int LED_PIN = 2;
const int MOTOR_IN1 = 27;
const int MOTOR_IN2 = 26;
const int MOTOR_EN = 12;
const byte PIN_RPM = 13;

const int PWM_FREQ = 30000;
const int PWM_CHANNEL = 0;
const int PWM_RESOLUTION = 8;

volatile int revCount = 0;
int dutyCycle = 200;
char cmd = 0;

void setup() {
  Serial.begin(115200);
  pinMode(LED_PIN, OUTPUT);
  pinMode(MOTOR_IN1, OUTPUT);
  pinMode(MOTOR_IN2, OUTPUT);
  pinMode(MOTOR_EN, OUTPUT);
  pinMode(PIN_RPM, INPUT_PULLUP);

  ledcSetup(PWM_CHANNEL, PWM_FREQ, PWM_RESOLUTION);
  ledcAttachPin(MOTOR_EN, PWM_CHANNEL);

  Serial.println("Sistem siap. Kirim '1' ON, '0' OFF, atau 'S###' untuk speed (0-255)");
}

void motorOn() {
  digitalWrite(MOTOR_IN1, HIGH);
  digitalWrite(MOTOR_IN2, LOW);
  ledcWrite(PWM_CHANNEL, dutyCycle);
  digitalWrite(LED_PIN, HIGH);
  Serial.println("Motor ON");
}

void motorOff() {
  digitalWrite(MOTOR_IN1, LOW);
  digitalWrite(MOTOR_IN2, LOW);
  ledcWrite(PWM_CHANNEL, 0);
  digitalWrite(LED_PIN, LOW);
  Serial.println("Motor OFF");
}

void loop() {
  if (Serial.available() > 0) {
    String input = Serial.readStringUntil('\n');
    input.trim();

    if (input == "1") {
      motorOn();
    } else if (input == "0") {
      motorOff();
    } else if (input.startsWith("S")) {
      int val = input.substring(1).toInt();
      dutyCycle = constrain(val, 0, 255);
      ledcWrite(PWM_CHANNEL, dutyCycle);
      Serial.print("Kecepatan diatur ke ");
      Serial.println(dutyCycle);
    }
  }
}
