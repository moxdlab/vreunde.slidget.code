# vreunde.slidget.code

## License

This firmware is licensed under the [MIT License](./LICENSE).

## Funding

This software was developed as part of the [VREUNDE](https://vreun.de) project, funded by the German Federal Ministry of Research, Technology and Space (BMFTR, formerly the Federal Ministry of Education and Research – BMBF) under grant number **16SV9083** (*Förderrichtlinie "Nähe über Distanz"*). The responsibility for the content of this repository lies with the authors.

## Manual

https://docs.google.com/document/d/1vQ8ZXxfQPmpZpXnukWhRUlZcQwO5ioZUOeTgFxeZbDs/edit?usp=sharing

## Prerequisites

- ESP32 or Seeed Xiao32C3
- Motor fader and motor driver (L298N, TB6612FNG)
- Switching adapter (12 V) 

## Getting started

1. Clone the repository and open the project with PlatformIO using the platformio.ini file.
`git clone https://github.com/moxdlab/vreunde.slidget.code.git`

2. Change to the working directory of the project and copy `include/Config.h.example` to `include/Config.h`.
`cd vreunde.slidget && cp include/Config.h.example include/Config.h`

3. Update the variables in include/Config.h.
`nano include/Config.h`

4. Plug in the sensors/actuators corresponding to the pins used in the firmware. See also the following plan: 
![Plan](plan.png)

5. Flash the firmware to the ESP32.
`cmd/ctrl+shift+p > PlatformIO: Upload and Monitor`

## Iterations

# Gen 1.

![signal-2024-11-28-153817_003](https://github.com/user-attachments/assets/6c6deb66-7130-4ed9-be73-782f0532ae6e)
![signal-2024-11-28-153817_004](https://github.com/user-attachments/assets/c06a192e-8d39-42da-8e3f-d66d5ae2462b)
![signal-2024-11-28-153817_002](https://github.com/user-attachments/assets/017cd1a6-912d-442d-b386-890b73a243ec)

# Gen 2.

![signal-2024-11-28-153817](https://github.com/user-attachments/assets/5c5b4a19-9912-4e4a-9901-e088325a7bb9)

# Gen 3.

![PXL_20250602_083057439](https://github.com/user-attachments/assets/ef54ce76-2ea9-48b1-b036-600a5f9a30cf)
