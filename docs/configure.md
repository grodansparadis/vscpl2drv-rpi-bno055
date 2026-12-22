# Configure the driver

The driver is configured with a JSON file, or a JSON string given to the driver in place of the path to the file. Sample files are in the *resources/* folder of the repository, and */usr/local/share/vscpl2drv-rpi-bno055/bno055.json* is installed with the driver.

## Adding the driver to the VSCP daemon

Add the driver to the level II driver section of the VSCP daemon configuration file (default */etc/vscp/vscpd.json*):

```json
"drivers" : {
  "level2" : [
    {
      "enable" : true,
      "name" : "orientation",
      "path-driver" : "/var/lib/vscp/drivers/level2/libvscpl2drv-rpi-bno055.so",
      "path-config" : "/etc/vscp/bno055.json",
      "guid" : "FF:FF:FF:FF:FF:FF:FF:FC:88:99:AA:BB:CC:DD:00:00"
    }
  ]
}
```

| Option | Description |
|--------|-------------|
| `enable` | The driver is loaded if `true`. |
| `name` | A name of your choice for the driver instance. |
| `path-driver` | Path to the driver. |
| `path-config` | Path to the driver configuration file (described below). |
| `guid` | GUID of the driver instance. The measurement events carry it (see `guid-id` below for giving each measurement its own). |

## The configuration file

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
        "acceleration-x": { "enable": true, "index": 0, "guid-id": -1 },
        "acceleration-y": { "enable": true, "index": 1, "guid-id": -1 },
        "acceleration-z": { "enable": true, "index": 2, "guid-id": -1 },
        "angular-rate-x": { "enable": true, "index": 0, "guid-id": -1 },
        "angular-rate-y": { "enable": true, "index": 1, "guid-id": -1 },
        "angular-rate-z": { "enable": true, "index": 2, "guid-id": -1 },
        "flux-density-x": { "enable": true, "index": 0, "guid-id": -1 },
        "flux-density-y": { "enable": true, "index": 1, "guid-id": -1 },
        "flux-density-z": { "enable": true, "index": 2, "guid-id": -1 },
        "pitch": { "enable": true, "index": 3, "guid-id": -1 },
        "roll": { "enable": true, "index": 4, "guid-id": -1 },
        "heading": { "enable": true, "index": 5, "guid-id": -1 },
        "temperature": { "enable": true, "index": 6, "guid-id": -1 }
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

### Readings

