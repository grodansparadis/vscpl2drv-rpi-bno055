% VSCPL2DRV-RPI-BNO055(1) VSCP Level II driver
% Åke Hedman, Grodans Paradis AB
% December 2026

# NAME

vscpl2drv-rpi-bno055 - VSCP Level II driver for BNO055 absolute orientation sensors on I2C

# SYNOPSIS

**libvscpl2drv-rpi-bno055.so**

A VSCP Level II driver. It is loaded by the VSCP daemon (**vscpd**(8)), VSCP Works or any other program that uses the VSCP Level II driver API, and is configured with the JSON configuration file described below. The path of the configuration file is given to the driver when it is opened (**path-config** in the daemon's driver configuration).

# DESCRIPTION

The driver reads Bosch BNO055 absolute orientation sensors (accelerometer, gyroscope and magnetometer with a microcontroller that fuses them) connected to an I2C bus (*/dev/i2c-N*) of a Raspberry Pi (32-bit or 64-bit) or any other Linux computer, with Bosch Sensortec's BNO055 Sensor API (included in the driver; BSD-3-Clause). The chip fuses its sensors 100 times a second. Every **interval** seconds the driver reads each sensor (the average of **average** samples, 20 ms apart) and sends thirteen VSCP measurement events:

| Measurement | Type | Unit | Index |
| --- | --- | --- | --- |
| acceleration-x | 33 acceleration | m/s² (0) | 0 |
| acceleration-y | 33 acceleration | m/s² (0) | 1 |
| acceleration-z | 33 acceleration | m/s² (0) | 2 |
| angular-rate-x | 9 frequency | rpm (3), or Hz (0) | 0 |
| angular-rate-y | 9 frequency | rpm (3), or Hz (0) | 1 |
| angular-rate-z | 9 frequency | rpm (3), or Hz (0) | 2 |
| flux-density-x | 22 magnetic flux density | tesla (0) | 0 |
| flux-density-y | 22 magnetic flux density | tesla (0) | 1 |
| flux-density-z | 22 magnetic flux density | tesla (0) | 2 |
| pitch | 30 angle | degree (1), or radian (0) | 3 |
| roll | 30 angle | degree (1), or radian (0) | 4 |
| heading | 30 angle | degree (1), or radian (0) | 5 |
| temperature | 6 temperature | °C (1), or K/°F | 6 |

VSCP has no measurement type for angular velocity: the angular rate is sent as a frequency, 1 rpm being 6 °/s and 1 Hz 360 °/s. The pitch (-180 to 180°), roll (-90 to 90°) and heading (0 to 360°, clockwise from magnetic north, plus **declination**) come from the chip's fusion. The modes **imu** (no flux density), **compass** and **m4g** (no angular rate) and **amg** (no angles) send fewer.

The driver logs the chip's calibration status when it changes, and its calibration profile (44 hex digits) once when it is fully calibrated. Given in **calibration**, the profile is written to the chip each time it is set up.

With **autodetect** on, the driver reads the chip id at 0x28 and 0x29 on all I2C buses (or the ones in **autodetect-devices**) when it starts and uses every chip with chip id 0xA0. Sensors listed in **sensors** are always used, even if they do not answer at the start.

A sensor that stops answering, or has been reset, is reported once with CLASS1.ERROR hardware error (class 1, type 13) with the sensor's index, zone and subzone in data bytes 0-2. It is set up again before each later reading until it answers.

The BNO055 stretches the I2C clock, which the I2C controller of the Raspberry Pi 4 and earlier does not handle well: use **dtparam=i2c_arm_baudrate=10000** or the **i2c-gpio** overlay there.

The device **simulate:**_x_,_y_,_z_,_rx_,_ry_,_rz_[,_°C_[,_heading_]] gives a still chip in memory measuring that acceleration (in g, -16 to 16), angular rate (in °/s, -2000 to 2000) and temperature (default 25 °C), facing that heading (0 to 360°, default 0), at address 0x28. **simulate:none** is a missing sensor.

# CONFIGURATION

```json
{
    "debug": false,
    "write": false,
    "rx-filter": "0,0,0,-,0,0,0,-",
    "max-queue-size": 32000,
    "interval": 60,
    "vscp-class": 10,
    "coding": "float",
    "temperature-unit": "C",
    "angle-unit": "degree",
    "angular-rate-unit": "rpm",
    "index": 0,
    "zone": 0,
    "subzone": 0,
    "temperature-correction": 0.0,
    "mode": "ndof",
    "acceleration": "total",
    "declination": 0.0,
    "calibration": "",
    "log-calibration": true,
    "average": 1,
    "autodetect": true,
    "autodetect-devices": [],
    "report-errors": true,
    "measurements": {
        "acceleration-x": {
            "enable": true,
            "index": 0,
            "guid-id": -1
        },
        "acceleration-y": {
            "enable": true,
            "index": 1,
            "guid-id": -1
        },
        "acceleration-z": {
            "enable": true,
            "index": 2,
            "guid-id": -1
        },
        "angular-rate-x": {
            "enable": true,
            "index": 0,
            "guid-id": -1
        },
        "angular-rate-y": {
            "enable": true,
            "index": 1,
            "guid-id": -1
        },
        "angular-rate-z": {
            "enable": true,
            "index": 2,
            "guid-id": -1
        },
        "flux-density-x": {
            "enable": true,
            "index": 0,
            "guid-id": -1
        },
        "flux-density-y": {
            "enable": true,
            "index": 1,
            "guid-id": -1
        },
        "flux-density-z": {
            "enable": true,
            "index": 2,
            "guid-id": -1
        },
        "pitch": {
            "enable": true,
            "index": 3,
            "guid-id": -1
        },
        "roll": {
            "enable": true,
            "index": 4,
            "guid-id": -1
        },
        "heading": {
            "enable": true,
            "index": 5,
            "guid-id": -1
        },
        "temperature": {
            "enable": true,
            "index": 6,
            "guid-id": -1
        }
    },
    "sensors": [],
    "logging": {
        "console-enable-log": false,
        "console-log-level": "info",
        "console-pattern": "[vscpl2drv-rpi-bno055 %c] [%^%l%$] %v",
        "file-enable-log": true,
        "file-log-level": "info",
        "file-pattern": "[vscpl2drv-rpi-bno055 %c] [%^%l%$] %v",
        "file-path": "/var/log/vscp/vscpl2drv-rpi-bno055.log",
        "file-max-size": 5242880,
        "file-max-files": 7
    }
}
```

**interval**
:   Seconds between the readings (at least 1). Default 60.

**vscp-class**
:   Class of the measurement events: 10 CLASS1.MEASUREMENT (default), 60 CLASS1.MEASUREMENT64, 65 CLASS1.MEASUREZONE, 70 CLASS1.MEASUREMENT32, 1040 CLASS2.MEASUREMENT_STR or 1060 CLASS2.MEASUREMENT_FLOAT.

**coding**
:   Data coding of CLASS1.MEASUREMENT: **float** (default), **string** or **normalized**.

**temperature-unit**
:   Unit of the temperature: **C** (default), **K** or **F**.

**angle-unit**
:   Unit of the angles: **degree** (default) or **radian**.

**angular-rate-unit**
:   Unit of the angular rates: **rpm** (default) or **Hz**.

**index**, **zone**, **subzone**
:   Zone and subzone of the events, and a sensor index added to the index of each measurement. Default 0. Each sensor that is found gets the first free index from **index** in steps of 8 (0, 8, 16, ...).

**temperature-correction**
:   Subtracted from the temperature (°C). Default 0.

**mode**
:   The chip's mode: **ndof** (default), **ndof-fmc-off**, **imu**, **compass**, **m4g** or **amg** (no fusion).

**acceleration**
:   **total** (default, the gravity included) or **linear** (the gravity taken away by the fusion).

**declination**
:   Added to the heading (°, -180 to 180). Default 0.

**calibration**
:   The calibration profile to write to the chip (44 hex digits, as the driver logs it). Default none.

**log-calibration**
:   Log the calibration profile when the chip is calibrated. Default true.

**measurements**
:   For each of **acceleration-x**, **acceleration-y**, **acceleration-z**, **angular-rate-x**, **angular-rate-y**, **angular-rate-z**, **flux-density-x**, **flux-density-y**, **flux-density-z**, **pitch**, **roll**, **heading** and **temperature**: **enable** (default true; *false* alone is short for { "enable" : false }), **index** (defaults in the table above) and **guid-id** (-1, the default: the driver's GUID; 0-65535: the two last bytes of the GUID).

**average**
:   Samples averaged in each reading, 1 (default) to 50.

**autodetect**, **autodetect-devices**
:   Look for sensors when the driver starts (default true), on these I2C buses (empty: all */dev/i2c-\**).

**report-errors**
:   Send CLASS1.ERROR when a sensor stops answering. Default true.

**sensors**
:   Sensors that are always used. Each has **device**, and optionally **chip** (**auto**, the default, or **bno055**), **address** (default 0x28), **name**, **enable**, **index**, **zone**, **subzone**, **temperature-correction**, **declination**, **calibration** and **measurements**.

**debug**, **rx-filter**, **max-queue-size**, **write**, **logging**
:   As for all VSCP Level II drivers. The driver does not act on events from the host.

# EXAMPLES

A BNO055 on I2C bus 1 at 0x29 with its calibration profile, the heading to true north, an average of 10 samples, as CLASS2.MEASUREMENT_FLOAT:

    "vscp-class" : 1060, "autodetect" : false, "average" : 10,
    "sensors" : [ { "device" : "/dev/i2c-1", "address" : "0x29", "declination" : 4.5,
                    "calibration" : "F4FF0D00E7FF7E010BFDA8FE0000FEFF0000E8032C02" } ]

# FILES

*/var/lib/vscp/drivers/level2/libvscpl2drv-rpi-bno055.so*
:   The driver.

*/usr/local/share/vscpl2drv-rpi-bno055/bno055.json*
:   Sample configuration.

# SEE ALSO

**vscpd**(8), **vscpl2drv-rpi-bmi270**(1), **vscpl2drv-rpi-bmm**(1)

The source code and the full documentation: <https://github.com/grodansparadis/vscpl2drv-rpi-bno055> and <https://grodansparadis.github.io/vscpl2drv-rpi-bno055>

# COPYRIGHT

Copyright 2000-2026 Åke Hedman, Grodans Paradis AB. See the LICENSE file of the driver.
