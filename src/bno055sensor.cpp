// bno055sensor.cpp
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
//  The BNO055 with Bosch's BNO055 Sensor API
//  (github.com/boschsensortec/BNO055_SensorAPI), and its simulated sensor.
//  See bno055sensor.h.
//
//  The API keeps the device it works on in a static pointer, and caches the
//  register page of the chip in it. All calls to it are therefore made under
//  one lock (CApiScope), with the one device structure of the driver set up
//  for the sensor of the call: its address and its register page.
//

#include <chrono>
#include <cmath>
#include <mutex>
#include <thread>
#include <vector>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern "C" {
#include "bno055.h"
}

#include "bno055sensor.h"

#define BNO055_CHIP 1 // The driver's only chip

#define BNO055_ID 0xA0 // CHIP_ID

#define BNO055_ADDRESS_LOW  0x28 // COM3 low (the default of most boards)
#define BNO055_ADDRESS_HIGH 0x29 // COM3 high

// Registers (page 0)
#define REG_CHIP_ID     0x00
#define REG_PAGE_ID     0x07
#define REG_ACC_DATA    0x08
#define REG_MAG_DATA    0x0E
#define REG_GYR_DATA    0x14
#define REG_EUL_DATA    0x1A
#define REG_LIA_DATA    0x28
#define REG_GRV_DATA    0x2E
#define REG_TEMP        0x34
#define REG_CALIB_STAT  0x35
#define REG_ST_RESULT   0x36
#define REG_SYS_STATUS  0x39
#define REG_SYS_ERR     0x3A
#define REG_UNIT_SEL    0x3B
#define REG_OPR_MODE    0x3D
#define REG_PWR_MODE    0x3E
#define REG_SYS_TRIGGER 0x3F
#define REG_TEMP_SOURCE 0x40
#define REG_AXIS_CONFIG 0x41
#define REG_AXIS_SIGN   0x42
#define REG_OFFSETS     0x55 // The calibration profile: 0x55-0x6A

#define SYS_STATUS_ERROR 1 // SYS_STATUS: system error

// After a reset (or power on) the chip answers in 650 ms (datasheet,
// table 0-2, "POR time")
#define BNO055_BOOT_MS     650
#define BNO055_BOOT_MAX_MS 1500

// The simulated Earth's field (µT): horizontal towards magnetic north, and
// downwards, as in Europe
#define SIM_FIELD_NORTH 20.0
#define SIM_FIELD_DOWN  40.0

///////////////////////////////////////////////////////////////////////////////
// The Bosch API's device, and the sensor it works on
//

static std::mutex g_apiMutex;
static struct bno055_t g_dev;
static CBno055 *g_current = NULL;

class CApiScope {
public:
  CApiScope(CBno055 *p, uint8_t address, uint8_t &pageId)
    : m_lock(g_apiMutex)
    , m_pageId(pageId)
  {
    g_current        = p;
    g_dev.dev_addr   = address;
    g_dev.page_id    = pageId;
    g_dev.bus_read   = CBno055::apiRead;
    g_dev.bus_write  = CBno055::apiWrite;
    g_dev.delay_msec = CBno055::apiDelay;
  }
  ~CApiScope(void)
  {
    m_pageId  = g_dev.page_id;
    g_current = NULL;
  }

private:
  std::lock_guard<std::mutex> m_lock;
  uint8_t &m_pageId;
};

// A description of a Bosch API error
static std::string
fmtError(const char *what, int rslt)
{
  char buf[100];
  if (BNO055_E_NULL_PTR == rslt) {
    snprintf(buf, sizeof(buf), "failed in the %s (no device)", what);
  }
  else {
    snprintf(buf, sizeof(buf), "failed in the %s (Bosch API error %d)", what, rslt);
  }
  return buf;
}

///////////////////////////////////////////////////////////////////////////////
// Chip and mode information
//

