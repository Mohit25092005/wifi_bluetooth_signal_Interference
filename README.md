# SignalX: ESP32 Dual-Band 2.4 GHz RF Research Platform

**SignalX** is a high-performance, pure-hardware RF interference engine built on the ESP32-S3 (or standard ESP32) architecture. It utilizes two independent nRF24L01+ transceivers connected to separate SPI buses (VSPI/HSPI) to generate dense, multi-channel noise across the 2.4 GHz ISM band.

This project is designed for **RF spectrum analysis, signal integrity testing, and educational research** into how wireless protocols (Wi-Fi, Bluetooth, BLE, and RC links) behave under high-interference conditions.

> **⚠️ Legal & Safety Notice**
> Running this firmware will disrupt all 2.4 GHz wireless devices within line-of-sight range. 
> - **Do not use** this in a production environment or on live public networks.
> - **Operate** this board inside a shielded enclosure (Faraday box) or an RF-isolated lab environment.
> - Unauthorized jamming of live spectrum is illegal in many jurisdictions (e.g., under the Wireless Telegraphy Act in India or FCC regulations in the US). Use this for controlled laboratory experiments only.

---

## 🌟 Key Features

*   **Dual Independent Radios:** Two nRF24L01+ modules operating simultaneously on separate SPI buses (VSPI and HSPI) for doubled RF energy output.
*   **Core-Pinned Architecture:** Uses FreeRTOS to pin one radio task to Core 0 and the other to Core 1, ensuring zero cache-coherency issues and maximum SPI throughput.
*   **Continuous Carrier Mode:** A "Lock" mode that concentrates 100% of the RF energy on a single fixed channel, creating a massive localized interference spike.
*   **Protocol-Specific Profiles:** Pre-configured channel lists for Wi-Fi (1/6/11), Bluetooth Classic (FHSS), BLE Advertising (37/38/39), and RC/Drone links.
*   **Robust Error Handling:** Includes `FAILURE_HANDLING` to prevent watchdog resets if a radio chip is missing or disconnected.
*   **Interactive Serial UI:** Real-time mode switching via the Serial Monitor without resetting the board.

---

## 🛠️ Hardware Architecture

The system uses the ESP32's dual SPI controller capabilities to drive two separate nRF24L01+ modules.

| Component | VSPI Bus (Radio 1) | HSPI Bus (Radio 2) |
| :--- | :--- | :--- |
| **SCK** | GPIO 18 | GPIO 14 |
| **MISO** | GPIO 19 | GPIO 12 |
| **MOSI** | GPIO 23 | GPIO 13 |
| **CSN** | GPIO 5 | GPIO 15 |
| **CE** | GPIO 4 | GPIO 27 |
| **IRQ** | Not Connected | Not Connected |
| **VCC** | 3.3V (External Regulator) | 3.3V (External Regulator) |
| **GND** | GND | GND |

> **💡 Power Tip:** The nRF24L01+ draws significant current during transmission (up to 150mA each at max power). Do **not** power these from the ESP32's 3.3V pin. Use a dedicated 3.3V LDO regulator with at least 1A capacity, and connect a 100µF capacitor across the VCC/GND of each nRF24 module to prevent voltage droop.

---

## 📚 Software Dependencies

*   **Arduino Core for ESP32:** v2.0+ or v3.0+
*   **RF24 Library:** By **TMRh20** (Available in Arduino Library Manager)

> **Note:** The `RF24` library must be compiled with `FAILURE_HANDLING` defined to ensure safe operation if a radio is not detected. This is handled automatically in the code.

---

## 🚀 Getting Started

### 1. Wiring
Connect the nRF24L01+ modules to the ESP32 according to the table above. Ensure all grounds are connected to a common ground plane.

### 2. Upload
Open the `sketch.ino` file in Arduino IDE and upload to your ESP32.

### 3. Serial Monitor
Open the Serial Monitor at **115200 baud**. You will see a diagnostic message confirming if both chips are detected.

---

## 🎛️ Control Interface (Serial Commands)

You can control the interference engine in real-time by typing single-character commands into the Serial Monitor.

| Command | Description |
| :--- | :--- |
| `r` | **Random Bluetooth Hopping:** Sweeps the classic Bluetooth band (0-78) with a randomized order. |
| `w` | **Wi-Fi Profile:** Targets Wi-Fi channels 1, 6, and 11 (±10 MHz each). |
| `b` | **BLE Advertising:** Targets the three primary BLE advertising channels (37, 38, 39). |
| `c` | **RC / Drone:** Broad sweep of the 0-83 band, common for hobbyist RC links. |
| `f` | **Full Spectrum:** Sweeps the entire 0-125 nRF24 channel range. |
| `x` | **Stop:** Powers down the radios and enters idle mode. |
| `l<ch>` | **Lock Mode:** Concentrates all power on a single channel. Example: `l62` locks to nRF24 channel 62 (2462 MHz, Wi-Fi Ch 11). |
| `?` | **Help:** Displays this command list. |

### Example Session
=== SignalX — commands === r : Random Bluetooth hopping w : Wi-Fi channels 1/6/11 ...

w Mode set to: w l62 Locked continuous carrier on nRF24 channel 62 x Mode set to: x

Download
Copy code

---

## ⚙️ Technical Implementation Details

### Dual SPI Bus Strategy
The standard `RF24` library typically binds to the default `SPI` object. To support two independent radios, this project utilizes `SPIClass` instances:
``cpp
static SPIClass vspi(VSPI);
static SPIClass hspi(HSPI);
These instances are passed directly to radio.begin(spiBus), allowing the library to manage transactions on the correct physical bus.

FreeRTOS Core Pinning
To prevent the "cache coherency" issues common in ESP32 multi-core programming, the radio tasks are explicitly pinned:

Radio 1 Task: Pinned to Core 0.
Radio 2 Task: Pinned to Core 1.
Main Loop (Serial UI): Runs on the active core (typically Core 0 by default, but can be moved).
Jamming Strategy
No-Ack Mode: setAutoAck(false) and write(..., true) are used to prevent the radio from waiting for acknowledgments, maximizing transmission rate.
FIFO Management: The code yields (vTaskDelay(1)) after every transmission to allow the nRF24L01+ TX FIFO (4 packets) to drain, preventing the radio from entering a MAX_RT (Max Retries) error state.
Continuous Carrier: For maximum localized interference, startConstCarrier() is used. This bypasses the packet protocol entirely and transmits a raw RF wave, which is highly effective at desensitizing receivers on that specific frequency.
🧪 Testing & Verification
To verify the effectiveness of SignalX:

Wi-Fi Analyzer: Use a smartphone app (like NetSpot or WiFi Analyzer) to observe RSSI drops and packet loss spikes when activating the w profile.
Bluetooth Pairing: Attempt to pair a Bluetooth device. You should see increased latency or failed pairings during r or b modes.
RC Link: If you have an RC transmitter, observe control lag or loss of connection during c mode.
Spectrum Analyzer: For the most accurate visualization, connect the ESP32's antenna output to a spectrum analyzer or use a second SDR (like an RTL-SDR) to observe the noise floor rising across the 2.4 GHz band.
