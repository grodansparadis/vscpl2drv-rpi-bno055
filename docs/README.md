# vscpl2drv-rpi-bno055

<img src="images/logo_100.png" alt="VSCP logo" width="100">

**vscpl2drv-rpi-bno055** is a VSCP Level II driver that reads Bosch BNO055 absolute orientation sensors on the I²C bus and sends the acceleration, the angular rate, the magnetic flux density, the orientation (pitch, roll and heading) and the chip temperature as VSCP measurement events.

* Raspberry Pi with 32-bit (armhf) or 64-bit (arm64) Raspberry Pi OS, and any other Linux computer with I²C.
* Uses the kernel's i2c-dev interface: no wiringPi, pigpio or other library, and no root rights.
* Finds the sensors by itself, at addresses 0x28 and 0x29 on every I²C bus, and checks the chip id.
* Thirteen measurements from each reading, each with its own sensor index, and its own GUID if you want.
* The chip's fusion modes, the acceleration with or without the gravity, a declination for the heading, and an average of up to 50 samples in each reading.
* Logs the calibration status and the calibration profile, and gives the chip its saved profile when it starts.
* Reports at the interval you set.
* Any measurement class: CLASS1.MEASUREMENT (float, string or normalized integer), CLASS1.MEASUREMENT32/64, CLASS1.MEASUREZONE, CLASS2.MEASUREMENT_FLOAT or CLASS2.MEASUREMENT_STR.
* A sensor that stops answering is reported with CLASS1.ERROR.

The driver is loaded by the [VSCP daemon](https://github.com/grodansparadis/vscp), [VSCP Works](https://github.com/grodansparadis/vscp-works-qt) or any other program that uses the [VSCP Level II driver API](https://grodansparadis.github.io/vscp-doc-spec/#/./vscp_driver_interfaces).

* Driver version: ${/var/driver-name} ${/var/document-version}
* Document created: ${/var/creation-time}
* Source code: [GitHub](https://github.com/grodansparadis/vscpl2drv-rpi-bno055)
* Manual as PDF: [vscpl2drv-rpi-bno055.pdf](https://github.com/grodansparadis/vscpl2drv-rpi-bno055/releases/download/docs-latest/vscpl2drv-rpi-bno055.pdf)

## The chip

| Chip | Chip id | I²C address | |
|------|---------|-------------|-|
| BNO055 | 0xA0 | 0x28 or 0x29 | Accelerometer, gyroscope and magnetometer with a Cortex-M0+ that fuses them |

The BNO055 has a 14-bit accelerometer, a 16-bit gyroscope, a magnetometer and a temperature sensor, and a microcontroller with Bosch's fusion software that gives the orientation of the chip 100 times a second, and calibrates the sensors as they are used. It is read over I²C (its other interface, a UART, is not used by the driver). The driver reads it with Bosch Sensortec's [BNO055 Sensor API](https://github.com/boschsensortec/BNO055_SensorAPI), Bosch's own driver. Boards with the chip, a regulator and pull-up resistors are made by Adafruit and others.

[filename](./bottom-copyright.md ':include')
