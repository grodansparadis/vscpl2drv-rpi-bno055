# Events and wiring

## Wiring on a Raspberry Pi

| Board | Raspberry Pi pin | Signal |
|-------|------------------|--------|
| VIN / VCC | 1 (3.3 V) | Power. Boards with a regulator also take 5 V, but 3.3 V keeps the bus at the Pi's level. |
| GND | 6 | Ground |
| SDA | 3 (GPIO 2) | I²C1 SDA (`/dev/i2c-1`) |
| SCL | 5 (GPIO 3) | I²C1 SCL |
| ADR / COM3 | not connected, or 1 (3.3 V) | The address: 0x28 (low, the default of most boards) or 0x29 (high). |
| PS0, PS1 | not connected (low) | Both low selects I²C; boards set it. |
| INT, RST | not connected | Not used. |

The Pi has pull-up resistors on pins 3 and 5. Two BNO055 can share the bus, at 0x28 and 0x29. On a Raspberry Pi 4 or earlier, see [the I²C clock](./install.md#the-i2c-clock).

### Mounting the sensor

The orientation is that of the chip, so mount the board firmly on what it is to measure, with the chip's x axis forward: a chip lying face up reads 0 g on x and y and +1 g on z, with pitch and roll 0°. The axes are printed on most boards. Keep the magnetometer away from iron, motors and wires with currents, which disturb the heading.

## The measurements

The chip measures all the time and fuses its sensors 100 times a second. Every `interval` seconds the driver reads each sensor (the average of `average` samples) and sends thirteen events:

| Measurement | Type | Unit | Index | |
|-------------|------|------|-------|-|
| Acceleration x | 33 | m/s² (0) | 0 | The total acceleration, or the linear one (`acceleration`). |
| Acceleration y | 33 | m/s² (0) | 1 | |
| Acceleration z | 33 | m/s² (0) | 2 | |
| Angular rate x | 9 (frequency) | rpm (3) or Hz (0) | 0 | The gyroscope's reading about x, in °/s ÷ 6 (rpm) or ÷ 360 (Hz). Not in the modes `compass` and `m4g`. |
| Angular rate y | 9 (frequency) | rpm (3) or Hz (0) | 1 | |
| Angular rate z | 9 (frequency) | rpm (3) or Hz (0) | 2 | |
| Flux density x | 22 | tesla (0) | 0 | The magnetometer's reading along x, calibrated by the chip. Not in the mode `imu`. |
| Flux density y | 22 | tesla (0) | 1 | |
| Flux density z | 22 | tesla (0) | 2 | |
| Pitch | 30 | degree (1) or radian (0) | 3 | From the fusion: -180° to 180°. Not in the mode `amg`. |
| Roll | 30 | degree (1) or radian (0) | 4 | From the fusion: -90° to 90°. |
| Heading | 30 | degree (1) or radian (0) | 5 | From the fusion: 0° to 360°, clockwise from magnetic north (from the start direction in the modes `imu` and `m4g`), plus `declination`. |
| Temperature | 6 | °C (1), K (0) or °F (2) | 6 | The chip's temperature minus `temperature-correction`. |

The angles are those the chip gives in its Windows orientation format, as Bosch's datasheet describes them: the heading grows when the chip is turned clockwise seen from above, the roll grows with the inclination, and the pitch goes from -180° to 180°. Unlike angles worked out from the gravity alone, the fused angles follow fast moves, and the heading is tilt compensated.

VSCP has no measurement type for angular velocity. A rate of turn is a frequency (turns per unit of time), so it is sent as [type 9, frequency](https://grodansparadis.github.io/vscp-doc-spec/#/./class1.measurement?id=type9): 60 rpm, or 1 Hz, is one full turn a second (360 °/s). The angular rate and flux density measurements have the same indexes as the accelerations: they are told apart by their type.

The chip is reset and set up with Bosch Sensortec's [BNO055 Sensor API](https://github.com/boschsensortec/BNO055_SensorAPI): units m/s², °/s, degrees and °C, the calibration profile if one is given, then the mode. This takes about 1.3 s for each chip (the chip starts in 650 ms, and Bosch's code waits 600 ms after the mode is set).

### Calibration

The BNO055 calibrates its sensors itself, while it is used, and tells how far it has come: 0 (not calibrated) to 3 (calibrated) for the system (the fusion), the gyroscope, the accelerometer and the magnetometer. The driver logs the status when it changes:

```
Sensor 'boat' calibration: system 3, gyroscope 3, accelerometer 1, magnetometer 3 (3 is calibrated).
```

* The gyroscope calibrates when the chip lies still for a few seconds.
* The accelerometer calibrates when the chip is held still in six or so different positions (each side up, and some in between).
* The magnetometer calibrates when the chip is moved in a figure of eight in the air, or just used in normal moves.

Until the magnetometer and the system are calibrated, the heading may be wrong. When everything the mode uses is calibrated, the driver reads the chip's calibration profile (its offsets) and logs it once:

```
Sensor 'boat' is calibrated. Its calibration profile, for "calibration" in its entry in "sensors": "F4FF0D00E7FF7E010BFDA8FE0000FEFF0000E8032C02"
```

Put it in the sensor's entry in `sensors` (`"calibration" : "F4FF..."`), and the driver gives it to the chip each time it sets it up: the chip then starts calibrated. The chip goes on calibrating as it is used. The magnetometer's part depends on the iron around the sensor where it is mounted, so take the profile there.

### Measurement events

The class and its data depend on `vscp-class`:

| `vscp-class` | Class | Data |
|--------------|-------|------|
| 10 (default) | [CLASS1.MEASUREMENT](https://grodansparadis.github.io/vscp-doc-spec/#/./class1.measurement) | Byte 0: coding, unit and sensor index (0-7). Bytes 1-: the value as a float, a string or a normalized integer (`coding`). |
| 60 | [CLASS1.MEASUREMENT64](https://grodansparadis.github.io/vscp-doc-spec/#/./class1.measurement64) | The value as a double. |
| 65 | [CLASS1.MEASUREZONE](https://grodansparadis.github.io/vscp-doc-spec/#/./class1.measurezone) | Byte 0: index, byte 1: zone, byte 2: subzone, bytes 3-: the value as a normalized integer. |
| 70 | [CLASS1.MEASUREMENT32](https://grodansparadis.github.io/vscp-doc-spec/#/./class1.measurement32) | The value as a float. |
| 1040 | [CLASS2.MEASUREMENT_STR](https://grodansparadis.github.io/vscp-doc-spec/#/./class2.measurement_str) | Byte 0: index, byte 1: zone, byte 2: subzone, byte 3: unit, bytes 4-: the value as a string. |
| 1060 | [CLASS2.MEASUREMENT_FLOAT](https://grodansparadis.github.io/vscp-doc-spec/#/./class2.measurement_float) | Byte 0: index, byte 1: zone, byte 2: subzone, byte 3: unit, bytes 4-11: the value as a double. |

All multi-byte values are sent MSB first. CLASS1.MEASUREMENT has room for sensor index 0-7 only (the three lowest bits are used). CLASS1.MEASUREMENT32 and 64 have no index or unit: tell the measurements apart by type and `guid-id`, and the values are then in the units given.

A value as a normalized integer (`"coding" : "normalized"`, and class 65) has up to seven significant digits; with class 65 it gets fewer if it does not fit in three bytes. The driver codes it itself, negative values included.

### Examples

A chip lying flat: acceleration z (index 2) is 1 g, 9.81 m/s² (the chip's resolution is 0.01 m/s²), as CLASS1.MEASUREMENT with float coding (the default):

```
class 10, type 33, data A2,41,1C,F5,C3
```

0xA2 is float coding (101), unit m/s² (00) and sensor index 2 (010). 0x411CF5C3 is 9.81.

A heading of 90° (index 5, unit degree):

```
class 10, type 30, data AD,42,B4,00,00
```

A turn of 90 °/s about z (index 2), 15 rpm:

```
class 10, type 9, data BA,41,70,00,00
```

## Error events

When a sensor stops answering, the driver sends [CLASS1.ERROR](https://grodansparadis.github.io/vscp-doc-spec/#/./class1.error), type 13 (hardware error), once:

| Byte | Content |
|------|---------|
| 0 | Sensor index (the sensor's `index`) |
| 1 | Zone |
| 2 | Subzone |

No reading is sent for the sensor while the error lasts. Before each later reading the driver resets the chip and sets it up again, and when it answers the readings start again. A chip that has been reset (by a dip in its power, say), or reports a system error, is found before each sample, and is set up again the same way. Turn the error events off with `"report-errors" : false`; the log still has the errors.

## Events to the driver

The driver acts on no events from the host.

[filename](./bottom-copyright.md ':include')
