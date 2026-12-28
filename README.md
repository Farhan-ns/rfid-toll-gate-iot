# RFID Toll Gate Controller — Arduino Prototype

Embedded C++ toll barrier prototype built for the **Semester Pendek IoT** coursework at **STMIK "AMIKBANDUNG"**.

This offline Arduino controller reads **13.56 MHz RFID tags (MFRC522)** against an authorized UID whitelist, opens a **servo barrier**, detects a passing vehicle with an **HC-SR04 ultrasonic sensor**, and automatically closes the gate once the lane clears.

> **Scope note:** This prototype runs standalone on an ATmega328P microcontroller with no cloud/Wi-Fi telemetry. Firmware was refactored from the original coursework sketch into a non-blocking finite state machine with sensor edge-case guards.

---

## Digital 3D Prototype Reconstruction

> **Note:** Since the original coursework build wasn't photographed, this stylized studio miniature is a parametric **digital 3D reconstruction** built with [Sculta](https://github.com/wrong-nebula/sculta) (`v0.5.1`) matching the tabletop cardboard prototype — booth, separator island, HC-SR04, and SG90 on the **left side of approach**, with **both the MFRC522 and Arduino Uno mounted vertically inside the cardboard booth** (reader behind the exterior tap zone, mini breadboard on the booth floor, jumper wires exiting through a lower side notch) and a toy car passing through the lane.

| `IDLE` — Card Tap (Closed Barrier) | `VEHICLE_PASSING` — Sensor Clear (Open Barrier) |
| :---: | :---: |
| <img src="./assets/prototype-closed.png" alt="3D reconstruction of the RFID toll gate prototype in IDLE state with barrier closed and RFID card tapping the exterior tap zone in front of the internal MFRC522 reader" width="420"> | <img src="./assets/prototype-open.png" alt="3D reconstruction of the RFID toll gate prototype in VEHICLE_PASSING state with barrier raised and toy car passing HC-SR04 sensor" width="420"> |
| Servo at `CLOSED_GATE_ANGLE = 15°` (level arm across lane), RFID card tapped against exterior booth wall. | Servo at `OPENED_GATE_ANGLE = 85°` (`+70°` sweep), vehicle passing in front of HC-SR04. |

<details>
<summary><strong>Interior cutaway &amp; 4-view orthographic sheet</strong> (shows internal MFRC522 &amp; Arduino Uno mounting)</summary>

<p align="center">
  <img src="./assets/prototype-cutaway-back.png" alt="Rear cutaway view showing the blue MFRC522 PCB glued vertically inside the booth front wall and the Arduino Uno mounted vertically on the inner right wall, with jumper wires exiting through the side notch to the SG90 and HC-SR04" width="520">
</p>
<p align="center">
  <img src="./assets/prototype-cutaway-quad.png" alt="4-view orthographic and isometric sheet (front, right, top, ISO) of the RFID toll gate prototype" width="680">
</p>

</details>

- **Interactive 3D exports:** [`assets/prototype-closed.glb`](./assets/prototype-closed.glb) (~533 KB) · [`assets/prototype-open.glb`](./assets/prototype-open.glb) (~523 KB)
- **Source & rebuild:** [`scene/toll_gate.sculta`](./scene/toll_gate.sculta) · `./scene/build.ps1` (`sculta eval --strict --critique --profile visual --scene`)

---

## Hardware Wiring Schematic

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="./assets/wiring-diagram-dark.svg">
  <source media="(prefers-color-scheme: light)" srcset="./assets/wiring-diagram-light.svg">
  <img alt="Arduino Uno/Nano wiring schematic connecting MFRC522 RFID reader, HC-SR04 ultrasonic sensor, and SG90 servo" src="./assets/wiring-diagram-dark.svg" width="840">
</picture>

> **Important:** Power the **MFRC522** strictly from **3.3V** (connecting VCC to 5V can damage the module). Note that **`A5`** doubles as hardware **I2C `SCL`** on Arduino Uno/Nano — reassign `SERVO_SIG_PIN` in `config.h` if adding an I2C LCD or RTC later.

---

## Bill of Materials

| Qty | Component | Notes |
| :---: | :--- | :--- |
| 1 | Arduino Uno or Nano (ATmega328P) | 5V logic, hardware SPI on `D11–D13` |
| 1 | MFRC522 RFID Reader + 13.56 MHz tag/card | **3.3V power only** |
| 1 | HC-SR04 Ultrasonic Distance Sensor | 5V logic, `TRIG` / `ECHO` |
| 1 | SG90 (or compatible) Micro Servo | Barrier arm (`15°` closed / `85°` open) |
| — | Jumper wires & breadboard | Common `GND` across all modules |

---

## Pinout Mapping

