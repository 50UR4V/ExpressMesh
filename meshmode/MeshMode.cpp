#if defined(MESH_MODE)
#include "MeshMode.h"
#include <SPI.h>
#include "MyMesh.h"
#include "NimBLESerial.h"
#include "PowerStep.h"
#include "common.h"
#include <driver/pcnt.h>
#ifndef MESH_AUTO_MS
#define MESH_AUTO_MS 10000 // shorter than the 60s ELRS auto-WiFi
#endif
extern bool webserverPreventAutoStart; // set by ELRS the moment a handset is heard
RTC_NOINIT_ATTR uint32_t _rtc_backup_time, _rtc_backup_magic, meshRequest;
static constexpr uint32_t MAGIC = 0x4D455348;
void ESP32Board::powerOff() { esp_restart(); }
bool ESP32Board::startOTAUpdate(const char *, char *) { return false; }

// Output power comes from the module's own ELRS hardware layout, applied the way ELRS applies it
template <class Floor> static PowerStep pickPower(int dbm, int fixedChip, Floor floor) {
#if defined(MESH_TEST)
  if (dbm > 10) dbm = 10; // bench build: hard cap on the request, whatever the app or saved settings ask for
#endif
  const int pa = hardware_pin(HARDWARE_power_apc2);
  const bool dac = pa >= 0 && hardware_int(HARDWARE_power_control) == 3;
  const PowerStep p = powerStep(dbm, {hardware_i16_array(HARDWARE_power_values), hardware_i16_array(HARDWARE_power_values2),
    hardware_int(HARDWARE_power_values_count), hardware_int(HARDWARE_power_min), dac, fixedChip}, floor);
  MESH_DEBUG_PRINTLN("power: asked %d dBm, step %d dBm, chip %d, DAC %d%s", dbm, p.total, p.chip, p.dac, p.below ? ", below the calibrated range" : "");
  if (p.dac >= 0) dacWrite(pa, p.dac); // held, as in ELRS: on some modules a lower voltage means more gain
  return p; }

#if defined(RADIO_SX127X)
class ModuleRadio : public CustomSX1276 {
public: using CustomSX1276::CustomSX1276;
  int16_t setOutputPower(int8_t dbm) override { // layouts hold raw PA_CONFIG values, which RadioLib's own function cannot set
    const bool rfo = hardware_flag(HARDWARE_radio_rfo_hf);
    const PowerStep p = pickPower(dbm, rfo ? 0x00 : 0x70, [](int chip) { return chip & 0x70; });
    Module *m = getMod();
    int16_t st = standby();
    st |= m->SPIsetRegValue(RADIOLIB_SX127X_REG_PA_CONFIG, (rfo ? 0x00 : 0x80) | (p.chip & 0x7F), 7, 0);
    st |= m->SPIsetRegValue(RADIOLIB_SX1278_REG_PA_DAC, RADIOLIB_SX127X_PA_BOOST_OFF, 2, 0);
    st |= m->SPIsetRegValue(RADIOLIB_SX127X_REG_OCP, 0x20 | 0x12, 5, 0); // 150 mA, as in ELRS
    return st; } };
#else
class ModuleRadio : public CustomLR1121 { int8_t want = 0; bool wantSet = false;
public: using CustomLR1121::CustomLR1121;
  int16_t setOutputPower(int8_t dbm) override {
    want = dbm; wantSet = true;
    const PowerStep p = pickPower(dbm, 0, [](int) { return -17; }); // -17 dBm is the lowest the low-power amplifier accepts
    int16_t st = CustomLR1121::setOutputPower(p.chip);
    // Some modules' lowest step is above the mesh limit: also use the chip amplifier's lowest duty cycle
    if (st == RADIOLIB_ERR_NONE && p.below) st = LR11x0::setOutputPower(p.chip, 0, 0, 0x00, 0x07, 0x02);
    return st; }
  // CustomLR1121 re-applies the chip level here, which setOutputPower() above would misread as a total and drop to minimum
  int16_t setFrequency(float freq) override {
    MESH_DEBUG_PRINTLN("frequency: %.3f MHz", freq);
    int16_t st = LR1121::setFrequency(freq);
    return st == RADIOLIB_ERR_NONE && wantSet ? setOutputPower(want) : st; } };
#endif

// storage only: nothing is constructed unless mesh mode runs
alignas(8) static uint8_t mb[sizeof(MeshBoard)], md[sizeof(RadioWrapper)], mc[sizeof(ESP32RTCClock)], ms[sizeof(SensorManager)];
MeshBoard &board = *reinterpret_cast<MeshBoard *>(mb);
RadioWrapper &radio_driver = *reinterpret_cast<RadioWrapper *>(md);
ESP32RTCClock &rtc_clock = *reinterpret_cast<ESP32RTCClock *>(mc);
SensorManager &sensors = *reinterpret_cast<SensorManager *>(ms);
static ModuleRadio *radio;
mesh::LocalIdentity radio_new_identity() { RadioNoiseListener r(*radio); return mesh::LocalIdentity(&r); }

