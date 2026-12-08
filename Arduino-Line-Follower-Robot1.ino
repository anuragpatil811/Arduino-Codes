
/*
  Project: IR Black Line Detection Robot
  Arduino UNO + L293DNE + IR Sensor

  Black detected -> Move forward
  White detected -> Stop
*/

// Motor A
const int MOTOR_A_IN1 = 8;
const int MOTOR_A_IN2 = 9;
const int MOTOR_A_EN = 11;

// Motor B
const int MOTOR_B_IN1 = 6;
const int MOTOR_B_IN2 = 7;
const int MOTOR_B_EN = 10;

// IR Sensor
const int IR_SENSOR = A0;

// Change to HIGH if your sensor
// outputs HIGH on black.
const int BLACK_STATE = LOW;

// Motor speed
const int MOTOR_SPEED = 150;

void setup() {
  Serial.begin(9600);

  pinMode(MOTOR_A_IN1, OUTPUT);
  pinMode(MOTOR_A_IN2, OUTPUT);
  pinMode(MOTOR_A_EN, OUTPUT);

  pinMode(MOTOR_B_IN1, OUTPUT);
  pinMode(MOTOR_B_IN2, OUTPUT);
  pinMode(MOTOR_B_EN, OUTPUT);

  pinMode(IR_SENSOR, INPUT);

  stopMotors();

  Serial.println("IR Robot Ready");
}

void loop() {
  int sensorValue = digitalRead(IR_SENSOR);

  if (sensorValue == BLACK_STATE) {
    moveForward();
    Serial.println("Black Detected - Moving");
  } else {
    stopMotors();
    Serial.println("White Detected - Stopped");
  }

  delay(30);
}

void moveForward() {
  digitalWrite(MOTOR_A_IN1, HIGH);
  digitalWrite(MOTOR_A_IN2, LOW);

  digitalWrite(MOTOR_B_IN1, HIGH);
  digitalWrite(MOTOR_B_IN2, LOW);

  analogWrite(MOTOR_A_EN, MOTOR_SPEED);
  analogWrite(MOTOR_B_EN, MOTOR_SPEED);
}

void stopMotors() {
  analogWrite(MOTOR_A_EN, 0);
  analogWrite(MOTOR_B_EN, 0);

  digitalWrite(MOTOR_A_IN1, LOW);
  digitalWrite(MOTOR_A_IN2, LOW);

  digitalWrite(MOTOR_B_IN1, LOW);
  digitalWrite(MOTOR_B_IN2, LOW);
}
