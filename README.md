<div align="center">

<img src="assets/banner.svg" alt="Smart Water Motor Automation by Team Nexus Squad" width="100%">

<br>

![ESP32](https://img.shields.io/badge/Board-ESP32_DevKit_V1-E7352C?style=for-the-badge&logo=espressif&logoColor=white)
![Arduino](https://img.shields.io/badge/Firmware-Arduino_C%2B%2B-00979D?style=for-the-badge&logo=arduino&logoColor=white)
![ESP-NOW](https://img.shields.io/badge/Link-ESP--NOW-0EA5E9?style=for-the-badge)
![Status](https://img.shields.io/badge/Status-Hackathon_prototype-F59E0B?style=for-the-badge)

**An automatic pump controller for overhead tanks, using two ESP32 boards that talk directly to each other.**

[Overview](#-overview) · [How it works](#-how-it-works) · [Safety logic](#%EF%B8%8F-pump-logic) · [Build it](#-build-it) · [Report](docs/Project_Report.pdf) · [Team](#-team)

</div>

---

## 💧 Overview

Water motors are usually switched by hand. Forget once, and the tank overflows, wasting water and electricity. Our system watches the tank and switches the pump for you.

| 📡 No router | 🔌 No long sensor cable | 🛡️ Fail-safes | 📱 Phone status |
|:---:|:---:|:---:|:---:|
| Boards link over ESP-NOW | The tank reports wirelessly | Signal loss, sensor fault, run limit | Live updates over Bluetooth |

Built at **FUSION 2026**, a 24-hour hardware hackathon at KPR Institute of Engineering and Technology, Coimbatore (4–5 December 2026), under Theme 9: Smart Home and Consumer Electronics.

## 🧭 How it works

<img src="assets/system.svg" alt="System illustration from tank to pump" width="100%">

```mermaid
sequenceDiagram
    participant T as 🛢️ Tank ESP32
    participant R as ⚙️ Pump ESP32
    participant P as 🚰 Pump
    participant M as 📱 Phone
    T->>R: Float states (ESP-NOW, every 1 s)
    R->>P: ON when the tank is empty
    R-->>M: Level and pump status
    T->>R: Top float lifted
    R->>P: OFF
    R-->>M: Tank FULL
```

The 1 s interval is set in the reference transmitter.

## ⚙️ Pump logic

The gap between *start* (empty) and *stop* (full) is called **hysteresis**. It stops the pump from rapidly switching on and off.

```mermaid
stateDiagram-v2
    direction LR
    [*] --> OFF
    OFF --> ON: All floats down
    ON --> OFF: Tank full
    ON --> OFF: Sensor fault
    ON --> OFF: No signal for 5 s
    ON --> LOCKED: Ran for 2 minutes
    LOCKED --> [*]: Restart receiver
```

| Tank condition | Low | Medium | High | Pump |
|---|:---:|:---:|:---:|---|
| 🔴 Empty | ⬇️ | ⬇️ | ⬇️ | **Starts** |
| 🟡 Low | ⬆️ | ⬇️ | ⬇️ | Keeps current state |
| 🔵 Medium | ⬆️ | ⬆️ | ⬇️ | Keeps current state |
| 🟢 Full | ⬆️ | ⬆️ | ⬆️ | **Stops** |
| ⚠️ Impossible reading | ⬇️ | any | ⬆️ | **Stops** (sensor fault) |

⬆️ float lifted by water · ⬇️ float down

> [!NOTE]
> After the 2-minute limit, the pump stays off until the receiver is restarted. After a signal loss, it can start again once the link returns and the tank reads empty.

## 🔧 Build it

### Parts

| Qty | Part | Job |
|:---:|---|---|
| 2 | ESP32 DevKit V1 | Tank unit and pump unit |
| 3 | ZP4510 float switch | Low, medium and high levels |
| 1 | 5 V single-channel relay module | Switches the pump |
| 1 | 2N2222A transistor + 1 kΩ resistor | Drives the relay input |
| 1 | 1N4007 diode | Flyback protection across the pump |
| 1 | Mini submersible DC pump, tubing, supply | Load |
| 1 set | Breadboard, jumper wires, two bottles | Prototype rig |

### Pump unit wiring

<img src="assets/wiring.svg" alt="Receiver wiring diagram" width="100%">

### Tank unit wiring

Each float connects between its pin and **GND**. Mount it so the contact is **closed when dry** and opens when water lifts it.

| Float | ESP32 pin |
|---|:---:|
| Low | GPIO 32 |
| Medium | GPIO 33 |
| High | GPIO 25 |

A broken float wire reads as "water present", so it cannot by itself make the pump start.

### Flash the boards

1. Install the Arduino IDE and the **esp32 by Espressif** board package (3.x). Select **ESP32 Dev Module**.
2. Upload `receiver.ino` and note the MAC address in the Serial Monitor (115200 baud). If the sketch is too large, choose the **Huge APP** partition scheme.
3. In `transmitter.ino`, set `receiverMAC`, then upload. Note this board's MAC address (the upload log shows it).
4. In `receiver.ino`, set `transmitterMAC` to that address and upload again.
5. On an Android phone, pair with `Smart_Water_Tank` and open *Serial Bluetooth Terminal*.

## 📂 Repository

```text
smart-water-tank-esp-now/
├── 📄 README.md
├── 🎨 assets/          diagrams used in this page
├── 📘 docs/
│   └── Project_Report.pdf
└── 💻 firmware/
    ├── receiver/       pump unit (written during the hackathon)
    └── transmitter/    tank unit (reference version, untested)
```

Code: [`receiver.ino`](firmware/receiver/receiver.ino) · [`transmitter.ino`](firmware/transmitter/transmitter.ino)

> [!IMPORTANT]
> `transmitter.ino` was written after the hackathon to match the receiver. It is not the demo sketch and has not been tested on hardware.

## 📘 Report vs. code

The [project report](docs/Project_Report.pdf) describes a design that differs from the receiver code here. To build from this repository, follow this page.

| | Report | This code |
|---|---|---|
| Float inputs | 2 | 3 |
| Status display | OLED and buzzer | Bluetooth and onboard LED |
| Relay control pin | GPIO 26 | GPIO 23 |
| Signal timeout | 6 s | 5 s |

## 🚀 Future scope

- [ ] Ultrasonic sensor for continuous water level
- [ ] Solar-powered tank unit with deep sleep
- [ ] Dry-run and overcurrent protection
- [ ] ESP-NOW encryption
- [ ] Custom PCB

## 👥 Team

<div align="center">

**Team Nexus Squad**

| Joffin Ranjith A G | Dhinakar S | Abiram S | Gowtham S | Roheeth Bhalaji S A |
|:---:|:---:|:---:|:---:|:---:|
| IT | ECE | ECE | CSE | CSE |

</div>

> [!WARNING]
> This prototype switches a low-voltage DC pump only. Do not connect a mains motor to it. A 230 V pump needs a suitably rated contactor and protection, installed by a qualified electrician.

<div align="center">

💧 *Save water, one automatic shut-off at a time.* 💧

</div>
