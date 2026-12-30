# Home radar

A small radar that shows on your phone who is moving in front of the house. No internet, no app.

**Honest note:** this code is tested on a computer and compiles for the ESP32-C3. It has not been tried on a real radar module yet. If something does not work on yours, open an issue.

## Parts

ESP32-C3 SuperMini, radar module HLK-LD2451 (24 GHz), an old 5 V phone charger with a USB cable, four wires, a small **plastic** box.

## The four wires

| Radar module | ESP32 board | Colour in the video |
|---|---|---|
| VIN | 5V | red |
| GND | G | black |
| TX | 20 | yellow |
| RX | 21 | green |

OT1 and OT2 stay empty. The charger goes into the USB socket of the ESP32, nothing else is connected.

## Steps

1. Arduino IDE: File > Preferences > Additional boards manager URLs:
   `https://espressif.github.io/arduino-esp32/package_esp32_index.json`
2. Boards Manager: install **esp32** by Espressif Systems. Tools > Board: **ESP32C3 Dev Module**.
3. Open `radar.ino`. Change the WiFi password at the top (8 letters or more). Upload.
   If the upload does not start: hold BOOT, press RESET, let BOOT go, upload again.
4. On the phone, join the WiFi **Home Radar** (password `radar1234`, or yours). The phone may say "no internet": stay connected.
5. Open `http://192.168.4.1` in the browser and tap **START**. The tap is needed: a phone gives no sound before it.
6. Put both boards in the box. The side of the module with the small copper squares looks at the street, nothing metal in front of it.

Keep the page open and the screen on: a sleeping phone does not beep.

## The range line

`#define RANGE 20` is the distance in metres, from 10 to 100. It sets the module and the lines on the phone. Upload again after a change.

## What the page says

- **ALL CLEAR**: nobody moves. **MOVEMENT**: a dot with its distance. **SOMEBODY IS COMING**: somebody comes nearer, the phone beeps once a second.
- **NO DATA: CHECK WIRES**: the module is silent. Most often TX and RX are swapped, or the 5 V is missing.
- Left and right are swapped: write `-1` in the `FLIP` line.

## Limits

- It sees movement only. Somebody who stands still disappears.
- It looks forward, about 20 degrees to each side, not all around.
- The maker's 100 m are for vehicles. For a walking person count on about 50 m, often less; try it on your street.
- It shows a dot, never who it is: a dog, a motorcycle and an uncle look the same. Up to five dots.
- Plastic box only. Metal stops the waves.
