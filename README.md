# OPEN-CNC-Shield 2.x ESP32 Software

This project contains the software for the ESP32 on the OPEN-CNC-Shield 2.

## Howto install - Web flasher
Visit the [Firmware installer page](https://timo1235.github.io/ocs2.x-esp32-software/) and follow the steps. No compiling etc required.
The installer asks whether the device should be erased: choose **not to erase** to keep the configuration.

## Firmware files
Every build writes these files to `docs/firmware/`:

| File | Flash address | Configuration |
|---|---|---|
| `ocs2_esp32_latest.bin` | `0x0` | **erased** (complete 4 MB image incl. empty file system) |
| `ocs2_esp32_update_app_0x10000.bin` + `ocs2_esp32_update_otadata_0xe000.bin` | `0x10000` + `0xe000` | kept |
| `ocs2_esp32_bootloader_0x1000.bin`, `ocs2_esp32_partitions_0x8000.bin` | `0x1000`, `0x8000` | kept (used by the web installer together with the two update files) |

Example for an update with esptool that keeps the configuration:
`esptool.py --chip esp32 write_flash 0xe000 ocs2_esp32_update_otadata_0xe000.bin 0x10000 ocs2_esp32_update_app_0x10000.bin`

## Howto install - VSCode - old way

Open this project folder in VS Code with PlatformIO IDE and upload it to the ESP32. A good documentation how to get the IDE up and running can be found here:
[Getting Started with VS Code and PlatformIO IDE](https://randomnerdtutorials.com/vs-code-platformio-ide-esp32-esp8266-arduino/).
The corresponding ESP32 software for the remote control can be found here: [OPEN-CNC-Shield 2.x ESP32 Panel Software](https://github.com/timo1235/-ocs2.x-esp32-panel-software-).

### Configuration

The device can be configured using the webinterface. See the [Firmware installer page](https://timo1235.github.io/ocs2.x-esp32-software/) for more information.
<img src="docs/assets/webinterface_crop.png" />

#### Manually start the configuration webinterface
- OPEN-CNC-Shield 2: Connect a wire between GND and `ESP32_D34`, see [ESP32 Pinout](https://docs.timos-werkstatt.de/open-cnc-shield-2/mainboard/anschluesse-jumper#esp32-pinout). 
Then the WiFi hotspot should start and the wire can be disconnected again.
- OPEN-CNC-Shhield 2 Mini: Use the function button on the board. Then the WiFi hotspot should start.

#### Connect to your WiFi network (station mode)
If `WiFi_SSID` is set in the webinterface, the mainboard connects to this network instead of opening its own hotspot.
The webinterface is then reachable at `http://<hostname>.local` (default `http://OCS2.local`) or the IP address assigned by the router.
- If there is no connection for 20 seconds (e.g. wrong password), the hotspot `OCS2-XXXXXX` is started as fallback
  (`http://192.168.4.1`). The connection to the router is retried every minute, as long as nobody is connected to the hotspot.
- The mainboard uses its ESP-NOW MAC address `5E:00:00:00:<custom byte>:01` in the WiFi network as well, so the router may assign a different IP address than before.
- ESP-NOW uses the channel of the router. The ESP32 Panel has to use the same channel - easiest is to connect it to the same WiFi network.

#### Security
In the section "Security" of the webinterface (active after a restart):
- **Login** (user, empty = `admin`, password 6-64 characters): protects all pages incl. firmware upload and configuration backup.
  Only the diagnostics page `/diag` is reachable without login, it shows no passwords. Without a password there is no login.
- **Hotspot password** (WPA2, 8-63 characters). Empty = open hotspot.
- Passwords are never sent to the browser. Leave a password field empty to keep the stored password, use "Remove stored password" to delete it.
- **Password forgotten?** Press the function button (OCS2 Mini) or connect `ESP32_D34` to GND (OCS2) while switching on and
  release it within 10 seconds: this session runs without login and with an open hotspot (also if the webinterface is disabled).
  A pin that stays LOW (e.g. board only powered via USB) does not activate this mode.

#### Firmware update over WiFi
- Webinterface: open `http://<ip>/ota` (menu top right → "Firmware-Update") and select
  `ocs2_esp32_update_app_0x10000.bin`. The configuration is kept, the mainboard restarts itself after the upload.
  Only application images are accepted, the complete image `ocs2_esp32_latest.bin`, the bootloader or the partition table are rejected.
- PlatformIO: `pio run -e OCS2-ESP32-OTA -t upload --upload-port <ip or hostname.local>` uploads via `/ota`.
  If a login is set: environment variable `OCS2_LOGIN=user:password`.
- curl: `curl -u user:password -F "file=@ocs2_esp32_update_app_0x10000.bin" http://<ip>/fupl?ota=1`
- After an update over WiFi the ESP32 may boot from the second app partition. If you flash only the app at `0x10000`
  via USB afterwards, also flash `ocs2_esp32_update_otadata_0xe000.bin` at `0xe000`, otherwise the old version keeps running.

#### Diagnostics
`http://<ip>/diag` shows a plain text status: reset reason, WiFi state and the last WiFi events with readable disconnect reasons,
ESP-NOW clients and statistics and the free memory after each startup step. The same events are written to the serial log (115200 baud).

## Features implemented

- control the dac chip(analog outputs like joystck x....)
- control the two PCA9555 chips (I/O port expander)
- establish a Wifi connection to a handwheel and control the I/Os accordingly
- autosquaring process
- WiFi handling with several clients
- Serial communication with the ESP32 panel if the panelmodule RJ45 is connected and the esp32 panel is connected with an RJ45 cable
- Serial connection has higher priority than WiFi connection

## Safety implementations

- Outputs are resettet if WiFi handwheel is not responding for some milliseconds
- Autosquaring only starts after pressing the button for some time
- Ignore requests from multiple ESP32 if they try to control the same Ouput - for example a joystick

# Changelog

## latest
- Pinned the PlatformIO platform to `espressif32 @ 6.10.0`, builds failed with newer platform versions
- Added the diagnostics page `/diag` and a WiFi event log on the serial port
- Web installer and firmware files keep the configuration on update (separate parts instead of the complete 4 MB image)
- Login and hotspot password (section "Security"), recovery mode with the function button
- New look of the webinterface like the ESP32 panel: light/dark mode from the device setting, one row per setting, section navigation,
  menu top right (Firmware-Update, Backup, Restore, Diagnostics, Save & Restart, Defaults)
- Passwords are no longer sent to the webinterface; `+`, `%`, `&` and `#` in passwords were changed when saving
- Firmware update over WiFi: `/ota` checks the file, shows readable errors and restarts the mainboard by itself; `pio run -e OCS2-ESP32-OTA -t upload` uploads via `/ota`
- WiFi station mode: no endless waiting anymore, fallback hotspot after 20 s without connection, automatic reconnect
- Fixed: in station mode the WiFi connection was dropped as soon as ESP-NOW started (MAC address change) and an additional open hotspot was started
- Fixed: the host name was not applied, it is now also sanitized
- Fixed: the function button interrupt created a task, which is not allowed in an interrupt
- The WiFi password is no longer printed to the serial log
## 1.1.4
- Fix max config entries value

## 1.1.3
- Added support for OCS2 Mini v1.3
- Bumped dependencies

## 1.1.2
- Improved connection check to I2C und SPI chips
  - restore connection periodically if it was lost

## 1.1.1
- Added PCB version 1.2 for OCS2 mini

## 1.1.0
- Some refactorings and optimizations
- Added OCS2 Mini support
- Completely refactored configuration
  - Added webinterface for configuration

## 1.0.7
- Added experimental functionality for fluidnc jogging with the wireless handwheel
  - Needs to be activated in the `configuration.h`
  - Also jumper wires are needed to be able to establish a UART connection to FluidNC
  - See [Blog](https://blog.altholtmann.com/fluidnc-jogging-mit-wireless-handrad/) for more information

## 1.0.6

- Fixed a bug with the motor direction when the ESP32 is plugged in to the OCS2
  - changing the direction was not possible while the esp32 was plugged in

## 1.0.5

- Fix timeouts because of wrong delay in wifi tasks, this should fix behavior when autosquaring is started via the pinout instead of an wifi panel

## 1.0.4

- Small fix for the control of the DIR pins

## 1.0.3

- Added support for the OPEN-CNC-Shield v2.13

## 1.0.2

- Used esp32 pin d27 for the dir buffer of the controller module
  - When autosquaring is active, the dir buffer is disabled, so the controller module cant set the direction of the motors
  - When autosquaring is finished, the dir buffer is enabled again
- Added package.json
- Used esp32 pin d32 for the dac multiplexer enable pin
  - When `ESP_HANDWHEEL` is on, the dac multiplexer is enabled, so the esp32 handwheel can control the analog outputs
  - When `ESP_HANDWHEEL` is off, the dac multiplexer is disabled, a wired handwheel can then control the analog outputs like joystick etc. For example with the PanelModule Breakout

## 1.0.1

- removed the configuration variable "DRIVE_FROM_ENDSTOP_AFTER_AUTOSQUARE" since this can now be controlled individually for every motor
- added configuration for every autosquare motor to define the drive back distance after autosquaring
- added `Serial Transfer` library
- added code for serial communication with the ESP32 panel
- added new configuration `RESET_FEEDRATE_AND_ROTATION_SPEED_ON_CONNCTION_LOSS` to control the communication loss reset behavior
  - changed default behaviour of sketch to not reset feedrate and rotation speed on connection loss (this can have a negative effect on the machine if the connection is lost for a short time and a job is running)

## 1.0.0

- inital version