bool
CBno055::chipFromName(const std::string &name, int &chip)
{
  std::string lower;
  for (char c : name) {
    lower += static_cast<char>(tolower(static_cast<unsigned char>(c)));
  }
  if ("auto" == lower) {
    chip = IMU_CHIP_AUTO;
    return true;
  }
  if ("bno055" == lower) {
    chip = BNO055_CHIP;
    return true;
  }
  return false;
}

const char *
CBno055::chipName(int chip)
{
  return (BNO055_CHIP == chip) ? "BNO055" : "unknown chip";
}

uint8_t
CBno055::defaultAddress(int chip)
{
  (void) chip;
  return BNO055_ADDRESS_LOW;
}

std::vector<uint8_t>
CBno055::autodetectAddresses(void)
{
  return { BNO055_ADDRESS_LOW, BNO055_ADDRESS_HIGH };
}

static const struct {
  const char *name;
  int mode;
} g_modes[] = {
  { "ndof", BNO055_MODE_NDOF }, { "ndof-fmc-off", BNO055_MODE_NDOF_FMC_OFF },
  { "imu", BNO055_MODE_IMU },   { "compass", BNO055_MODE_COMPASS },
  { "m4g", BNO055_MODE_M4G },   { "amg", BNO055_MODE_AMG },
};

bool
CBno055::modeFromName(const std::string &name, int &mode)
{
  std::string lower;
  for (char c : name) {
    lower += static_cast<char>(tolower(static_cast<unsigned char>(c)));
  }
  for (const auto &m : g_modes) {
    if (lower == m.name) {
      mode = m.mode;
      return true;
    }
  }
  return false;
}

const char *
CBno055::modeName(int mode)
{
  for (const auto &m : g_modes) {
    if (mode == m.mode) {
      return m.name;
    }
  }
  return "unknown";
}

bool
CBno055::calibrationFromString(const std::string &str, std::vector<uint8_t> &calibration)
{
  std::string hex;
  for (char c : str) {
    if ((' ' == c) || (':' == c) || (',' == c)) {
      continue; // Separators are allowed
    }
    if (!isxdigit(static_cast<unsigned char>(c))) {
      return false;
    }
    hex += c;
  }
  if ((2 * BNO055_CALIBRATION_SIZE) != hex.size()) {
    return false;
  }
  calibration.clear();
  for (size_t i = 0; i < hex.size(); i += 2) {
    calibration.push_back(static_cast<uint8_t>(strtoul(hex.substr(i, 2).c_str(), NULL, 16)));
  }
  return true;
}

std::string
CBno055::calibrationToString(const std::vector<uint8_t> &calibration)
{
  std::string str;
  char buf[4];
  for (uint8_t b : calibration) {
    snprintf(buf, sizeof(buf), "%02X", b);
    str += buf;
  }
  return str;
}

///////////////////////////////////////////////////////////////////////////////
// Constructor and destructor
//

CBno055::CBno055(void)
{
  m_chip              = BNO055_CHIP;
  m_where.address     = BNO055_ADDRESS_LOW;
  m_bSim              = false;
  m_bOpen             = false;
  m_bInitialized      = false;
  m_settings.mode     = BNO055_MODE_NDOF;
  m_settings.bLinear  = false;
  m_pageId            = 0;
  m_bSimPresent       = false;
  m_simTemperature    = 25;
  m_simHeading        = 0;
  m_simCalibrationSet = false;
  for (int i = 0; i < 3; i++) {
    m_simAccel[i] = 0;
    m_simGyro[i]  = 0;
  }
  memset(m_simRegs, 0, sizeof(m_simRegs));
}

CBno055::~CBno055(void)
{
  close();
}

///////////////////////////////////////////////////////////////////////////////
// create
//

