## Wiring & Hardware Assembly Guide

Follow these steps sequentially, wiring one module or subsystem at a time. 

> **⚠️ CRITICAL ISOLATION WARNING:** 
> This circuit uses **two separate ground domains** to protect the ESP32-CAM from motor voltage spikes and brownouts:
> 1. **Isolated Logic Ground (`ESP_GND`):** Supplied exclusively by the B1205 isolated DC-DC converter.
> 2. **Power / Motor Ground (`PWR_GND`):** Shared by the Battery (`B-`), the MP1584EN buck converter, the servo, the cooling fan, and the TB6612FNG motor driver.
> 
> **Do NOT connect `ESP_GND` and `PWR_GND` together.** The PC817 optocouplers bridge the signals between these two domains optically without an electrical connection.

---

### 1. Main Battery Input & Filtering
* **Bulk Decoupling:** Connect a **1000µF electrolytic capacitor** and a **470µF electrolytic capacitor** in parallel across the main battery terminals (`B+` and `B-`). *(Observe polarity: stripe/negative lead to `B-`).*

---

### 2. Isolated Power Supply & ESP32-CAM
*Note: Whether you are using the **B1205-2W** or the **B1205-5W** isolated DC-DC converter, the pinout configuration remains the same (double-check your specific module's silkscreen for pin orientation).*

* **Input Side:**
  * Battery `B+` $\rightarrow$ `Vin` on the B1205
  * Battery `B-` $\rightarrow$ `GNDin` on the B1205
* **Output Side & Filtering:**
  * Place a **0.1µF ceramic capacitor** in parallel across `Vout` and `GNDout` of the B1205.
  * B1205 `Vout` $\rightarrow$ `5V` pin on the **ESP32-CAM**
  * B1205 `GNDout` $\rightarrow$ `GND` pin on the **ESP32-CAM** *(This establishes `ESP_GND`)*

---

### 3. Optocoupler Input Side (ESP32-CAM Domain)
Each control signal passes through a **220Ω current-limiting resistor** into the LED side (Pins 1 & 2) of a PC817 optocoupler.

* **Optocoupler 1 (Steering Servo):**
  * ESP32-CAM `GPIO 12` $\rightarrow$ `220Ω Resistor` $\rightarrow$ Optocoupler 1 `Pin 1`
  * Optocoupler 1 `Pin 2` $\rightarrow$ `ESP_GND`
* **Optocoupler 2 (Motor PWM Speed):**
  * ESP32-CAM `GPIO 13` $\rightarrow$ `220Ω Resistor` $\rightarrow$ Optocoupler 2 `Pin 1`
  * Optocoupler 2 `Pin 2` $\rightarrow$ `ESP_GND`
* **Optocoupler 3 (Motor Direction A1):**
  * ESP32-CAM `GPIO 14` $\rightarrow$ `220Ω Resistor` $\rightarrow$ Optocoupler 3 `Pin 1`
  * Optocoupler 3 `Pin 2` $\rightarrow$ `ESP_GND`
* **Optocoupler 4 (Motor Direction A2):**
  * ESP32-CAM `GPIO 15` $\rightarrow$ `220Ω Resistor` $\rightarrow$ Optocoupler 4 `Pin 1`
  * Optocoupler 4 `Pin 2` $\rightarrow$ `ESP_GND`

---

### 4. Actuator Power Supply (MP1584EN Buck Converter)
* **Pre-Adjustment:** Before connecting any components to the output, connect `B+` and `B-` to the input, turn the onboard potentiometer, and verify with a multimeter that `Vout` is set to **5.0V**.
* **Connections:**
  * Battery `B+` $\rightarrow$ `Vin` on the MP1584EN
  * Battery `B-` $\rightarrow$ `GNDin` on the MP1584EN
  * Place a **100µF electrolytic capacitor** in parallel across `Vout` and `GNDout` of the MP1584EN.
  * **Cooling Fan:** Connect the fan's positive (`+`) and negative (`-`) leads to `Vout` and `GNDout` of the MP1584EN, respectively.

---

### 5. Optocoupler Output Side (Actuator Domain)
This stage configures the phototransistor side (Pins 3 & 4) of the optocouplers with **6.8kΩ pull-up resistors** to translate the signals into the 5V actuator domain.

* **Common Ground:** Connect `Pin 3` of **Optocouplers 1, 2, 3, and 4** to `GNDout` of the MP1584EN.
* **Pull-Up Resistors:**
  * Optocoupler 1 `Pin 4` $\rightarrow$ `6.8kΩ Resistor` $\rightarrow$ MP1584EN `Vout`
  * Optocoupler 2 `Pin 4` $\rightarrow$ `6.8kΩ Resistor` $\rightarrow$ MP1584EN `Vout`
  * Optocoupler 3 `Pin 4` $\rightarrow$ `6.8kΩ Resistor` $\rightarrow$ MP1584EN `Vout`
  * Optocoupler 4 `Pin 4` $\rightarrow$ `6.8kΩ Resistor` $\rightarrow$ MP1584EN `Vout`

---

### 6. Steering Servo Connections
* **Signal:** Optocoupler 1 `Pin 4` $\rightarrow$ Servo `Signal` wire (typically yellow/orange/white)
* **Power:** Servo `+` (red) $\rightarrow$ MP1584EN `Vout`
* **Ground:** Servo `-` (brown/black) $\rightarrow$ MP1584EN `GNDout`
* **Filtering:** Place a **0.1µF ceramic capacitor** in parallel across the Servo `+` and `-` power leads close to the connector.

---

### 7. TB6612FNG Motor Driver & Drive Motor
* **Motor Power (`VM`):**
  * TB6612FNG `VM` $\rightarrow$ Battery `B+`
  * TB6612FNG `GND` $\rightarrow$ Battery `B-`
  * Place a **0.1µF ceramic capacitor** in parallel across `VM` and `GND`.
* **Logic Power (`VCC` & `STBY`):**
  * TB6612FNG `VCC` $\rightarrow$ MP1584EN `Vout`
  * Place a **0.1µF ceramic capacitor** in parallel across `VCC` and `GND` on the TB6612FNG.
  * TB6612FNG `STBY` (Standby) $\rightarrow$ MP1584EN `Vout` *(Pulls standby HIGH to enable the driver)*
* **Control Signals:**
  * Optocoupler 2 `Pin 4` $\rightarrow$ TB6612FNG `PWMA`
  * Optocoupler 3 `Pin 4` $\rightarrow$ TB6612FNG `AIN1`
  * Optocoupler 4 `Pin 4` $\rightarrow$ TB6612FNG `AIN2`
* **DC Drive Motor:**
  * TB6612FNG `A01` & `A02` $\rightarrow$ Drive Motor terminals *(Swap these two wires if forward/reverse directions are inverted)*

---

### 8. Full Circuit Connection Diagram

The diagram below summarizes every connection from Sections 1–7 and highlights the galvanic isolation barrier between **`ESP_GND`** and **`PWR_GND`**.

```mermaid
flowchart LR
    subgraph BAT["1. Main Battery & Bulk Filtering"]
        BATT["Battery Pack\nB+ / B-"]
        BCAPS["1000uF + 470uF Electrolytic Caps\n(Parallel across B+ and B-)"]
        BATT --- BCAPS
    end

    subgraph ESP_DOMAIN["2 & 3. Isolated Logic Domain (ESP_GND)"]
        B1205["B1205 Isolated DC-DC\nIn: Vin / GNDin\nOut: Vout / GNDout"]
        B1205_CAP["0.1uF Ceramic Cap\n(Across B1205 Vout & GNDout)"]
        ESP["ESP32-CAM\n5V | GND (ESP_GND)\nGPIO 12, 13, 14, 15"]
        R1["220 Ohm x4\n(GPIO 12, 13, 14, 15)"]

        B1205 --- B1205_CAP
        B1205 -- "Vout -> 5V\nGNDout -> GND (ESP_GND)" --> ESP
        ESP -- "GPIO 12..15" --> R1
    end

    subgraph OPTO["3 & 5. PC817 Optical Isolation Barrier"]
        OP1["PC817 #1 (Servo)\nLED: Pin 1 / Pin 2\nOut: Pin 3 / Pin 4"]
        OP2["PC817 #2 (PWMA)\nLED: Pin 1 / Pin 2\nOut: Pin 3 / Pin 4"]
        OP3["PC817 #3 (AIN1)\nLED: Pin 1 / Pin 2\nOut: Pin 3 / Pin 4"]
        OP4["PC817 #4 (AIN2)\nLED: Pin 1 / Pin 2\nOut: Pin 3 / Pin 4"]
    end

    subgraph PWR_DOMAIN["4, 5, 6 & 7. Actuator Power & Output Domain (PWR_GND)"]
        MP["MP1584EN Buck (Set to 5.0V)\nIn: Vin / GNDin\nOut: Vout / GNDout (PWR_GND)"]
        MP_CAP["100uF Electrolytic Cap\n(Across MP1584EN Vout & GNDout)"]
        FAN["5V Cooling Fan\n(+ to Vout, - to GNDout)"]
        PULL["6.8k Ohm Pull-Ups x4\n(Pin 4 of OP1..OP4 -> MP1584EN Vout)"]

        SERVO["Steering Servo\n+ (Vout) | - (GNDout)\nSignal <- OP1 Pin 4\n+ 0.1uF Cap across +/-"]
        TB["TB6612FNG Motor Driver\nVM (B+) | GND (B- / PWR_GND) + 0.1uF Cap\nVCC & STBY (MP Vout) + 0.1uF Cap\nPWMA, AIN1, AIN2 | A01, A02"]
        MOTOR["6V DC Drive Motor\n(A01 & A02)"]

        MP --- MP_CAP
        MP -- "Vout & GNDout" --> FAN
        MP -- "Vout (5V)" --> PULL
        MP -- "Pin 3 -> GNDout (PWR_GND)" --> OP1
        MP -- "Pin 3 -> GNDout (PWR_GND)" --> OP2
        MP -- "Pin 3 -> GNDout (PWR_GND)" --> OP3
        MP -- "Pin 3 -> GNDout (PWR_GND)" --> OP4
        MP -- "Vout & GNDout" --> SERVO
        MP -- "Vout -> VCC & STBY" --> TB
        TB -- "A01 & A02" --> MOTOR
    end

    %% Main Battery Feeds
    BATT -- "B+ -> Vin\nB- -> GNDin" --> B1205
    BATT -- "B+ -> Vin\nB- -> GNDin" --> MP
    BATT -- "B+ -> VM\nB- -> GND" --> TB

    %% ESP32 -> Opto Inputs (Pin 1) & Pin 2 -> ESP_GND
    R1 -- "GPIO 12 -> Pin 1" --> OP1
    R1 -- "GPIO 13 -> Pin 1" --> OP2
    R1 -- "GPIO 14 -> Pin 1" --> OP3
    R1 -- "GPIO 15 -> Pin 1" --> OP4
    OP1 -- "Pin 2 -> ESP_GND" --> ESP
    OP2 -- "Pin 2 -> ESP_GND" --> ESP
    OP3 -- "Pin 2 -> ESP_GND" --> ESP
    OP4 -- "Pin 2 -> ESP_GND" --> ESP

    %% Opto Outputs (Pin 4) -> Actuators & 6.8k Pull-ups
    OP1 -- "Pin 4 -> Pull-up" --> PULL
    OP2 -- "Pin 4 -> Pull-up" --> PULL
    OP3 -- "Pin 4 -> Pull-up" --> PULL
    OP4 -- "Pin 4 -> Pull-up" --> PULL
    OP1 -- "Pin 4 -> Signal" --> SERVO
    OP2 -- "Pin 4 -> PWMA" --> TB
    OP3 -- "Pin 4 -> AIN1" --> TB
    OP4 -- "Pin 4 -> AIN2" --> TB
```
