# ESP-CAM Based FPV Car
(scroll down)
![Car Showcase](../media/CarShowcase.png)

This project builds an FPV (First-Person View) RC car from scratch using widely available components. It is a personal build I have worked on over time, and I hope these resources make it practical for you to build your own.

## Overview

The build starts with an existing toy car modified into an RC car. Because mechanical modification varies depending on the chassis, this guide does not cover converting the toy car itself. At its core, the vehicle uses a steering servo and a DC motor (a brushless motor can be used, though that alters the setup).

### Electronics and Power

The electronics system brings together:
* A suitable battery
* Voltage regulators to step down power
* An ESP-CAM as the main controller along with its camera module
* A motor driver
* Optocouplers paired with connectors and peripherals

### Wireless Operation and Firmware

The car runs over Wi-Fi by broadcasting its own network for your device to join. Once connected:
* The car streams a live video feed to your device.
* Your device sends control commands back to the car.

The firmware consists of four main files uploaded to the ESP, plus one optional controller file.

## Repository Sections

Detailed documentation is split across dedicated Markdown files in this repository, covering:
* **Build guide**
* **Components list**
* **Wiring schematics**
* **Code** in the firmware folder
* **Debugging** for common issues
* **Media** with project photos and videos

---

Thank you for checking out a project I have put significant passion and commitment into.
