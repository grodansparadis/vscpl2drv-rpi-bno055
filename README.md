# vscpl2drv-rpi-bno055

![License](https://img.shields.io/badge/license-MIT-blue.svg)
[![Linux](https://github.com/grodansparadis/vscpl2drv-rpi-bno055/actions/workflows/build-linux.yml/badge.svg?branch=main)](https://github.com/grodansparadis/vscpl2drv-rpi-bno055/actions/workflows/build-linux.yml?query=branch%3Amain+is%3Asuccess)
[![Raspberry Pi arm64](https://github.com/grodansparadis/vscpl2drv-rpi-bno055/actions/workflows/build-raspberry-pi-arm64.yml/badge.svg?branch=main)](https://github.com/grodansparadis/vscpl2drv-rpi-bno055/actions/workflows/build-raspberry-pi-arm64.yml?query=branch%3Amain+is%3Asuccess)
[![Raspberry Pi armhf](https://github.com/grodansparadis/vscpl2drv-rpi-bno055/actions/workflows/build-raspberry-pi-armhf.yml/badge.svg?branch=main)](https://github.com/grodansparadis/vscpl2drv-rpi-bno055/actions/workflows/build-raspberry-pi-armhf.yml?query=branch%3Amain+is%3Asuccess)
[![Project Status: Active](https://www.repostatus.org/badges/latest/active.svg)](https://www.repostatus.org/#active)

<img src="./logo.png" width="100">

**Documentation:** <https://grodansparadis.github.io/vscpl2drv-rpi-bno055/>

  * **Available for**: Linux (Raspberry Pi 32-bit and 64-bit, and other Linux computers with I²C)
  * **Driver**: libvscpl2drv-rpi-bno055.so

## Introduction

A VSCP Level II driver that reads Bosch BNO055 absolute orientation sensors on the I²C bus and sends their readings as VSCP measurement events. The BNO055 has an accelerometer, a gyroscope, a magnetometer and a microcontroller that fuses them into the orientation of the chip.

* **Thirteen measurements**: acceleration along x, y and z (m/s², with or without the gravity), angular rate about x, y and z (rpm, or revolutions per second), magnetic flux density along x, y and z (tesla), the pitch, roll and heading from the chip's fusion (degree or radian), and the chip temperature. Each has its own sensor index and, if you want, its own GUID.
* **Bosch's code**: the chip is read with Bosch Sensortec's own [BNO055 Sensor API](https://github.com/boschsensortec/BNO055_SensorAPI).
* **Fusion modes**: nine degrees of freedom (the default), IMU (no magnetometer), compass, M4G, or no fusion.
* **Calibration**: the driver logs the calibration status, and the chip's calibration profile once it is calibrated; put the profile in the configuration and the chip starts calibrated.
* **I²C**: addresses 0x28 and 0x29 on every `/dev/i2c-*` bus are looked at; sensors with their own settings are listed in the configuration.
* **Any measurement class**: CLASS1.MEASUREMENT (float, string or normalized), CLASS1.MEASUREMENT32/64, CLASS1.MEASUREZONE, CLASS2.MEASUREMENT_FLOAT or CLASS2.MEASUREMENT_STR; temperature in °C, K or °F.
* **Errors**: a sensor that stops answering, or is reset, is reported with CLASS1.ERROR, and set up again when it answers.
* **No libraries**: the kernel's i2c-dev interface is used directly (no wiringPi or pigpio), and no root rights are needed, only the `i2c` group.
* `"device" : "simulate:0,0,1,0,0,30"` gives a sensor in memory with the chip's registers, to try the driver without hardware.

VSCP has no measurement type for angular velocity, so the angular rate is sent as a [frequency](https://grodansparadis.github.io/vscp-doc-spec/#/./class1.measurement?id=type9), in revolutions per minute (unit 3) or per second (Hz, unit 0): 1 rpm is 6 °/s.

On a Raspberry Pi 4 or earlier, see [the I²C clock](./docs/install.md#the-i2c-clock): the BNO055 stretches the clock, which those Pis do not handle well.

The driver has been tested with simulated sensors only, not yet with a real BNO055.

## Documentation

The manual is at <https://grodansparadis.github.io/vscpl2drv-rpi-bno055> and [as a PDF](https://github.com/grodansparadis/vscpl2drv-rpi-bno055/releases/download/docs-latest/vscpl2drv-rpi-bno055.pdf). The sources are in the [docs](./docs) folder.

## Install

Install with apt from the VSCP apt repository, <https://apt.vscp.org> (see [Install the driver](https://grodansparadis.github.io/vscpl2drv-rpi-bno055/#/./install)), or download the Debian package for your computer (arm64 for 64-bit Raspberry Pi OS, armhf for 32-bit, amd64 for a PC) from the [releases](https://github.com/grodansparadis/vscpl2drv-rpi-bno055/releases) and install it with `sudo apt install ./vscpl2drv-rpi-bno055_x.y.z_arm64.deb`. Turn on I²C with `raspi-config`.

## Build

```bash
sudo apt install build-essential cmake libssl-dev libexpat1-dev pandoc
./build-unix.sh
```

Everything else (the VSCP code, spdlog, nlohmann/json and Bosch's BNO055 Sensor API) is fetched by CMake. `ctest --test-dir build` runs the tests. See [docs/build.md](./docs/build.md), which also shows how to cross-compile for the Raspberry Pi.

## Other sources of information

 * The VSCP site - https://www.vscp.org
 * The VSCP document site - https://docs.vscp.org/
 * VSCP discussions - https://github.com/grodansparadis/vscp/discussions

## License

The driver code is released under the [MIT license](./LICENSE). The documentation is licensed under Creative Commons BY 4.0.

The driver includes Bosch Sensortec's BNO055 Sensor API (bno055.c), which is licensed under BSD-3-Clause; its license is installed with the driver (*share/doc/vscpl2drv-rpi-bno055/LICENSE.BNO055_SensorAPI*).