| Module | Module Pin | Arduino Pin | Purpose |
| :--- | :--- | :--- | :--- |
| **MFRC522** | `SDA (SS)` | `D10` | SPI chip select (`RFID_SS_PIN`) |
| **MFRC522** | `SCK` | `D13` | Hardware SPI clock |
| **MFRC522** | `MOSI` | `D11` | Hardware SPI master out |
| **MFRC522** | `MISO` | `D12` | Hardware SPI master in |
| **MFRC522** | `RST` | `D9` | Reader reset (`RFID_RST_PIN`) |
| **MFRC522** | `3.3V` | `3.3V` | Power (**do not use 5V**) |
| **MFRC522** | `GND` | `GND` | Ground |
| **HC-SR04** | `TRIG` | `D6` | Ultrasonic trigger pulse (`ULTRASONIC_TRIG_PIN`) |
| **HC-SR04** | `ECHO` | `D7` | Echo pulse return (`ULTRASONIC_ECHO_PIN`) |
| **HC-SR04** | `VCC` / `GND` | `5V` / `GND` | Power & ground |
| **Servo** | `SIG` | `A5` | Control signal (`SERVO_SIG_PIN`, PWM via `Servo.h`) |
| **Servo** | `VCC` / `GND` | `5V` / `GND` | Power & ground |

---

## Gate State Machine

```mermaid
stateDiagram-v2
    [*] --> IDLE
    IDLE --> GATE_OPEN : Authorized UID scanned\n(open servo to 85°)
    IDLE --> IDLE : Denied UID\n(log & stay closed)
    GATE_OPEN --> VEHICLE_PASSING : HC-SR04 < 10 cm\n(vehicle enters lane)
    GATE_OPEN --> IDLE : 10 s timeout\n(no vehicle passed -> close to 15°)
    VEHICLE_PASSING --> VEHICLE_PASSING : HC-SR04 < 10 cm\n(reset clear timer)
    VEHICLE_PASSING --> IDLE : Clear >= 800 ms\n(vehicle exited -> close to 15°)
```

---

## Firmware Engineering Highlights

- **Non-blocking `millis()` FSM (`GateState`):** Replaces `delay(2000)` / `delay(100)` pauses so the ultrasonic sensor starts monitoring the lane the instant the barrier opens.
- **Zero-echo `pulseIn()` guard:** Adds a `30000 µs` (~5 m) timeout and returns `-1.0f` when no echo returns, preventing `0 cm < 10 cm` false positives from slamming the gate shut.
- **Clearance debounce & safety timeout:** Requires `800 ms` of continuous clear readings before closing mid-pass, and auto-closes after `10 s` if an authorized card is tapped without a vehicle entering.
- **Zero heap fragmentation:** Reads RFID UIDs into a stack-allocated `char[32]` buffer via `snprintf` instead of concatenating Arduino `String` objects on 2 KB SRAM.
- **Proper MFRC522 session teardown:** Calls `PICC_HaltA()` and `PCD_StopCrypto1()` after each scan so holding a card near the reader doesn't repeatedly re-trigger.
- **Centralized configuration (`config.h`):** Single header for pins, servo angles, thresholds, timeouts, opt-in `DEBUG_ULTRASONIC` logging, and the `AUTHORIZED_UIDS[]` whitelist. `GateState` lives in `config.h` so Arduino IDE's auto-generated prototypes compile cleanly on both 1.8.x and 2.x.

---

## Getting Started (Arduino IDE)

1. Install required libraries via **Sketch → Include Library → Manage Libraries**:
   - **`MFRC522`** by GithubCommunity
   - **`Servo`** (bundled with Arduino IDE)
2. Open `RFID_Toll_Gate_SP_IoT.ino` (make sure `config.h` sits in the same folder).
3. Select your board (**Arduino Uno** or **Arduino Nano**) and COM port, then upload.
4. Open **Serial Monitor** at **`9600` baud** to view state transitions and scan new card UIDs.
5. Add authorized UID strings to `AUTHORIZED_UIDS[]` in `config.h` and re-upload.

### Sample Serial Monitor Output

```text
=== RFID Toll Gate Ready ===
[STATE] IDLE — waiting for card
[RFID] UID: 43 7E 12 28
[ACCESS] Authorized — opening gate
[STATE] IDLE -> GATE_OPEN (authorized UID)
[STATE] GATE_OPEN -> VEHICLE_PASSING (vehicle detected)
[STATE] VEHICLE_PASSING -> IDLE (vehicle cleared)
```

---

## Planned Additions

- Optional I2C LCD status readout and buzzer feedback (moving `SERVO_SIG_PIN` off `A5`).
- Interactive browser 3D viewer embed for the portfolio case study using the exported `.glb` models.

---

## License

Released under the [MIT License](./LICENSE).
