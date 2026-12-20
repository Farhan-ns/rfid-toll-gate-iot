/*
 * RFID Toll Gate Controller — Semester Pendek IoT
 * Non-blocking finite state machine (FSM) for an Arduino Uno/Nano toll barrier:
 *   - MFRC522 RFID reader (SPI) for UID whitelist access control
 *   - HC-SR04 ultrasonic sensor with timeout guard and clearance debounce
 *   - Servo actuator with safety auto-close timeout if no vehicle passes
 */

#include <SPI.h>
#include <MFRC522.h>
#include <Servo.h>
#include <stdio.h>
#include <string.h>

#include "config.h"

MFRC522 mfrc522(RFID_SS_PIN, RFID_RST_PIN);
Servo gateServo;

GateState gateState = GateState::IDLE;
unsigned long lastSensorMs = 0UL;
unsigned long lastCardScanMs = 0UL;
unsigned long gateOpenedMs = 0UL;
unsigned long clearSinceMs = 0UL;

const char* stateName(GateState state) {
  switch (state) {
    case GateState::IDLE:
      return "IDLE";
    case GateState::GATE_OPEN:
      return "GATE_OPEN";
    case GateState::VEHICLE_PASSING:
      return "VEHICLE_PASSING";
  }
  return "UNKNOWN";
}

void transitionTo(GateState nextState, const char* reason) {
  if (gateState == nextState) {
    return;
  }

  Serial.print(F("[STATE] "));
  Serial.print(stateName(gateState));
  Serial.print(F(" -> "));
  Serial.print(stateName(nextState));
  if (reason != nullptr) {
    Serial.print(F(" ("));
    Serial.print(reason);
    Serial.print(')');
  }
  Serial.println();

  gateState = nextState;
}

void openGate() {
  gateServo.write(OPENED_GATE_ANGLE);
}

void closeGate() {
  gateServo.write(CLOSED_GATE_ANGLE);
}

// Returns distance in cm, or -1.0f if no echo returned before timeout.
float measureDistanceCm() {
  digitalWrite(ULTRASONIC_TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(ULTRASONIC_TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(ULTRASONIC_TRIG_PIN, LOW);

  const unsigned long pulseDuration = pulseIn(ULTRASONIC_ECHO_PIN, HIGH, ULTRASONIC_TIMEOUT_US);
  if (pulseDuration == 0UL) {
    return -1.0f;
  }

  return (static_cast<float>(pulseDuration) * 0.0343f) / 2.0f;
}

bool isVehicleDetected(float distanceCm) {
  return distanceCm > 0.0f && distanceCm < VEHICLE_THRESHOLD_CM;
}

// Reads a newly presented RFID card UID into a stack buffer (no heap String churn).
bool readCardUid(char* outBuf, size_t bufLen) {
  if (bufLen == 0) {
    return false;
  }

  if (!mfrc522.PICC_IsNewCardPresent() || !mfrc522.PICC_ReadCardSerial()) {
    return false;
  }

  size_t offset = 0;
  outBuf[0] = '\0';

  for (byte i = 0; i < mfrc522.uid.size; i++) {
    const int written = snprintf(
        outBuf + offset,
        bufLen - offset,
        (i == 0) ? "%02X" : " %02X",
        static_cast<unsigned int>(mfrc522.uid.uidByte[i]));

    if (written < 0 || static_cast<size_t>(written) >= (bufLen - offset)) {
      break;
    }
    offset += static_cast<size_t>(written);
  }

  // Properly close the active card session so holding a tag doesn't re-trigger reads.
  mfrc522.PICC_HaltA();
  mfrc522.PCD_StopCrypto1();
  return offset > 0;
}

bool isAuthorizedUid(const char* uid) {
  for (size_t i = 0; i < AUTHORIZED_UID_COUNT; i++) {
    if (strcmp(uid, AUTHORIZED_UIDS[i]) == 0) {
      return true;
    }
  }
  return false;
}

void logUltrasonic(float distanceCm) {
#if DEBUG_ULTRASONIC
  Serial.print(F("[US] "));
  if (distanceCm < 0.0f) {
    Serial.println(F("no echo (clear)"));
  } else {
    Serial.print(distanceCm, 1);
    Serial.println(F(" cm"));
  }
#else
  (void)distanceCm;
#endif
}

void handleIdleState(unsigned long now) {
  if ((now - lastCardScanMs) < CARD_COOLDOWN_MS) {
    return;
  }

  char uid[UID_BUFFER_LEN];
  if (!readCardUid(uid, sizeof(uid))) {
    return;
  }

  lastCardScanMs = now;
  Serial.print(F("[RFID] UID: "));
  Serial.println(uid);

  if (isAuthorizedUid(uid)) {
    Serial.println(F("[ACCESS] Authorized — opening gate"));
    openGate();
    gateOpenedMs = now;
    clearSinceMs = 0UL;
    lastSensorMs = now;
    transitionTo(GateState::GATE_OPEN, "authorized UID");
  } else {
    Serial.println(F("[ACCESS] Denied — keeping gate closed"));
  }
}

void handleGateOpenState(unsigned long now) {
  if ((now - lastSensorMs) >= SENSOR_INTERVAL_MS) {
    lastSensorMs = now;
    const float distanceCm = measureDistanceCm();
    logUltrasonic(distanceCm);

    if (isVehicleDetected(distanceCm)) {
      clearSinceMs = 0UL;
      transitionTo(GateState::VEHICLE_PASSING, "vehicle detected");
      return;
    }
  }

  if ((now - gateOpenedMs) >= GATE_OPEN_TIMEOUT_MS) {
    closeGate();
    clearSinceMs = 0UL;
    lastCardScanMs = now;
    transitionTo(GateState::IDLE, "open timeout — no vehicle passed");
  }
}

void handleVehiclePassingState(unsigned long now) {
  if ((now - lastSensorMs) < SENSOR_INTERVAL_MS) {
    return;
  }

  lastSensorMs = now;
  const float distanceCm = measureDistanceCm();
  logUltrasonic(distanceCm);

  if (isVehicleDetected(distanceCm)) {
    clearSinceMs = 0UL;
    return;
  }

  if (clearSinceMs == 0UL) {
    clearSinceMs = now;
    return;
  }

  if ((now - clearSinceMs) >= CLEAR_DEBOUNCE_MS) {
    closeGate();
    clearSinceMs = 0UL;
    lastCardScanMs = now;
    transitionTo(GateState::IDLE, "vehicle cleared");
  }
}

void setup() {
  Serial.begin(SERIAL_BAUD_RATE);
  SPI.begin();
  mfrc522.PCD_Init();

  gateServo.attach(SERVO_SIG_PIN);
  closeGate();

  pinMode(ULTRASONIC_TRIG_PIN, OUTPUT);
  digitalWrite(ULTRASONIC_TRIG_PIN, LOW);
  pinMode(ULTRASONIC_ECHO_PIN, INPUT);

  Serial.println(F("=== RFID Toll Gate Ready ==="));
  Serial.println(F("[STATE] IDLE — waiting for card"));
}

void loop() {
  const unsigned long now = millis();

  switch (gateState) {
    case GateState::IDLE:
      handleIdleState(now);
      break;
    case GateState::GATE_OPEN:
      handleGateOpenState(now);
      break;
    case GateState::VEHICLE_PASSING:
      handleVehiclePassingState(now);
      break;
  }
}
