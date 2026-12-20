#ifndef RFID_TOLL_GATE_CONFIG_H
#define RFID_TOLL_GATE_CONFIG_H

#include <Arduino.h>
#include <stddef.h>
#include <stdint.h>

// --- Pin Assignments ---
// MFRC522 SPI pins: SCK=D13, MISO=D12, MOSI=D11 (hardware SPI on Uno/Nano)
constexpr uint8_t RFID_SS_PIN = 10;
constexpr uint8_t RFID_RST_PIN = 9;

// HC-SR04 Ultrasonic Sensor
constexpr uint8_t ULTRASONIC_TRIG_PIN = 6;
constexpr uint8_t ULTRASONIC_ECHO_PIN = 7;

// Servo Barrier Actuator
// Note: A5 doubles as hardware I2C SCL on Arduino Uno/Nano.
// Reassign if adding an I2C LCD or RTC module later.
constexpr uint8_t SERVO_SIG_PIN = A5;

// --- Servo Angles (Degrees) ---
constexpr int CLOSED_GATE_ANGLE = 15;
constexpr int OPENED_GATE_ANGLE = 85;

// --- Ultrasonic & Timing Parameters ---
constexpr float VEHICLE_THRESHOLD_CM = 10.0f;
constexpr unsigned long ULTRASONIC_TIMEOUT_US = 30000UL;   // ~5 m max round-trip
constexpr unsigned long SENSOR_INTERVAL_MS = 100UL;
constexpr unsigned long CARD_COOLDOWN_MS = 1500UL;
constexpr unsigned long CLEAR_DEBOUNCE_MS = 800UL;         // Continuous clear window before closing
constexpr unsigned long GATE_OPEN_TIMEOUT_MS = 10000UL;    // Auto-close if no vehicle passes

// --- Serial Monitor ---
constexpr unsigned long SERIAL_BAUD_RATE = 9600UL;
#define DEBUG_ULTRASONIC 0  // Set to 1 to stream periodic distance readings

// --- Finite State Machine ---
// Defined in header so Arduino IDE's auto-generated prototypes see GateState cleanly.
enum class GateState : uint8_t {
  IDLE,
  GATE_OPEN,
  VEHICLE_PASSING,
};

// --- Access Control Whitelist ---
// Uppercase space-separated hex bytes matching MFRC522 UID length (up to 10 bytes -> 29 chars + NUL)
constexpr size_t UID_BUFFER_LEN = 32;

const char* const AUTHORIZED_UIDS[] = {
    "43 7E 12 28",
    // Add additional authorized card UIDs here:
    // "AA BB CC DD",
};

constexpr size_t AUTHORIZED_UID_COUNT = sizeof(AUTHORIZED_UIDS) / sizeof(AUTHORIZED_UIDS[0]);

#endif  // RFID_TOLL_GATE_CONFIG_H
