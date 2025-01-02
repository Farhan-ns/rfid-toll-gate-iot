#include <Servo.h>
#include <SPI.h>
#include <MFRC522.h>
#include <MFRC522Extended.h>
#include <deprecated.h>
#include <require_cpp11.h>

#define SS_PIN 10
#define RST_PIN 9

const int ULTRASONIC_TRIG_PIN = 6;
const int ULTRASONIC_ECHO_PIN = 7;
const int SERVO_SIG_PIN = A5;
const int CLOSED_GATE_ANGLE = 15;
const int OPENED_GATE_ANGLE = 85;

MFRC522 mfrc522(SS_PIN, RST_PIN);
Servo servo;

float pulseDuration, detectedDistanceInCm;
int servoAngle = CLOSED_GATE_ANGLE;  // Degree
bool isGateOpen, isObjectDetected = false;

void setup() {
  Serial.begin(9600);
  SPI.begin();         // Initiate  SPI Bus
  mfrc522.PCD_Init();  // Initiate MFRC522

  servo.attach(SERVO_SIG_PIN);
  servo.write(CLOSED_GATE_ANGLE);  // Set gate to closed angle

  pinMode(ULTRASONIC_TRIG_PIN, OUTPUT);
  pinMode(ULTRASONIC_ECHO_PIN, INPUT);

  Serial.println("Waiting for Card...");
  Serial.println();
}

void loop() {
  digitalWrite(ULTRASONIC_TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(ULTRASONIC_TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(ULTRASONIC_TRIG_PIN, LOW);

  pulseDuration = pulseIn(ULTRASONIC_ECHO_PIN, HIGH);
  detectedDistanceInCm = (pulseDuration * .0343) / 2;

  // Update object detection state
  if (detectedDistanceInCm < 10) {
    isObjectDetected = true;
  } else if (isObjectDetected) {
    // Object was detected but has now moved out of range
    isObjectDetected = false;

    // Close the gate if it's currently open
    if (isGateOpen) {
      closeGate();
      isGateOpen = false;
    }
  }

  Serial.print("Distance: ");
  Serial.print(detectedDistanceInCm);
  Serial.println(" Cm");
  delay(100);

  // Look for new cards
  if (!checkForNewCard()) {
    return;
  }
  // Select one of the cards
  if (!selectCard()) {
    return;
  }

  // Get UID of detected card
  String uid = getUID();
  Serial.print("UID tag: ");
  Serial.println(uid);

  processCard(uid);
  delay(2000);
}

bool checkForNewCard() {
  if (!mfrc522.PICC_IsNewCardPresent()) {
    return false;
  }

  return true;
}

bool selectCard() {
  if (!mfrc522.PICC_ReadCardSerial()) {
    return false;
  }

  return true;
}

String getUID() {
  String content = "";
  byte letter;

  for (byte i = 0; i < mfrc522.uid.size; i++) {
    // Serial.print(mfrc522.uid.uidByte[i] < 0x10 ? " 0" : " ");
    // Serial.print(mfrc522.uid.uidByte[i], HEX);
    content.concat(String(mfrc522.uid.uidByte[i] < 0x10 ? " 0" : " "));
    content.concat(String(mfrc522.uid.uidByte[i], HEX));
  }

  content.toUpperCase();
  return content;
}

void processCard(String uid) {
  Serial.print("Message: ");

  if (uid.substring(1) == "43 7E 12 28") {
    Serial.println("Authorized access");
    Serial.println();
    grantAccess();
  } else {
    Serial.println("Access denied");
    Serial.println();
    denyAccess();
  }
}

void grantAccess() {
  isGateOpen = true;
  servo.write(OPENED_GATE_ANGLE);

  // for (int currentAngle = servoAngle; currentAngle < 90; currentAngle++) {
  //   servo.write(currentAngle);
  //   Serial.print("Opening gate (to 180°). Current degree: ");
  //   Serial.print(currentAngle);
  //   Serial.println("°");
  //   servoAngle = currentAngle;
  //   delay(10);
  // }
}

void denyAccess() {
  closeGate();

  // for (int currentAngle = servoAngle; currentAngle > 0; currentAngle--) {
  //   servo.write(currentAngle);
  //   Serial.print("Closing gate (to 90°). Current degree: ");
  //   Serial.print(currentAngle);
  //   Serial.println("°");
  //   delay(10);
  // }
}

void closeGate() {
  servo.write(CLOSED_GATE_ANGLE);
}

// void measureObjectDistance() {
//   // send 10 microsecond pulse
//   digitalWrite(ULTRASONIC_TRIG_PIN, LOW);
//   delayMicroseconds(2);
//   digitalWrite(ULTRASONIC_TRIG_PIN, HIGH);
//   delayMicroseconds(10);
//   digitalWrite(ULTRASONIC_TRIG_PIN, LOW);

//   pulseDuration = pulseIn(ULTRASONIC_ECHO_PIN, HIGH);

//   detectedDistanceInCm = (pulseDuration * .0343) / 2;

//   return detectedDistanceInCm;
// }