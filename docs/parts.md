# Bill of Materials (Parts List)

Below is the complete list of components required to build the ESP-CAM FPV Car. Component prices vary across markets, so evaluate your local availability and budget before purchasing.

---

## Core Electronics & Actuators

| Qty | Component | Notes & Specifications |
| :--- | :--- | :--- |
| **1x** | **ESP32-CAM with OV2640 Camera** | A wide-angle lens is strongly recommended for a better FPV field of view. |
| **1x** | **TB6612FNG Motor Driver** | Alternatives may be used if they meet voltage/current specs, though they may require code logic changes. |
| **1x** | **6V DC Motor** | A brushless DC motor can be used instead, but requires an ESC/brushless driver and code adjustments. |
| **1x** | **9g SG90 Servo Motor** | Used for steering control. |
| **4x** | **PC817 Optocouplers** | Quantity scales with the number of active GPIO pins used (4 in this build). |
| **1x** | **5V Mini Cooling Fan** *(Optional)* | Standard small PC/electronics fan to keep the ESP-CAM and camera sensor cool during extended runs. |
| **1x** | **Toy Car / RC Chassis** | Base model modified to house the drive motor, steering servo, and electronics. |

---

## Power System & Voltage Regulation

| Qty | Component | Notes & Specifications |
| :--- | :--- | :--- |
| **1x** | **B1205S-2W Isolated DC-DC Converter** | **For ESP-CAM:** Minimum 2W (400mA max), as the ESP draws under 200mA without the onboard flash LED. **Must have galvanic isolation** (input ground separated from output ground)—cheap common-ground regulators will cause severe video/signal issues. |
| **1x** | **B1205S-5W Isolated DC-DC Converter** | **For Servo:** Must handle servo stall current (500mA operating, ~700mA stall) + ~10mA margin (5W / 1000mA minimum). Galvanic isolation is not strictly mandatory here, though **highly recommended** for smoother video and control. *(Note: A non-isolated `MP1584EN` buck converter was used in the prototype due to part availability, but the isolated B1205-5W is strongly preferred.)* |
| **1x** | **Battery Pack (LiPo or Li-Ion)** | Match voltage to your regulators' input range (`9V–18V` for **3S** with B1205, or `4.5V–9V` for **2S**). Choose **1500mAh minimum** capacity and a discharge rating around **30C** (this build uses a **3S 1800mAh 30C LiPo**). |
| **1x** | **Battery Connector** | Match your battery's plug (e.g., **T-Plug / Deans** or **gold-plated Banana connectors**). |
| **1x** | **Power Switch** | Basic SPST ON/OFF toggle or rocker switch for main battery power. |

---

## Passive Components (Capacitors & Resistors)

### Capacitors
* **1x 1000µF Electrolytic Capacitor** — Placed in parallel across the main battery leads.
* **1x 470µF Electrolytic Capacitor** — Placed in parallel across the main battery leads.
* **Multiple 0.1µF (100nF) Ceramic Capacitors** — Placed in parallel across:
  * ESP-CAM power input pins
  * Servo power wires
  * Motor driver power input
  * DC motor terminals (for noise suppression)

### Resistors
* **4x 220Ω Resistors** — Input current-limiting resistors for the optocouplers (1 per GPIO pin used).
* **4x 6.8kΩ Resistors** — Pull-up/pull-down resistors for the optocouplers (1 per GPIO pin used).

---

## Prototyping, Connectors & Hardware

* **1x Prototype Board (Perfboard):** Single-sided board is sufficient (double-sided is optional). *Tip: Test the entire circuit on a breadboard before soldering.*
* **Female Headers:** For mounting the ESP32-CAM and motor driver modules cleanly onto the board (you will need to remove the ESP32-CAM from the board each time to pregram it).
* **Male Headers (3-pin):** For connecting the servo motor's female plug.
* **DIP-4 IC Sockets:** Sockets for the PC817 optocouplers so you don't solder the ICs directly.
* **1x 2-Pin Screw Terminal Block:** For securing the DC motor wires.
* **Hookup Wires:** Solid-core or stranded jumper wires for board routing and peripherals.

---

## Tools & Accessories (Required for Setup)

* **Programming Cable / Adapter:** Micro-USB or USB-C cable (matching your ESP-CAM Adapter/ FTDI programmer board) to upload the firmware.
* **Compatible Battery Charger:** Balance charger suited for your chosen battery chemistry (LiPo or Li-Ion).
* **Work Tools:** A soldering iron, solder, cutters, pliers, tweezers, handy tools and a laptop to program.