CBno055 *
CBno055::create(const imu_where_t &where, int chip, std::string &errmsg)
{
  if (0 == where.device.rfind(IMU_SPIDEV, 0)) {
    errmsg = "is on SPI: the BNO055 has no SPI, connect it to I2C";
    return NULL;
  }

  // Simulated sensor:
  //   "simulate:<x g>,<y g>,<z g>,<x °/s>,<y °/s>,<z °/s>[,<°C>[,<heading °>]]"
  // It answers at 0x28. "simulate:none" is no sensor: it does not answer.
  if (0 == where.device.rfind(IMU_SIMULATE, 0)) {
    std::string what = where.device.substr(strlen(IMU_SIMULATE));
    bool bPresent    = false;
    double v[8]      = { 0, 0, 0, 0, 0, 0, 25, 0 };

    if ("none" != what) {
      std::vector<std::string> parts;
      size_t start = 0;
      while (true) {
        size_t pos = what.find(',', start);
        parts.push_back(what.substr(start, (std::string::npos == pos) ? std::string::npos : pos - start));
        if (std::string::npos == pos) {
          break;
        }
        start = pos + 1;
      }
      bool ok = (parts.size() >= 6) && (parts.size() <= 8);
      for (size_t i = 0; ok && (i < parts.size()); i++) {
        char *pend = NULL;
        v[i]       = strtod(parts[i].c_str(), &pend);
        ok         = !parts[i].empty() && (NULL != pend) && (0 == *pend);
      }
      for (int i = 0; ok && (i < 3); i++) {
        ok = (fabs(v[i]) <= 16) && (fabs(v[3 + i]) <= 2000);
      }
      ok = ok && (v[6] >= -40) && (v[6] <= 85) && (v[7] >= 0) && (v[7] < 360);
      if (!ok) {
        errmsg =
          "'" + where.device +
          "' is not a simulated sensor (simulate:<x g>,<y g>,<z g>,<x °/s>,<y °/s>,<z °/s>[,<°C>[,<heading °>]], "
          "-16-16 g, -2000-2000 °/s, -40-85 °C and 0-360°, or simulate:none)";
        return NULL;
      }
      bPresent = (BNO055_ADDRESS_LOW == where.address);
    }

    if ((IMU_CHIP_AUTO == chip) && !bPresent) {
      errmsg = IMU_NO_ANSWER;
      return NULL;
    }
    CBno055 *p = new CBno055();
    if (!p->openBus(where, errmsg)) {
      delete p;
      return NULL;
    }
    p->m_bSimPresent = bPresent;
    for (int i = 0; i < 3; i++) {
      p->m_simAccel[i] = v[i];
      p->m_simGyro[i]  = v[3 + i];
    }
    p->m_simTemperature = v[6];
    p->m_simHeading     = v[7];
    p->simReset();
    return p;
  }

  // The chip id tells if it is a BNO055
  if (IMU_CHIP_AUTO == chip) {
    uint8_t id = 0;
    if (!probe(where, id, errmsg)) {
      return NULL;
    }
    if (BNO055_ID != id) {
      char buf[100];
      snprintf(buf, sizeof(buf), "has chip id 0x%02X: it is not a BNO055", id);
      errmsg = buf;
      return NULL;
    }
  }

  CBno055 *p = new CBno055();
  if (!p->openBus(where, errmsg)) {
    delete p;
    return NULL;
  }
  return p;
}

///////////////////////////////////////////////////////////////////////////////
// probe
//

bool
CBno055::probe(const imu_where_t &where, uint8_t &id, std::string &errmsg)
{
  CBno055 sensor;
  if (!sensor.openBus(where, errmsg)) {
    return false;
  }
  // The chip id is on page 0, and the chip may be on page 1: select page 0
  // first. A chip that does not answer the write is not there.
  uint8_t page = 0;
  if ((0 != sensor.busWrite(REG_PAGE_ID, &page, 1)) || (0 != sensor.busRead(REG_CHIP_ID, &id, 1))) {
    errmsg = IMU_NO_ANSWER;
    return false;
  }
  return true;
}

///////////////////////////////////////////////////////////////////////////////
// openBus
//

