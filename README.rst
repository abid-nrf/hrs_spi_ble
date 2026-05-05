hrs_spi_ble
=========

Minimal nRF5340 DK firmware for the application core.
This project runs a BLE Heart Rate Service and a hardware SPI loopback test on the nRF5340 application core.

Overview
--------

This firmware does the following:

* Initializes Bluetooth LE and advertises as a Heart Rate Service device.
* Uses the nRF5340 DK application core SPI peripheral (`SPI4`) in master mode.
* Sends a fixed test packet over SPI and validates the loopback response.
* Toggles LEDs for BLE connected/disconnected state.
* Sends random heart rate notifications when a BLE client is subscribed.

Hardware setup
--------------

On the nRF5340 DK application core:

* Connect `P1.13 / MOSI` to `P1.14 / MISO` for SPI loopback.
* The project board overlay assigns:
  * `led0` as `ble-disconnected-led`
  * `led1` as `ble-connected-led`

Build
-----

From the project root:

```
west build -p always -b nrf5340dk/nrf5340/cpuapp .
```

This builds the application core firmware using `prj.conf` in the project root.

Flash
-----

When the board is connected, flash the application with:

```
west flash
```

If your environment uses `nrfjprog`, the same command should select the correct runner automatically.

Project files
-------------

* `src/main.c` - application core firmware entry point.
* `prj.conf` - configuration for the application core.
* `boards/nrf5340dk_nrf5340_cpuapp.overlay` - board overlay for SPI pins and LED aliases.
* `sysbuild.cmake` - optional sysbuild support for a network-core HCI IPC image.
* `hrs_spi_ble_hci_ipc.conf` - local config override for the HCI IPC network-core sample.

Notes
-----

* The application uses the Bluetooth HRS service and requires a BLE client to enable notifications.
* SPI loopback is checked every second; if the loopback fails, the log prints an error.
* You can verify BLE behavior with the Nordic nRF Connect mobile app; when paired, it should show the raw HRS data received from the device.
* The project is intended for the nRF5340 DK with the CPU application core target.
* This project was developed using a ChatGPT integration inside VS Code. While the build configuration is set up, hardware testing is recommended for final verification and debugging before any release version.
