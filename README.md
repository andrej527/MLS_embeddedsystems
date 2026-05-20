# Mona Lisa’s Senses

## Team-based university project focused on embedded systems development.

## Project Overview

**MLS (Mona Lisa’s Senses)** is an embedded monitoring and security system based on the microcontroller ESP32-C6 DevKitC-1.
The system combines **RFID-based access control, environment sensing, presence detection**, and **alarm signaling** into a modular, statechart-driven architecture.

The project focuses on:
- Secure system activation/deactivation
- Multi-sensor data acquisition
- Real-time feedback via LCD, LEDs, and buzzer
- Clear separation between control logic (statechart) and hardware tasks

The system is designed to be extendable, maintainable, and suitable for further features such as data logging or network communication.

## Technologies Used

- ESP32 microcontroller
- FreeRTOS operating system kernel
- PlatformIO
- itemis CREATE (state machine modeling)
- C/ (C++) Programming language

## Repository Structure – Where to Find What

```              
├── Final_Submission
│   ├── Documents
│   │   ├── circuit_image.png           # Circuit diagram
│   │   ├── Prgress_MLS.pdf             # Progress of planned features 
│   │   ├── MLS.pdf                     # Goal, Use Cases and functional requirements of the project
│   │   ├── Mona_Lisa_s_Senses.pptx     # Powerpoint for the project
│   │   └── Story_for_the_MLS.pdf       
│   └── Project_Code
│       └── MLS                         # Statechart and code
└── README.md                           # Project overview and user instructions

```
## User Instructions

### Hardware Setup
1. Connect the ESP32-C6 DevKitC-1 with a computer via USB.

2. Ensure the following peripherals are connected and all cables are secured:
- RFID RC522 (SPI)
- Ultrasonic sensors (3× Trig/Echo)
- Servo motor (PWM)
- LCD display
- Passive buzzer
- RGB LED
- DHT11 temperature & humidity sensor
- Microphone (ADC)

### Activating the System
1. When the system is powered, the LCD should display:
```
System off – place card to activate
```
2. Hold an authorized RFID card near the RC522 reader.

3. The LCD confirms the card and starts a 10-seconds-countdown.

4. After the countdown:
- System becomes active
- Sensors start monitoring
- LCD shows live sensor data

### Alarm Behavior

The alarm (buzzer + LEDs) is triggered when:
- An object enters the restricted distance zone
- Temperature or humidity value go over defined threshold
- Sound level exceeds defined thresholds

The alarm stops when:
- The object leaves the monitored area or
- An authorized RFID card deactivates the system

### Deactivating the System

1. Hold an authorized RFID card near the reader.
2. The system switches off.
3. Sensors stop, and the alarm is disabled.