bool
CBno055::openBus(const imu_where_t &where, std::string &errmsg)
{
  close();
  m_where        = where;
  m_bInitialized = false;
  m_pageId       = 0;

  if (0 == where.device.rfind(IMU_SIMULATE, 0)) {
    m_bSim  = true;
    m_bOpen = true;
    return true;
  }

  m_bSim = false;
  if (!m_i2c.open(where.device, where.address, errmsg)) {
    return false;
  }
  m_bOpen = true;
  return true;
}

///////////////////////////////////////////////////////////////////////////////
// close
//

void
CBno055::close(void)
{
  m_i2c.close();
  m_bOpen        = false;
  m_bInitialized = false;
}

///////////////////////////////////////////////////////////////////////////////
// The bus
//

int8_t
CBno055::busRead(uint8_t reg, uint8_t *pdata, uint32_t len)
{
  if (!m_bOpen || (0 == len)) {
    return -1;
  }
  if (m_bSim) {
    if (!m_bSimPresent) {
      return -1;
    }
    simData();
    uint8_t page = m_simRegs[0][REG_PAGE_ID] & 1;
    for (uint32_t i = 0; i < len; i++) {
      pdata[i] = m_simRegs[page][(reg + i) & 0xFF];
    }
    return 0;
  }
  return m_i2c.writeRead(&reg, 1, pdata, len) ? 0 : -1;
}

int8_t
CBno055::busWrite(uint8_t reg, const uint8_t *pdata, uint32_t len)
{
  if (!m_bOpen || (0 == len)) {
    return -1;
  }
  if (m_bSim) {
    if (!m_bSimPresent) {
      return -1;
    }
    for (uint32_t i = 0; i < len; i++) {
      simWriteReg(static_cast<uint8_t>(reg + i), pdata[i]);
    }
    return 0;
  }
  std::vector<uint8_t> buf(len + 1);
  buf[0] = reg;
  memcpy(buf.data() + 1, pdata, len);
  return m_i2c.write(buf.data(), len + 1) ? 0 : -1;
}

void
CBno055::busDelayMs(uint32_t ms)
{
  if (m_bSim) {
    return; // The simulated sensor is never busy
  }
  std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}

int8_t
CBno055::apiRead(uint8_t devAddr, uint8_t reg, uint8_t *pdata, uint8_t len)
{
  (void) devAddr;
  return (NULL == g_current) ? BNO055_ERROR : g_current->busRead(reg, pdata, len);
}

int8_t
CBno055::apiWrite(uint8_t devAddr, uint8_t reg, uint8_t *pdata, uint8_t len)
{
  (void) devAddr;
  return (NULL == g_current) ? BNO055_ERROR : g_current->busWrite(reg, pdata, len);
}

void
CBno055::apiDelay(uint32_t ms)
{
  if (NULL != g_current) {
    g_current->busDelayMs(ms);
  }
}

///////////////////////////////////////////////////////////////////////////////
// waitForBoot
//

bool
CBno055::waitForBoot(void)
{
  // The chip does not answer while it starts
  busDelayMs(BNO055_BOOT_MS);
  for (int ms = BNO055_BOOT_MS; ms <= BNO055_BOOT_MAX_MS; ms += 50) {
    uint8_t id   = 0;
    uint8_t page = 0;
    if ((0 == busWrite(REG_PAGE_ID, &page, 1)) && (0 == busRead(REG_CHIP_ID, &id, 1)) && (BNO055_ID == id)) {
      m_pageId = 0;
      return true;
    }
    busDelayMs(50);
  }
  return false;
}

///////////////////////////////////////////////////////////////////////////////
// init
//

