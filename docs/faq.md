# FAQ

## The driver does not start: "No BNO055 found"

* Check that I²C is on: `ls /dev/i2c-*` must list devices (see [Install the driver](./install.md#turn-on-i2c)).
* Check the wiring, and that the board has power. `i2cdetect -y 1` (package i2c-tools) must show `28` or `29`.
* On a Raspberry Pi 4 or earlier, see [the I²C clock](./install.md#the-i2c-clock).
* Run the driver with `"debug" : true` and `"console-log-level" : "debug"`: the log tells which buses were looked at.
* List the sensor in `sensors`: a listed sensor is used even if it does not answer at start.

## The readings are wrong now and then, or the sensor stops answering

On a Raspberry Pi 4 or earlier this is most likely the I²C clock stretching of the BNO055, see [the I²C clock](./install.md#the-i2c-clock). Long wires and weak pull-up resistors do the same.

## "Failed to open /dev/i2c-1: Permission denied"

The user that runs the driver is not in the **i2c** group:

```bash
sudo usermod -aG i2c vscp
```

Then restart the daemon (or log in again).

## "Failed to select address 0x28 on /dev/i2c-1: Device or resource busy"

A kernel driver has the sensor (Linux has an IIO driver, *bno055*), see [Install the driver](./install.md#turn-on-i2c). Remove the overlay (or the device) and reboot.

## "has chip id 0x..: it is not a BNO055"

Another chip answers at the address. Check with `i2cdetect` what is on the bus, and the `address` in `sensors`. Autodetection leaves such chips alone (the log has them at the debug level). Right after power on the BNO055 needs 650 ms before it answers; the driver waits for it.

## "is on SPI: the BNO055 has no SPI"

The BNO055 is read over I²C (or a UART, which the driver does not use). Connect it to I²C.

## The heading is wrong, or drifts

* The magnetometer is not calibrated yet: the log tells the calibration status. Move the sensor in a figure of eight, or give it its calibration profile, see [Calibration](./using.md#calibration).
* Iron, motors, speakers and wires with currents near the sensor disturb the Earth's field. Mount the sensor away from them, and take the calibration profile where it is mounted.
* The heading is from magnetic north: set `declination` for true north.
* In the modes `imu` and `m4g` the heading is relative: it starts at 0 where the chip starts.

## Why is the angular rate in rpm?

VSCP has no measurement type for angular velocity, so the driver sends it as a frequency, which VSCP has: revolutions per minute (unit 3) by default, or revolutions per second (Hz, unit 0) with `"angular-rate-unit" : "Hz"`. In °/s it is rpm × 6, or Hz × 360.

## Why is the linear acceleration not exactly 0 when the sensor is still?

It is the total acceleration with the gravity the fusion has worked out taken away. Until the accelerometer is calibrated, and with any tilt the fusion has not caught up with, a little is left.

## Can I set the ranges?

Not in the fusion modes: the chip sets them itself (±4 g, ±2000 °/s, ±1300 µT). The `"amg"` mode uses the same ones.

## The temperature is too high

The temperature is that of the chip, warmed by the board and anything near it, in whole degrees. Set `temperature-correction` to the difference from a good thermometer next to it.

## Can I use two sensors on one bus?

Yes: one at 0x28 and one at 0x29. More sensors need more I²C buses. Each sensor found gets its own sensor indexes (0-6, 8-14, ...). CLASS1.MEASUREMENT has room for one sensor only: with more, use a class with room for more sensor indexes, see [Finding the sensors](./configure.md#finding-the-sensors).

## Does it read other sensors, such as the BNO080 or BHI260?

No. The BNO080 and BNO085 are other chips with other software; the BHI260 and BHI360 are Bosch's newer programmable sensors. There are drivers for Bosch's IMUs (vscpl2drv-rpi-bmi08x, -bmi160, -bmi270 and -bmi323), accelerometers (-bma) and magnetometers (-bmm).

## Does it work on other computers than the Raspberry Pi?

Yes, on any Linux computer with I²C (i2c-dev), such as BeagleBone, Orange Pi or Rock Pi boards.

## Where do I find the VSCP level II driver API specification?

[Here](https://grodansparadis.github.io/vscp-doc-spec/#/./vscp_driver_interfaces).

## Which license is used?

The driver code is released under the MIT license. The documentation is licensed under Creative Commons BY 4.0.

[filename](./bottom-copyright.md ':include')
