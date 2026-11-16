# RaceWheel

> **Superseded.** This was the original GT3 wheel (WiFi telemetry/OTA, Bluetooth gamepad, OLED display).
> It has been replaced by [`AdvancedGT3Wheel`](../AdvancedGT3Wheel) (CAN bus, ESP-NOW radio link, UDS
> firmware updates, SimHub LED profiles) and is kept here for reference only - not actively developed,
> not part of the public release.

![Img (56)](https://github.com/user-attachments/assets/c4c8ae46-1db1-475b-9480-7dce108135bf)


## What is this wheel?
This wheel was designed to be compatible with the FANATEC CSL DD wheelbase, but should work on any other too. 

It emulates a Clubsport Universal Hub with 12 buttons, funky switch and two shiftpaddels.

## What do you need for it?
It is entirely designed to be 3D printed (multicolor printer especially). It uses a custom designed PCB for the electronics. 
For the connection to the wheel itself you have to geht a QR from FANATEC. 
The connector on the wheel side is from Alexbox364 https://www.thingiverse.com/thing:6271297. Big thanks to him!


## Additional functionality?
Yes, there is more!

## Bluetooth
In addition to those inputs, there is the possibility to connect the wheel to your pc via bluetooth, where it will show up as a gamepad with 50 buttons.
Those 50 inputs are distributed as followed:
![BT_Buttons](https://github.com/user-attachments/assets/34cfe378-efb6-4beb-949b-ae6ce648de74)

In addition, the OLED display will show informations to which bluetooth device to connect to, and if connected, shows the selected mode from the mode switch (TC, ABS, BBAL, MAP, VIEW, ERS, VOLUME).

## WIFI Telemetry
When the wheel if connected to wifi, there is also the option to send telemetry data from simhub to the wheel. This will show the car speed and gear changes in the display as well as the RPM on the top LEDs and flag informations, pit limiter and tc/abs active on the 3 side LEDs on both sides.

## WIFI OTA
Also if the wheel is connected to WIFI, you have the possibility to update the wheel over OTA (ArduinoOTA)

## USB
A connector for an usb connection to the ESP32 was provided and also connected on the circuit board. With the corresponding software changes, it is possible to operate the steering wheel completely via usb. This would make the steering wheel universally operable on all available wheel bases. This has not yet been implemented!

## How to build it yourself?
For detailed instructions see the the manual.

## Software
All required software is provided as sources in this project. The code for the STM32 is provided as a CubeIDE project, the ESP32 code as PlatformIO project and the telemetry data sender as a Node.js project folder.

## Disclaimer
