const int M1_IN1 = 2;
const int M1_IN2 = 3;
const int M1_EN  = 5;

const int M2_IN1 = 4;
const int M2_IN2 = 7;
const int M2_EN  = 6;

void setup() {
  pinMode(M1_IN1, OUTPUT);
  pinMode(M1_IN2, OUTPUT);
  pinMode(M1_EN, OUTPUT);

  pinMode(M2_IN1, OUTPUT);
  pinMode(M2_IN2, OUTPUT);
  pinMode(M2_EN, OUTPUT);

  // Motor 1 forward
  digitalWrite(M1_IN1, HIGH);
  digitalWrite(M1_IN2, LOW);

  // Motor 2 forward
  digitalWrite(M2_IN1, HIGH);
  digitalWrite(M2_IN2, LOW);

  // Full speed
  analogWrite(M1_EN, 255);
  analogWrite(M2_EN, 255);
}

void loop() {
}