bool
CBno055::init(const imu_settings_t &settings, std::string &errmsg)
{
  m_bInitialized = false;
  if (!m_bOpen) {
    errmsg = "is not open";
    return false;
  }
  if (!settings.calibration.empty() && (BNO055_CALIBRATION_SIZE != settings.calibration.size())) {
    errmsg = "has a calibration profile of the wrong size";
    return false;
  }

  CApiScope scope(this, m_where.address, m_pageId);

  // Selects page 0 and reads the chip and revision ids
  int8_t rslt = bno055_init(&g_dev);
  if (BNO055_SUCCESS != rslt) {
    errmsg = IMU_NO_ANSWER;
    return false;
  }
  if (BNO055_ID != g_dev.chip_id) {
    // It may be starting (after power on)
    if (!waitForBoot()) {
      char buf[100];
      snprintf(buf, sizeof(buf), "has chip id 0x%02X: it is not a BNO055", g_dev.chip_id);
      errmsg = buf;
      return false;
    }
  }

  // Reset, so that the chip starts from its defaults (in config mode)
  rslt = bno055_set_sys_rst(BNO055_BIT_ENABLE);
  if (BNO055_SUCCESS != rslt) {
    errmsg = fmtError("reset", rslt);
    return false;
  }
  g_dev.page_id = 0; // A reset selects page 0
  if (!waitForBoot()) {
    errmsg = "did not start after the reset";
    return false;
  }
  rslt = bno055_init(&g_dev);
  if ((BNO055_SUCCESS != rslt) || (BNO055_ID != g_dev.chip_id)) {
    errmsg = fmtError("init", rslt);
    return false;
  }

  // In config mode: normal power, units m/s², °/s, degree and °C, and the
  // Windows orientation format (pitch -180-180°, roll -90-90°)
  rslt = bno055_set_power_mode(BNO055_POWER_MODE_NORMAL);
  rslt += bno055_set_accel_unit(BNO055_ACCEL_UNIT_MSQ);
  rslt += bno055_set_gyro_unit(BNO055_GYRO_UNIT_DPS);
  rslt += bno055_set_euler_unit(BNO055_EULER_UNIT_DEG);
  rslt += bno055_set_temp_unit(BNO055_TEMP_UNIT_CELSIUS);
  rslt += bno055_set_data_output_format(0);
  if (BNO055_SUCCESS != rslt) {
    errmsg = fmtError("configuration", rslt);
    return false;
  }

  // The calibration profile: offsets x, y and z of the accelerometer, the
  // magnetometer and the gyroscope, then the radius of the accelerometer
  // and the magnetometer, each LSB first (the order of the registers)
  if (!settings.calibration.empty()) {
    const std::vector<uint8_t> &c = settings.calibration;
    auto get16                    = [&](int i) -> s16 {
      return static_cast<s16>(static_cast<uint16_t>(c[2 * i]) | (static_cast<uint16_t>(c[2 * i + 1]) << 8));
    };
    struct bno055_accel_offset_t accel = { get16(0), get16(1), get16(2), get16(9) };
    struct bno055_mag_offset_t mag     = { get16(3), get16(4), get16(5), get16(10) };
    struct bno055_gyro_offset_t gyro   = { get16(6), get16(7), get16(8) };
    rslt                               = bno055_write_accel_offset(&accel);
    rslt += bno055_write_mag_offset(&mag);
    rslt += bno055_write_gyro_offset(&gyro);
    if (BNO055_SUCCESS != rslt) {
      errmsg = fmtError("calibration profile", rslt);
      return false;
    }
  }

  // Measure (and fuse)
  rslt = bno055_set_operation_mode(static_cast<u8>(settings.mode));
  if (BNO055_SUCCESS != rslt) {
    errmsg = fmtError("operation mode", rslt);
    return false;
  }

  m_settings     = settings;
  m_bInitialized = true;
  return true;
}

///////////////////////////////////////////////////////////////////////////////
// readData
//

