# STM32 Motion Detection System

This project implements a motion detection system using an STM32F411RE microcontroller and an ADXL335 accelerometer.

The system monitors acceleration measurements along three axes (x, y, z) and detects significant movements relative to an initial reference position. When movement exceeds a predefined threshold, a visual and acoustic alarm is activated.

The project integrates several STM32 peripherals, including GPIO, ADC, DMA, timers, PWM, interrupts and UART communication.

## Project overview

The system operates through five states:
- **START**: waits for the user to press B1 to start the system.
- **TEST**: checks the accelerometer readings and activates the LEDs and buzzer.
- **MONITORING**: calibrates the initial position and continuously monitors movement.
- **WAIT**: pauses movement detection.
- **ALARM**: activates the red LED and buzzer when movement is detected.

The system can be controlled using physical buttons or UART commands.


## Hardware requirements
- STM32 NUCLEO-F411RE board
- ADXL335 accelerometer
- 2 external push buttons
- 3 LEDs (green, yellow and red)
- 3 × 330 Ω resistors
- Buzzer
- Breadboard and jumper wires
- USB cable

## Software requirements
- STM32CubeIDE
- STM32CubeMX
- Serial terminal application, such as Sondar, Teraterm or PuTTy, for UART communication


## Compilation and execution

1) Clone this repository
```bash
git clone https://github.com/Diego88724/STM32-Motion-Detection-System.git
```
2) Open STM32CubeIDE. Select **File → STM32 Project Create/Import → STM32CubeMX/STM32CubeIDE Project**. Select **Directory** and choose the ``MDM_Proyecto`` directory.
3) Compile the project using Project → Build Project.
4) Connect the STM32 board to your computer via USB. Click Run to flash and execute the application.

Alternatively, the generated ``.bin`` file from the Debug directory can be copied to the ST-LINK virtual USB drive to program the microcontroller.


## Usage

After starting the application, the system enters the START state. The physical buttons provide the following controls:

| Button | Function |
|--------|-------------|
| B1   | Starts the system |
| B2 | Pauses/resumes monitoring or deactivates the alarm |
| B3 | Runs the accelerometer test from MONITORING or WAIT |

The LEDs indicate the current operating state, while the buzzer provides acoustic notifications during TEST and ALARM.


## UART communication

The system supports UART communication using the following settings:

- Baud rate: 115200
- Data bits: 8
- Parity: None
- Stop bits: 1

The following commands are available:

| Command | Description | Equivalent button |
|--------|-------------|---------|
| TEST   | Runs the accelerometer test from MONITORING or WAIT |  B1 |
| WAIT | Pauses monitoring or deactivates the alarm |  B2  |
| MONITORING | Resumes monitoring from WAIT and recalibrates the sensor |  B2  |

Commands must be sent in uppercase and terminated with a carriage return or newline (CR+LF).
