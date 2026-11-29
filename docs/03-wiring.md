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