bool
CBno055::readData(imu_data_t &data)
{
  memset(&data, 0, sizeof(data));
  if (!m_bInitialized) {
    return false;
  }
  CApiScope scope(this, m_where.address, m_pageId);

  // A chip that has been reset (a power dip) is back in config mode, and
  // one with a system error has stopped
  u8 mode   = 0;
  u8 status = 0;
  if ((BNO055_SUCCESS != bno055_get_operation_mode(&mode)) || (mode != m_settings.mode) ||
      (BNO055_SUCCESS != bno055_get_sys_stat_code(&status)) || (SYS_STATUS_ERROR == status)) {
    return false;
  }

  int mo = m_settings.mode;
  if (m_settings.bLinear && isFusionMode(mo)) {
    struct bno055_linear_accel_double_t a;
    if (BNO055_SUCCESS != bno055_convert_double_linear_accel_xyz_msq(&a)) {
      return false;
    }
    data.ax = a.x;
    data.ay = a.y;
    data.az = a.z;
  }
  else {
    struct bno055_accel_double_t a;
    if (BNO055_SUCCESS != bno055_convert_double_accel_xyz_msq(&a)) {
      return false;
    }
    data.ax = a.x;
    data.ay = a.y;
    data.az = a.z;
  }

  if (modeHasGyro(mo)) {
    struct bno055_gyro_double_t g;
    if (BNO055_SUCCESS != bno055_convert_double_gyro_xyz_dps(&g)) {
      return false;
    }
    data.bGyro = true;
    data.gx    = g.x;
    data.gy    = g.y;
    data.gz    = g.z;
  }

  if (modeHasMag(mo)) {
    struct bno055_mag_double_t m;
    if (BNO055_SUCCESS != bno055_convert_double_mag_xyz_uT(&m)) {
      return false;
    }
    data.bMag = true;
    data.mx   = m.x;
    data.my   = m.y;
    data.mz   = m.z;
  }

  if (isFusionMode(mo)) {
    struct bno055_euler_double_t e;
    if (BNO055_SUCCESS != bno055_convert_double_euler_hpr_deg(&e)) {
      return false;
    }
    data.bEuler  = true;
    data.heading = e.h;
    data.roll    = e.r;
    data.pitch   = e.p;
  }

  double t = 0;
  if (BNO055_SUCCESS != bno055_convert_double_temp_celsius(&t)) {
    return false;
  }
  data.bTemperature = true;
  data.temperature  = t;

  u8 calib = 0;
  if (BNO055_SUCCESS != bno055_read_register(REG_CALIB_STAT, &calib, 1)) {
    return false;
  }
  data.calibration = calib;
  return true;
}

///////////////////////////////////////////////////////////////////////////////
// readCalibration
//

bool
CBno055::readCalibration(std::vector<uint8_t> &calibration)
{
  calibration.clear();
  if (!m_bInitialized) {
    return false;
  }
  CApiScope scope(this, m_where.address, m_pageId);

  // The offsets are read in config mode (the API switches to it)
  struct bno055_accel_offset_t accel;
  struct bno055_mag_offset_t mag;
  struct bno055_gyro_offset_t gyro;
  int8_t rslt = bno055_read_accel_offset(&accel);
  rslt += bno055_read_mag_offset(&mag);
  rslt += bno055_read_gyro_offset(&gyro);
  rslt += bno055_set_operation_mode(static_cast<u8>(m_settings.mode));
  if (BNO055_SUCCESS != rslt) {
    m_bInitialized = false; // Set it up again
    return false;
  }

  const s16 values[11] = { accel.x, accel.y, accel.z, mag.x, mag.y, mag.z, gyro.x, gyro.y, gyro.z, accel.r, mag.r };
  for (s16 v : values) {
    calibration.push_back(static_cast<uint8_t>(static_cast<uint16_t>(v) & 0xFF));
    calibration.push_back(static_cast<uint8_t>((static_cast<uint16_t>(v) >> 8) & 0xFF));
  }
  return true;
}

///////////////////////////////////////////////////////////////////////////////
// Simulated sensor
//
// The registers Bosch's code uses: the ids, the page, the operation and
// power modes, the reset, the units, the calibration profile and the data,
// which come from the acceleration, angular rate, temperature and heading
// the sensor was given. The chip is still, so the gravity is the
// acceleration and the linear acceleration is 0. The magnetic field is the
// Earth's (SIM_FIELD_NORTH and SIM_FIELD_DOWN) at the heading.
//

