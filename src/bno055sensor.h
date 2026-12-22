// bno055sensor.h
//
// This file is part of the VSCP (https://www.vscp.org)
//
// The MIT License (MIT)
//
// Copyright © 2000-2026 Ake Hedman, the VSCP project <info@vscp.org>
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in all
// copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.
//
// ----------------------------------------------------------------------------
//
//  The chip layer of the BNO055 driver: a Bosch BNO055 absolute orientation
//  sensor (accelerometer, gyroscope and magnetometer with a microcontroller
//  that fuses them) on an I2C bus, read with Bosch's BNO055 Sensor API
//  (github.com/boschsensortec/BNO055_SensorAPI), or a simulated sensor for
//  tests.
//
//  The BNO055 has no SPI (its other interface is a UART, which the driver
//  does not use).
//

#if !defined(VSCP_BNO055SENSOR_H__INCLUDED_)
#define VSCP_BNO055SENSOR_H__INCLUDED_

#include <stdint.h>

#include <string>
#include <utility>
#include <vector>

#include "i2c.h"

// A device name that starts with this is a simulated sensor (for tests)
#define IMU_SIMULATE "simulate:"

// A device name that starts with this is an SPI device (refused: the
// BNO055 has no SPI)
#define IMU_SPIDEV "/dev/spidev"

// The error message of a sensor that does not answer
#define IMU_NO_ANSWER "does not answer"

// The chip is read from the chip id
#define IMU_CHIP_AUTO 0

// Standard gravity (m/s²)
#define IMU_G 9.80665

// The calibration profile: the offset and radius registers 0x55-0x6A
#define BNO055_CALIBRATION_SIZE 22

// The operation modes the driver uses (the values of OPR_MODE)
enum bno055Mode {
  BNO055_MODE_AMG          = 0x07, // Accelerometer, magnetometer and gyroscope, no fusion
  BNO055_MODE_IMU          = 0x08, // Fusion of accelerometer and gyroscope (relative heading)
  BNO055_MODE_COMPASS      = 0x09, // Fusion of accelerometer and magnetometer
  BNO055_MODE_M4G          = 0x0A, // Fusion of accelerometer and magnetometer, the magnetometer as gyroscope
  BNO055_MODE_NDOF_FMC_OFF = 0x0B, // Nine degrees of freedom, no fast magnetometer calibration
  BNO055_MODE_NDOF         = 0x0C, // Nine degrees of freedom (the default)
};

///////////////////////////////////////////////////////////////////////////////
// imu_settings_t
//

struct imu_settings_t {
  int mode;                         // Operation mode (bno055Mode)
  bool bLinear;                     // Read the linear acceleration (gravity removed) in fusion modes
  std::vector<uint8_t> calibration; // Calibration profile to write, empty or BNO055_CALIBRATION_SIZE bytes
};

///////////////////////////////////////////////////////////////////////////////
// imu_data_t
//
// One sample
//

struct imu_data_t {
  double ax; // Acceleration (m/s²): the total or the linear one
  double ay; // m/s²
  double az; // m/s²

  bool bGyro; // The angular rate is valid (the mode uses the gyroscope)
  double gx;  // Angular rate (°/s)
  double gy;  // °/s
  double gz;  // °/s

  bool bMag; // The magnetic flux density is valid (the mode uses the magnetometer)
  double mx; // Magnetic flux density (µT)
  double my; // µT
  double mz; // µT

  bool bEuler;    // The orientation is valid (fusion modes)
  double heading; // Heading (°): 0-360, clockwise
  double roll;    // Roll (°): -90-90
  double pitch;   // Pitch (°): -180-180

  bool bTemperature;  // The temperature is valid
  double temperature; // °C

  uint8_t calibration; // CALIB_STAT: system, gyroscope, accelerometer and magnetometer, 2 bits each (3: calibrated)
};

///////////////////////////////////////////////////////////////////////////////
// imu_where_t
//
// Where a chip is
//

struct imu_where_t {
  std::string device; // I2C bus (/dev/i2c-N) or simulated sensor
  uint8_t address;    // I2C address
};

///////////////////////////////////////////////////////////////////////////////
// CBno055
//

class CBno055 {

public:
  ~CBno055(void);

  /*!
    @brief Make the sensor object and open its bus
    @param where Where it is (bus and address, or a simulated sensor)
    @param chip The chip, or IMU_CHIP_AUTO to read the chip id (then a
      chip must answer)
    @param errmsg Set to a description of the problem if it fails
    @return The sensor, or NULL
  */
  static CBno055 *create(const imu_where_t &where, int chip, std::string &errmsg);

  /*!
    @brief The chip of a name ("auto" is IMU_CHIP_AUTO)
    @return true if the name is "auto" or "bno055"
  */
  static bool chipFromName(const std::string &name, int &chip);

  /*!
    @brief The chip name (BNO055)
  */
  static const char *chipName(int chip);

  /*!
    @brief The chip names of the configuration, for messages
  */
  static const char *chipNames(void) { return "auto or bno055"; }