static constexpr uint32_t STAY = 0x454C5253;
static bool stayElrs; // user left mesh mode by button: do not bounce straight back
bool MeshMode::requested() {
  // Only a deliberate software restart counts. Power-on, brownout, crash and watchdog resets always start ELRS.
  const uint32_t req = esp_reset_reason() == ESP_RST_SW ? meshRequest : 0;
  meshRequest = 0; stayElrs = req == STAY;
  return req == MAGIC; }
void MeshMode::reboot() { meshRequest = MAGIC; esp_restart(); }

static int autoStart() { return stayElrs ? DURATION_NEVER : MESH_AUTO_MS; }
static int autoEvent() { return DURATION_IGNORE; }
static int autoTimeout() {
  if (!webserverPreventAutoStart && connectionState == noCrossfire) MeshMode::reboot();
  return DURATION_NEVER; }
device_t MeshMode_device = {.initialize = nullptr, .start = autoStart, .event = autoEvent, .timeout = autoTimeout};

// Counts edges on the CRSF pin in hardware; a talking handset sends us back to ELRS.
static void crsfWatchBegin(int pin) {
  pcnt_config_t c = {}; c.pulse_gpio_num = pin; c.ctrl_gpio_num = PCNT_PIN_NOT_USED; c.lctrl_mode = c.hctrl_mode = PCNT_MODE_KEEP;
  c.pos_mode = PCNT_COUNT_INC; c.neg_mode = PCNT_COUNT_DIS; c.counter_h_lim = 32767; c.unit = PCNT_UNIT_0; c.channel = PCNT_CHANNEL_0;
  pcnt_unit_config(&c); gpio_set_pull_mode((gpio_num_t)pin, GPIO_PULLDOWN_ONLY);
  pcnt_counter_pause(PCNT_UNIT_0); pcnt_counter_clear(PCNT_UNIT_0); pcnt_counter_resume(PCNT_UNIT_0); }
static bool crsfActive() { // two busy 100ms windows in a row
  static uint32_t t; static uint8_t hits; if (millis() - t < 100) return false; t = millis();
  int16_t n = 0; pcnt_get_counter_value(PCNT_UNIT_0, &n); pcnt_counter_clear(PCNT_UNIT_0);
  hits = n > 200 ? hits + 1 : 0; return hits >= 2; }

static void die() { delay(2000); esp_restart(); }
static ModuleRadio *startRadio() {
  const int nss = hardware_pin(HARDWARE_radio_nss), rst = hardware_pin(HARDWARE_radio_rst), dio1 = hardware_pin(HARDWARE_radio_dio1);
  SPI.begin(hardware_pin(HARDWARE_radio_sck), hardware_pin(HARDWARE_radio_miso), hardware_pin(HARDWARE_radio_mosi));
#if defined(RADIO_SX127X)
  auto mod = new Module(nss, hardware_pin(HARDWARE_radio_dio0), rst, dio1 >= 0 ? dio1 : RADIOLIB_NC, SPI);
  auto r = new ModuleRadio(mod);
  const int rxen = hardware_pin(HARDWARE_power_rxen), txen = hardware_pin(HARDWARE_power_txen);
  mod->setRfSwitchPins(rxen >= 0 ? rxen : RADIOLIB_NC, txen >= 0 ? txen : RADIOLIB_NC);
  const int16_t st = r->begin(LORA_FREQ, LORA_BW, LORA_SF, LORA_CR, RADIOLIB_SX127X_SYNC_WORD, 10, 16, 0);
  MESH_DEBUG_PRINTLN("SX127x begin: %d", st);
  if (st != RADIOLIB_ERR_NONE) die();
  r->setCRC(true); r->explicitHeader();
#else
  auto r = new ModuleRadio(new Module(nss, dio1, rst, hardware_pin(HARDWARE_radio_busy), SPI));
  // ELRS loads LR1121 firmware F3.0104, which reports device type 0xF3. RadioLib only accepts 0x03, so try both.
  int16_t st = RADIOLIB_ERR_CHIP_NOT_FOUND;
  for (uint8_t type : {(uint8_t)0xF3, (uint8_t)RADIOLIB_LR11X0_DEVICE_LR1121}) {
    r->chipType = type;
    st = r->begin(LORA_FREQ, LORA_BW, LORA_SF, LORA_CR, RADIOLIB_LR11X0_LORA_SYNC_WORD_PRIVATE, 10, 16, 0);
    MESH_DEBUG_PRINTLN("LR1121 begin, device type 0x%02X: %d", type, st);
    if (st != RADIOLIB_ERR_CHIP_NOT_FOUND) break;
  }
  r->chipType = RADIOLIB_LR11X0_DEVICE_LR1121; // RadioLib branches on this later
  if (st != RADIOLIB_ERR_NONE) die();
  r->setCRC(2); r->explicitHeader();
  // Antenna switch: the layout's own table if it has one, otherwise the ELRS default. One bit per pin, DIO5 first.
  static const uint16_t standard[8] = {0x0F, 0, 0x04, 0x08, 0x08, 0x02, 0, 0x01}; // enable, standby, RX, TX, TX HP, TX HF, unused, WiFi
  const uint16_t *sw = hardware_int(HARDWARE_radio_rfsw_ctrl_count) == 8 ? hardware_u16_array(HARDWARE_radio_rfsw_ctrl) : standard;
  static uint32_t dio[Module::RFSWITCH_MAX_PINS] = {RADIOLIB_LR11X0_DIO5, RADIOLIB_LR11X0_DIO6, RADIOLIB_LR11X0_DIO7, RADIOLIB_LR11X0_DIO8, RADIOLIB_LR11X0_DIO10};
  static Module::RfSwitchMode_t tab[] = {{LR11x0::MODE_STBY, {}}, {LR11x0::MODE_RX, {}}, {LR11x0::MODE_TX, {}}, {LR11x0::MODE_TX_HP, {}},
    {LR11x0::MODE_TX_HF, {}}, {LR11x0::MODE_GNSS, {}}, {LR11x0::MODE_WIFI, {}}, END_OF_MODE_TABLE};
  for (int pin = 0; pin < 5; pin++) {
    if (!(sw[0] >> pin & 1)) { dio[pin] = RADIOLIB_NC; continue; }
    for (int mode = 0; mode < 7; mode++) tab[mode].values[pin] = sw[mode + 1] >> pin & 1;
  }
  r->setRfSwitchTable(dio, tab);
#endif
  return r; }