| Option | Default | Description |
|--------|---------|-------------|
| `interval` | 60 | Seconds between the readings. Decimals are allowed; the least is 1. |
| `vscp-class` | 10 | Class of the measurement events, see [Events](./using.md#measurement-events). |
| `coding` | `"float"` | Data coding of CLASS1.MEASUREMENT: `"float"`, `"string"` or `"normalized"`. |
| `temperature-unit` | `"C"` | Unit of the temperature: `"C"` (°C, unit 1), `"K"` (kelvin, unit 0) or `"F"` (°F, unit 2). |
| `angle-unit` | `"degree"` | Unit of the pitch, roll and heading: `"degree"` (unit 1) or `"radian"` (unit 0). |
| `angular-rate-unit` | `"rpm"` | Unit of the angular rates: `"rpm"` (revolutions per minute, unit 3) or `"Hz"` (revolutions per second, unit 0). |
| `report-errors` | true | Send [CLASS1.ERROR](./using.md#error-events) when a sensor stops answering. |

The acceleration is sent in its standard unit, m/s² (unit 0), and the magnetic flux density in its standard unit, tesla (unit 0): the Earth's field is 25-65 µT, 0.000025-0.000065 T.

VSCP has no measurement type for angular velocity, so the angular rate is sent as a frequency: a turn of 360° a second is 1 Hz, or 60 rpm, and 1 rpm is 6 °/s. A turn the other way is negative.

### What the chip measures

| Option | Default | Description |
|--------|---------|-------------|
| `mode` | `"ndof"` | The chip's operation mode, see below. |
| `acceleration` | `"total"` | `"total"`: the acceleration the chip measures, the gravity included (a still chip reads 1 g upwards). `"linear"`: the acceleration with the gravity taken away by the fusion (a still chip reads 0). Only in the fusion modes; in `"amg"` the total is sent. |
| `declination` | 0 | Added to the heading, in degrees (-180 to 180): the magnetic declination where the sensor is (east positive) turns the heading from magnetic north into true north. It can also be set for each sensor. |
| `calibration` | `""` | The calibration profile to give the chip when it is set up, as the driver logs it (44 hex digits; spaces are allowed). Each chip has its own: set it in the sensor's entry in `sensors`. See [Calibration](./using.md#calibration). |
| `log-calibration` | true | Log the calibration profile once when the chip is fully calibrated. Reading it stops the fusion for about a second. |
| `average` | 1 | Samples averaged in each reading, 1-50. The chip gives its data 100 times a second, and the driver reads a sample every 20 ms: 10 samples take 0.2 s. The angles are averaged as directions (the average of 359° and 1° is 0°). |

| `mode` | Sensors | Orientation | |
|--------|---------|-------------|-|
| `"ndof"` | all three | absolute (heading from magnetic north) | Nine degrees of freedom, with fast magnetometer calibration. The default. |
| `"ndof-fmc-off"` | all three | absolute | As `"ndof"`, with the slower magnetometer calibration. |
| `"imu"` | accelerometer and gyroscope | relative (the heading starts at 0 where the chip starts) | For places where the magnetic field is disturbed. No flux density is sent. |
| `"compass"` | accelerometer and magnetometer | absolute | A tilt compensated compass. No angular rate is sent. |
| `"m4g"` | accelerometer and magnetometer | relative | The magnetometer stands in for the gyroscope. No angular rate is sent. |
| `"amg"` | all three | none | No fusion: the three sensors only. No angles are sent. |

In the fusion modes the chip sets the ranges itself: ±4 g, ±2000 °/s and ±1300 µT (±2500 µT along z). In `"amg"` the chip's default ranges are used, the same ones.

### Temperature correction

| Option | Default | Description |
|--------|---------|-------------|
| `temperature-correction` | 0 | Subtracted from the chip temperature, in °C. It can also be set for each sensor in `sensors`. |

The temperature is that of the chip, in whole degrees. It follows the air around the board only roughly.

### Measurements

Each of the thirteen measurements can be turned off, given its own sensor index, and given its own GUID:

```json
"measurements" : {
  "heading" : { "enable" : true, "index" : 5, "guid-id" : 5 },
  "temperature" : false
}
```

| Measurement | Default index | |
|-------------|---------------|-|
| `acceleration-x` | 0 | Acceleration along the chip's x axis, m/s² |
| `acceleration-y` | 1 | Acceleration along y |
| `acceleration-z` | 2 | Acceleration along z |
| `angular-rate-x` | 0 | Angular rate about x, rpm or Hz (a frequency: another type than the acceleration, so the same index) |
| `angular-rate-y` | 1 | Angular rate about y |
| `angular-rate-z` | 2 | Angular rate about z |
| `flux-density-x` | 0 | Magnetic flux density along x, tesla (another type again) |
| `flux-density-y` | 1 | Magnetic flux density along y |
| `flux-density-z` | 2 | Magnetic flux density along z |
| `pitch` | 3 | Pitch from the fusion: -180° to 180° |
| `roll` | 4 | Roll from the fusion: -90° to 90° |
| `heading` | 5 | Heading from the fusion: 0° to 360°, clockwise from north, plus `declination` |
| `temperature` | 6 | Chip temperature, minus `temperature-correction` |

| Option | Default | Description |
|--------|---------|-------------|
| `enable` | true | Send the measurement. `"heading" : false` is short for `"heading" : { "enable" : false }`. |
| `index` | see above | Sensor index of the measurement. The sensor's `index` is added to it. |
| `guid-id` | -1 | -1: the event has the driver's GUID. 0-65535: the two last bytes of the GUID are set to this number (MSB first), so the measurement has a GUID of its own. |

Only the measurements given are changed; the others keep their settings. See [Events](./using.md#the-measurements) for how they are made.

### Finding the sensors

| Option | Default | Description |
|--------|---------|-------------|
| `autodetect` | true | Look for sensors when the driver starts. |
| `autodetect-devices` | `[]` | The I²C buses to look at. Empty: all `/dev/i2c-*`. |
| `index` | 0 | Added to the measurements' indexes. Each sensor found gets the first free one of `index`, `index` + 8, `index` + 16, ... |
| `zone`, `subzone` | 0 | Zone and subzone of the events. |

Autodetection reads the chip id at 0x28 and 0x29 on each bus and uses the chips with chip id 0xA0 (BNO055). Other chips at those addresses are left alone. The sensors are found in bus number order, then address order. The log tells which bus and address got which index.

CLASS1.MEASUREMENT has sensor indexes 0-7 only, and one sensor uses seven (0-6). With more than one sensor use class 65, 1040 or 1060 (index 0-255, and zone and subzone), give the sensors different `zone` or `subzone` with those classes, or give the measurements their own GUIDs with `guid-id`.

### Sensors

Sensors listed in `sensors` are always used, also when autodetection is off:

```json
"sensors" : [
  { "device" : "/dev/i2c-1", "name" : "boat", "zone" : 1, "declination" : 4.5,
    "calibration" : "F4FF0D00E7FF7E010BFDA8FE0000FEFF0000E8032C02" },
  { "device" : "/dev/i2c-1", "address" : "0x29", "name" : "mast", "index" : 8,
    "measurements" : { "temperature" : false } }
]
```

| Option | Default | Description |
|--------|---------|-------------|
| `device` | (required) | The I²C bus, `/dev/i2c-N`. The BNO055 has no SPI. |
| `chip` | `"auto"` | `"bno055"`, or `"auto"` to check the chip id. |
| `address` | 0x28 | The I²C address, as a number (40) or a string (`"0x28"`): 0x28 with COM3 (ADR on some boards) low, 0x29 with it high. |
| `name` | the device | Name in the log. |
| `index` | `index` | Added to the measurements' indexes. |
| `zone`, `subzone` | `zone`, `subzone` | Zone and subzone of the events. |
| `temperature-correction` | the driver's | As above, for this sensor. |
| `declination` | the driver's | As above, for this sensor. |
| `calibration` | the driver's | The calibration profile of this chip. |
| `measurements` | the driver's | As above: only the measurements and options given replace the driver's. |
| `enable` | true | Set to false to leave the sensor out. |

A listed sensor that does not answer is still used: the driver reports it with CLASS1.ERROR and starts sending its readings when it answers. Autodetection skips the bus and address pairs listed in `sensors`. The driver does not start if no sensor is listed and none is found.

### Simulated sensors

For tests without hardware, a device can be `simulate:<x>,<y>,<z>,<rx>,<ry>,<rz>[,<°C>[,<heading>]]`, for example `simulate:0,0,1,0,0,30,22,90`: a still chip measuring that acceleration in g (-16 to 16; beyond ±4 g it reads as 4 g), that angular rate in °/s (-2000 to 2000), that temperature (25 °C if not given), and facing that heading (0-360°, 0 if not given). Its magnetometer measures an Earth's field of 20 µT towards north and 40 µT down, its fusion gives the heading and the pitch and roll of the gravity, and the linear acceleration is 0. It answers at 0x28, and has the registers Bosch's code uses, including the calibration profile: it is fully calibrated once a profile has been written to it. `simulate:none` is a missing sensor.

### General

| Option | Default | Description |
|--------|---------|-------------|
| `debug` | false | Log every reading. |
| `write` | false | Not used: the driver has no settings that can be changed remotely. |
| `rx-filter` | all | Filter for the events from the host. The driver does not act on them. |
| `max-queue-size` | 32000 | Maximum number of events in the queues. |

### Logging

| Option | Description |
|--------|-------------|
| `console-enable-log` | Log to the console. |
| `console-log-level` | off, critical, error, warn, info, debug or trace. |
| `console-pattern` | [spdlog pattern](https://github.com/gabime/spdlog/wiki/3.-Custom-formatting). |
| `file-enable-log` | Log to a file. |
| `file-log-level` | off, critical, error, warn, info, debug or trace. |
| `file-pattern` | spdlog pattern. |
| `file-path` | The log file. The user that runs the driver must be allowed to write it; if it cannot be opened, the driver logs to the console only. |
| `file-max-size` | Size in bytes at which the file is rotated. |
| `file-max-files` | Number of rotated files kept. |

[filename](./bottom-copyright.md ':include')