  /*!
    @brief The chip, for messages
  */
  static const char *chipList(void) { return "BNO055"; }

  /*!
    @brief The default I2C address (0x28)
  */
  static uint8_t defaultAddress(int chip);

  /*!
    @brief The I2C addresses autodetect looks at (0x28 and 0x29)
  */
  static std::vector<uint8_t> autodetectAddresses(void);

  /*!
    @brief The mode of a name ("ndof", "imu", ...)
    @return true if it is one
  */
  static bool modeFromName(const std::string &name, int &mode);

  /*!
    @brief The name of a mode
  */
  static const char *modeName(int mode);

  /*!
    @brief True if the mode fuses the sensors (gives the orientation)
  */
  static bool isFusionMode(int mode) { return BNO055_MODE_AMG != mode; }

  /*!
    @brief True if the mode uses the gyroscope
  */
  static bool modeHasGyro(int mode) { return (BNO055_MODE_COMPASS != mode) && (BNO055_MODE_M4G != mode); }

  /*!
    @brief True if the mode uses the magnetometer
  */
  static bool modeHasMag(int mode) { return BNO055_MODE_IMU != mode; }

  /*!
    @brief Parse a calibration profile: 22 bytes as 44 hex digits
    @return true if it is one
  */
  static bool calibrationFromString(const std::string &str, std::vector<uint8_t> &calibration);

  /*!
    @brief A calibration profile as 44 hex digits
  */
  static std::string calibrationToString(const std::vector<uint8_t> &calibration);

  /*!
    @brief Reset the chip, check its id and set it up to measure all the
      time in the mode of the settings, with their calibration profile
    @param settings How to measure
    @param errmsg Set to a description of the problem if it fails
    @return true on success
  */
  bool init(const imu_settings_t &settings, std::string &errmsg);

  /*!
    @brief Read the latest sample
    @param data The sample
    @return false if the chip did not answer, or has been reset (then it
      must be set up again)
  */
  bool readData(imu_data_t &data);

  /*!
    @brief Read the calibration profile. The chip is put in config mode for
      it (the fusion stops for about a second), and then back in its mode.
    @param calibration The profile (BNO055_CALIBRATION_SIZE bytes)
    @return true on success
  */
  bool readCalibration(std::vector<uint8_t> &calibration);

  /*!
    @brief Close the sensor
  */
  void close(void);

  /*!
    @brief Check that init() has been done
  */
  bool isInitialized(void) const { return m_bInitialized; }

  /*!
    @brief Forget the init (the chip must be set up again)
  */
  void setUninitialized(void) { m_bInitialized = false; }

  /*!
    @brief The chip
  */
  int getChip(void) const { return m_chip; }

  /*!
    @brief The chip name
  */
  const char *chipName(void) const { return chipName(m_chip); }

  /*!
    @brief Where the chip is
  */
  const imu_where_t &getWhere(void) const { return m_where; }

private:
  CBno055(void);

  /*!
    @brief Open the bus (or set up the simulated sensor)
  */
  bool openBus(const imu_where_t &where, std::string &errmsg);

  /*!
    @brief Read the chip id without the Bosch API
    @return true if the chip answered
  */
  static bool probe(const imu_where_t &where, uint8_t &id, std::string &errmsg);

  // The bus functions of the Bosch API (on the sensor of the API scope)
  static int8_t apiRead(uint8_t devAddr, uint8_t reg, uint8_t *pdata, uint8_t len);
  static int8_t apiWrite(uint8_t devAddr, uint8_t reg, uint8_t *pdata, uint8_t len);
  static void apiDelay(uint32_t ms);

  int8_t busRead(uint8_t reg, uint8_t *pdata, uint32_t len);
  int8_t busWrite(uint8_t reg, const uint8_t *pdata, uint32_t len);
  void busDelayMs(uint32_t ms);

  // Wait for the chip to answer with its chip id after a reset
  bool waitForBoot(void);

  // ---- Simulated sensor ----

  // The registers after power on or a reset
  void simReset(void);

  // Fill in the data registers from what the sensor was given
  void simData(void);

  // A register was written
  void simWriteReg(uint8_t reg, uint8_t value);

  // Put a 16-bit value in two page 0 registers (LSB first)
  void simPut16(uint8_t reg, double value);

  int m_chip;                // The chip
  imu_where_t m_where;       // Where it is
  bool m_bSim;               // A simulated sensor
  CI2c m_i2c;                // The I2C bus
  bool m_bOpen;              // True when open
  bool m_bInitialized;       // True when set up for measurements
  imu_settings_t m_settings; // Settings of the last init
  uint8_t m_pageId;          // The register page the Bosch API last selected on this chip

  // Simulated sensor
  bool m_bSimPresent;        // It answers
  double m_simAccel[3];      // Acceleration (g)
  double m_simGyro[3];       // Angular rate (°/s)
  double m_simTemperature;   // °C
  double m_simHeading;       // °
  uint8_t m_simRegs[2][256]; // The registers of page 0 and 1
  bool m_simCalibrationSet;  // A calibration profile has been written since the reset
  friend class CApiScope;
};

#endif