void MeshMode::run() {
#if defined(MESH_TEST)
  Serial.begin(460800, SERIAL_8N1, 3, 1); // USB serial on UART0. Never the CRSF pin (GPIO4 on the Nomad).
  Serial.println("\nMesh mode, TEST BUILD");
#endif
  for (auto pin : {HARDWARE_radio_nss_2, HARDWARE_misc_fan_en, HARDWARE_misc_fan_pwm, HARDWARE_power_enable})
    if (hardware_pin(pin) >= 0) { pinMode(hardware_pin(pin), OUTPUT); digitalWrite(hardware_pin(pin), HIGH); }
  new (mb) MeshBoard();
  new (mc) ESP32RTCClock(); new (ms) SensorManager(); rtc_clock.begin();
  radio = startRadio();
  new (md) RadioWrapper(*radio, board);
  auto rng = new StdRNG(); rng->begin(radio_driver.getRngSeed());
  auto store = new DataStore(SPIFFS, rtc_clock); store->begin();
  auto m = new MyMesh(radio_driver, *rng, rtc_clock, *new SimpleMeshTables(), *store);
  m->begin();
  const uint32_t pin = m->getNodePrefs()->ble_pin ? m->getNodePrefs()->ble_pin : 123456; m->setBLEPin(pin);
  char name[48]; snprintf(name, sizeof name, "MeshCore-%s", m->getNodePrefs()->node_name);
  auto ble = new NimBLESerial(); ble->begin(name, pin); m->startInterface(*ble);
  const int crsf = hardware_pin(HARDWARE_serial_rx), btn = hardware_pin(HARDWARE_button), led = hardware_pin(HARDWARE_led_rgb);
  if (crsf >= 0) crsfWatchBegin(crsf);
  if (btn >= 0) pinMode(btn, INPUT_PULLUP);
  uint32_t held = 0, ledAt = 0;
  for (;;) {
    m->loop(); rtc_clock.tick();
    const uint32_t now = millis();
    if (crsf >= 0 && crsfActive()) { MESH_DEBUG_PRINTLN("CRSF seen, back to ELRS"); esp_restart(); }                       // radio attached: ELRS
    if (btn >= 0 && digitalRead(btn) == LOW) {                          // hold 3s: ELRS and its WiFi page
      if (!held) held = now | 1; else if (now - held > 3000) { meshRequest = STAY; esp_restart(); }
    } else held = 0;
    if (led >= 0 && now - ledAt > 250) { ledAt = now;                   // green: app connected, blue blink: waiting
      const bool c = ble->isConnected(); neopixelWrite(led, 0, c ? 16 : 0, !c && (now / 1000) % 2 ? 24 : 0); }
    delay(1);
  }
}

__attribute__((used)) extern const uint32_t meshObjectBytes[] = {sizeof(MyMesh), sizeof(SimpleMeshTables), sizeof(DataStore)};
#endif
