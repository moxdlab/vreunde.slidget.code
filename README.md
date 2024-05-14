# vreunde.slider

## Prerequisites

- ESP32
- Motor fader and motor driver (L298N)
- Switching adapter (12 V) 

## Getting started

1. Clone the repository and open the project with PlatformIO using the platformio.ini file.
`git clone https://github.com/moxdlab/vreunde.slider.git`

2. Change to the working directory of the project and copy `include/Config.h.example` to `include/Config.h`.
`cd vreunde.slider && cp include/Config.h.example include/Config.h`

3. Update the variables in include/Config.h.
`nano include/Config.h`

4. Plug in the sensors/actuators corresponding to the pins used in the firmware. See also the following plan: 
![Plan](plan.png)

5. Flash the firmware to the ESP32.
`cmd/ctrl+shift+p > PlatformIO: Upload and Monitor`