void
CBno055::simReset(void)
{
  memset(m_simRegs, 0, sizeof(m_simRegs));
  uint8_t *p0          = m_simRegs[0];
  p0[REG_CHIP_ID]      = BNO055_ID;
  p0[0x01]             = 0xFB; // ACC_ID
  p0[0x02]             = 0x32; // MAG_ID
  p0[0x03]             = 0x0F; // GYR_ID
  p0[0x04]             = 0x11; // SW_REV_ID (3.11)
  p0[0x05]             = 0x03;
  p0[0x06]             = 0x15; // BL_REV_ID
  p0[REG_ST_RESULT]    = 0x0F; // All self tests passed
  p0[REG_UNIT_SEL]     = 0x80; // Android orientation format
  p0[REG_AXIS_CONFIG]  = 0x24;
  p0[REG_OFFSETS + 18] = 0xE8; // Accelerometer radius 1000
  p0[REG_OFFSETS + 19] = 0x03;
  p0[REG_OFFSETS + 20] = 0xE0; // Magnetometer radius 480
  p0[REG_OFFSETS + 21] = 0x01;
  m_simRegs[1][0x08]   = 0x0D; // ACC_Config: 4 g
  m_simCalibrationSet  = false;
}

void
CBno055::simWriteReg(uint8_t reg, uint8_t value)
{
  uint8_t *p0 = m_simRegs[0];
  if (REG_PAGE_ID == reg) {
    m_simRegs[0][REG_PAGE_ID] = m_simRegs[1][REG_PAGE_ID] = value & 1;
    return;
  }
  if (1 == (p0[REG_PAGE_ID] & 1)) {
    if (reg >= 0x08) {
      m_simRegs[1][reg] = value; // The sensor configurations (not used)
    }
    return;
  }

  bool bConfig = (0 == (p0[REG_OPR_MODE] & 0x0F));
  switch (reg) {
    case REG_OPR_MODE:
      p0[REG_OPR_MODE] = value & 0x0F;
      // Idle in config mode, else the fusion algorithm or the sensors run
      p0[REG_SYS_STATUS] = (0 == (value & 0x0F)) ? 0 : (((value & 0x0F) >= BNO055_MODE_IMU) ? 5 : 6);
      return;
    case REG_SYS_TRIGGER:
      if (value & 0x20) {
        simReset(); // RST_SYS
      }
      return;
    case REG_UNIT_SEL:
    case REG_PWR_MODE:
    case REG_TEMP_SOURCE:
    case REG_AXIS_CONFIG:
    case REG_AXIS_SIGN:
      if (bConfig) {
        p0[reg] = value;
      }
      return;
    default:
      if ((reg >= REG_OFFSETS) && (reg < REG_OFFSETS + BNO055_CALIBRATION_SIZE) && bConfig) {
        p0[reg]             = value;
        m_simCalibrationSet = true;
      }
      return; // The others are read-only
  }
}

void
CBno055::simPut16(uint8_t reg, double value)
{
  long v                                      = lround(value);
  v                                           = (v > 32767) ? 32767 : ((v < -32768) ? -32768 : v);
  m_simRegs[0][reg]                           = static_cast<uint8_t>(v & 0xFF);
  m_simRegs[0][static_cast<uint8_t>(reg + 1)] = static_cast<uint8_t>((v >> 8) & 0xFF);
}

