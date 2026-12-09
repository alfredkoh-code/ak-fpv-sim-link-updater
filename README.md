# AK SimLink

Use your FPV radio wirelessly in a simulator. The radio talks to a receiver in the adapter. The adapter connects to the computer by USB and presents a game controller.

| Model | Receiver support | Firmware and source |
| --- | --- | --- |
| Lite | ExpressLRS | [Lite updater](https://alfredkoh-code.github.io/ak-fpv-sim-link-updater/lite.html) · [Lite v1.5.1 Arduino sketch](src/SimLinkLite/) |
| Pro | ExpressLRS, Crossfire, and FrSky SBUS | [Pro updater](https://alfredkoh-code.github.io/ak-fpv-sim-link-updater/pro.html) · [Pro v2.2.3 Arduino sketch](src/SimLinkPro/) |

The firmware downloads and guides are free. You supply the hardware. The Arduino source under `src/` is released under the [MIT license](src/LICENSE). Arduino cores and libraries retain their respective licenses.

## Hardware files and PCB ordering

[Compare Lite and Pro](https://alfredkoh-code.github.io/ak-fpv-sim-link-updater/build-guide.html), or go straight to the [Lite guide](https://alfredkoh-code.github.io/ak-fpv-sim-link-updater/build-lite.html) or the [Pro guide](https://alfredkoh-code.github.io/ak-fpv-sim-link-updater/build-pro.html). The [July 6 EasyEDA Pro project](hardware/AK-SimLink-EasyEDA-Pro-2026-07-06.epro2) contains PCB1 for Lite and PCB2 for Pro. The [hardware folder](hardware/) includes both schematic PDFs, both PCB drawings, reference parts lists, the Lite DXF and the Pro STEP model.

The project is editable source for exporting a board-specific Gerber ZIP after DRC and revision checks. For Pro, verify the receiver +5 V feed before fabrication. The archived PCB2 netlist leaves U1 pad 21 off that rail.

## Lite build and test

1. Identify the exact ESP32-S3 board and receiver. If your transmitter uses 2.4 GHz ExpressLRS, use a compatible 2.4 GHz serial ExpressLRS receiver that outputs CRSF. The ESP32-S3 needs a native USB port for gamepad input.
2. Use your board revision's pinout and power circuit. The v1.5.1 sketch expects receiver TX to GPIO4 and receiver RX to GPIO3, a momentary bind input on GPIO6, and a NeoPixel on GPIO48. GPIO5 controls the receiver's power switch. PCB1 switches the receiver return through Q1. Follow the schematic and verify the module and pinout before assembly. A DevKit with its built-in LED on another pin needs a matching firmware configuration or external LED. Verify board-specific pins and power before building.
3. If your unit matches the released Lite hardware, follow the Lite updater's BOOT instructions. For a different ESP32-S3 board, confirm the pinout and compile the matching sketch before flashing.
4. Bind your radio, then verify sticks and switches in Windows Game Controllers (`joy.cpl`) or your simulator's input screen. Keep the radio disconnected from the computer's USB.
5. Calibrate the controller in your simulator and fly a short test lap.

## Pro build and test

1. Identify the Pro prototype or PCB revision. The v2.2.3 sketch was written for an ESP32-S3 N16R8 with a 240 × 240 ST7789 SPI IPS display. Check the sketch pin map against your revision, including the navigation buttons and receiver power circuits.
2. Assemble and verify one matching receiver protocol at a time. Check the schematic and supply voltage for each receiver. Wire and test the display and buttons before testing automatic receiver selection.
3. For the supported Pro hardware, connect through **UPDATE USB** and follow the Pro updater. Reconnect through **GAME USB** for simulator input.
4. Select the receiver protocol, check the channel monitor, and calibrate. Use the switch test to check your arm and reset mapping in the simulator. Repeat for each receiver and radio combination.

These instructions describe the source pin assignments and setup process. The linked reference parts lists match the archived designators. Verify the exact modules and footprints against your hardware revision.

## Compile from source

Install the Arduino ESP32 core and select **ESP32S3 Dev Module**. Both sketches need **Adafruit NeoPixel**. Pro also needs **Arduino_GFX_Library**. Build each sketch from its own folder and leave the Pro logo header beside its sketch.

The archived firmware build settings specify QIO, 4 MB flash, Default partition scheme, disabled PSRAM, and `USBMode=hwcdc`. Match the USB setting to your ESP32 core version and verify that the board enumerates as a USB HID controller before filming or distributing a binary for a different revision.

## Lite price examples in Malaysia

Retail snapshots checked 9 December 2026. Confirm the exact board and receiver before ordering. Shipping, enclosure, radio, and tools are extra.

| Part | Reference listing |
| --- | --- |
| ESP32-S3 DevKitC-1 N16R8V with native USB | [QQ Trading, RM55.00](https://qqtrading.com.my/esp32-kuala-lumpur/ESP32-S3-DevKitC-1-N16R8V) |
| BETAFPV ELRS Lite receiver, 2.4 GHz | [Shopee Malaysia, RM65.00](https://shopee.com.my/BetaFPV-ELRS-Lite-Receiver-i.120324222.18223671929) |
| Jumper wire bundle | [Cytron, RM4.60](https://my.cytron.io/c-jumper-wire/latest) |
| 1 m USB-A to USB-C cable price reference | [Cytron, RM8.00](https://my.cytron.io/p-usb-c-to-type-a-cable-1-meter). For flashing or gamepad use, verify data capability. |
| Momentary tactile buttons | [GI Electronic assortment, RM7.00](https://www.gie.com.my/shop.php?action=switches%2Ftact%2Ftact) |
| NeoPixel-compatible LED stick | [Cytron, RM9.35](https://my.cytron.io/search?tag=WS2812B). Use as a price reference for an external addressable LED. |

These example prices are for a DevKitC prototype. For PCB1, use the <a href="hardware/Lite-Reference-BOM.csv">18-pin Super Mini parts list</a>. The first four prototype lines add to **RM132.60**. With the example button assortment and LED stick the listed items add to **RM148.95**. This is a shopping reference. The final price depends on your board revision, receiver power circuit, and enclosure.

[Report an issue](https://github.com/alfredkoh-code/ak-fpv-sim-link-updater/issues) with your board revision, receiver, radio, operating system, and simulator.