void
CBno055::simData(void)
{
  uint8_t *p0 = m_simRegs[0];
  int mode    = p0[REG_OPR_MODE] & 0x0F;
  for (int reg = REG_ACC_DATA; reg <= REG_CALIB_STAT; reg++) {
    p0[reg] = 0;
  }
  if (0 == mode) {
    return; // No data in config mode
  }
  uint8_t unit = p0[REG_UNIT_SEL];

  // Acceleration (and gravity): 100 LSB per m/s², or 1 LSB per mg. The
  // range is 4 g.
  double a[3];
  for (int i = 0; i < 3; i++) {
    a[i] = (m_simAccel[i] > 4) ? 4 : ((m_simAccel[i] < -4) ? -4 : m_simAccel[i]);
  }
  for (int i = 0; i < 3; i++) {
    double counts = (unit & 0x01) ? a[i] * 1000 : a[i] * IMU_G * 100;
    simPut16(static_cast<uint8_t>(REG_ACC_DATA + 2 * i), counts);
    if (isFusionMode(mode)) {
      simPut16(static_cast<uint8_t>(REG_GRV_DATA + 2 * i), counts);
    }
  }

  // Angular rate: 16 LSB per °/s, or 900 LSB per rad/s
  if (modeHasGyro(mode)) {
    for (int i = 0; i < 3; i++) {
      double g = (m_simGyro[i] > 2000) ? 2000 : ((m_simGyro[i] < -2000) ? -2000 : m_simGyro[i]);
      simPut16(static_cast<uint8_t>(REG_GYR_DATA + 2 * i), (unit & 0x02) ? g * M_PI / 180 * 900 : g * 16);
    }
  }

  // The magnetic field (16 LSB per µT) in the chip's axes: d is down, f the
  // direction of x along the ground (of y if x is vertical), r to its
  // right, and north is at the heading (clockwise from north) from f
  double g    = sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
  double d[3] = { 0, 0, -1 };
  if (g > 0.1) {
    for (int i = 0; i < 3; i++) {
      d[i] = -a[i] / g;
    }
  }
  double f[3]  = { 1 - d[0] * d[0], -d[0] * d[1], -d[0] * d[2] };
  double fnorm = sqrt(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
  if (fnorm < 1e-6) {
    f[0]  = -d[1] * d[0];
    f[1]  = 1 - d[1] * d[1];
    f[2]  = -d[1] * d[2];
    fnorm = sqrt(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
  }
  for (int i = 0; i < 3; i++) {
    f[i] /= fnorm;
  }
  double r[3] = { d[1] * f[2] - d[2] * f[1], d[2] * f[0] - d[0] * f[2], d[0] * f[1] - d[1] * f[0] };
  double h    = m_simHeading * M_PI / 180;
  if (modeHasMag(mode)) {
    for (int i = 0; i < 3; i++) {
      double north = cos(h) * f[i] - sin(h) * r[i];
      simPut16(static_cast<uint8_t>(REG_MAG_DATA + 2 * i), (SIM_FIELD_NORTH * north + SIM_FIELD_DOWN * d[i]) * 16);
    }
  }

  // The orientation (16 LSB per degree, or 900 per radian): the heading
  // given, the roll (-90-90°) and the pitch (-180-180°) of the gravity
  if (isFusionMode(mode)) {
    double roll  = atan2(a[0], sqrt(a[1] * a[1] + a[2] * a[2])) * 180 / M_PI;
    double pitch = atan2(a[1], a[2]) * 180 / M_PI;
    double scale = (unit & 0x04) ? 900 * M_PI / 180 : 16;
    simPut16(REG_EUL_DATA, m_simHeading * scale);
    simPut16(REG_EUL_DATA + 2, roll * scale);
    simPut16(REG_EUL_DATA + 4, pitch * scale);
  }

  // Temperature: 1 LSB per °C, or 2 per °F
  long t       = lround((unit & 0x10) ? (m_simTemperature * 9 / 5 + 32) * 2 : m_simTemperature);
  t            = (t > 127) ? 127 : ((t < -128) ? -128 : t);
  p0[REG_TEMP] = static_cast<uint8_t>(static_cast<int8_t>(t));

  // All calibrated with a calibration profile; else the gyroscope and the
  // accelerometer (a still chip), not the magnetometer or the system
  p0[REG_CALIB_STAT] = m_simCalibrationSet ? 0xFF : 0x3C;
}
