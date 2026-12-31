#if defined(MESH_MODE)
#include "MeshMode.h"
#include <SPI.h>
#include "MyMesh.h"
#include "NimBLESerial.h"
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

// {total dBm, chip dBm, DAC} from the ELRS hardware layout (power_values / power_values2)
class NomadRadio : public CustomLR1121 { MeshBoard &b; int8_t want = 0; bool wantSet = false;
public: NomadRadio(Module *m, MeshBoard &bd) : CustomLR1121(m), b(bd) {}
  int16_t setOutputPower(int8_t dbm) override {
#if defined(MESH_TEST)
    if (dbm > 10) dbm = 10; // bench build: hard cap, whatever the app or saved settings ask for
#endif
    want = dbm; wantSet = true;
    static const int8_t total[] = {10, 14, 17, 20, 24, 27, 30};
    int n = hardware_int(HARDWARE_power_values_count), i = 0; if (n > 7) n = 7;
    while (i + 1 < n && total[i + 1] <= dbm) i++;     // round down, never above the table
    b.paLevel = hardware_i16_array(HARDWARE_power_values)[i];
    MESH_DEBUG_PRINTLN("power: asked %d dBm, step %d dBm, chip %d dBm, DAC %u", dbm, total[i], hardware_i16_array(HARDWARE_power_values2)[i], b.paLevel);
    return CustomLR1121::setOutputPower(hardware_i16_array(HARDWARE_power_values2)[i]); }
  // CustomLR1121 re-applies the chip level here, which setOutputPower() above would misread as a total and drop to minimum
  int16_t setFrequency(float freq) override {
    MESH_DEBUG_PRINTLN("frequency: %.3f MHz", freq);
    int16_t st = LR1121::setFrequency(freq);
    return st == RADIOLIB_ERR_NONE && wantSet ? setOutputPower(want) : st; } };

// storage only: nothing is constructed unless mesh mode runs
alignas(8) static uint8_t mb[sizeof(MeshBoard)], md[sizeof(CustomLR1121Wrapper)], mc[sizeof(ESP32RTCClock)], ms[sizeof(SensorManager)];
MeshBoard &board = *reinterpret_cast<MeshBoard *>(mb);
CustomLR1121Wrapper &radio_driver = *reinterpret_cast<CustomLR1121Wrapper *>(md);
ESP32RTCClock &rtc_clock = *reinterpret_cast<ESP32RTCClock *>(mc);
SensorManager &sensors = *reinterpret_cast<SensorManager *>(ms);
static NomadRadio *radio;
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
device_t MeshMode_device = {.initialize = nullptr, .start = autoStart, .event = autoEvent, .timeout = autoTimeout, .subscribe = EVENT_NONE};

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
void MeshMode::run() {
#if defined(MESH_TEST)
  Serial.begin(460800, SERIAL_8N1, 3, 1); // USB serial on UART0. Never GPIO4, that is the CRSF pin.
  Serial.println("\nMesh mode, 10 mW TEST BUILD");
#endif
  const int nss2 = hardware_pin(HARDWARE_radio_nss_2), fan = hardware_pin(HARDWARE_misc_fan_en), pa = hardware_pin(HARDWARE_power_apc2);
  if (nss2 >= 0) { pinMode(nss2, OUTPUT); digitalWrite(nss2, HIGH); }
  if (fan >= 0) { pinMode(fan, OUTPUT); digitalWrite(fan, HIGH); }
  new (mb) MeshBoard(); board.paPin = pa; if (pa >= 0) dacWrite(pa, 0);
  new (mc) ESP32RTCClock(); new (ms) SensorManager(); rtc_clock.begin();
  SPI.begin(hardware_pin(HARDWARE_radio_sck), hardware_pin(HARDWARE_radio_miso), hardware_pin(HARDWARE_radio_mosi));
  radio = new NomadRadio(new Module(hardware_pin(HARDWARE_radio_nss), hardware_pin(HARDWARE_radio_dio1), hardware_pin(HARDWARE_radio_rst), hardware_pin(HARDWARE_radio_busy), SPI), board);
  new (md) CustomLR1121Wrapper(*radio, board);
  static const uint32_t dio[Module::RFSWITCH_MAX_PINS] = {RADIOLIB_LR11X0_DIO5, RADIOLIB_LR11X0_DIO6, RADIOLIB_LR11X0_DIO7, RADIOLIB_LR11X0_DIO8, RADIOLIB_NC};
  static const Module::RfSwitchMode_t tab[] = {{LR11x0::MODE_STBY,{0,0,0,0}},{LR11x0::MODE_RX,{0,0,1,0}},{LR11x0::MODE_TX,{0,0,0,1}},{LR11x0::MODE_TX_HP,{0,0,0,1}},{LR11x0::MODE_TX_HF,{0,1,0,0}},{LR11x0::MODE_GNSS,{0,0,0,0}},{LR11x0::MODE_WIFI,{1,0,0,0}},END_OF_MODE_TABLE};
  // ELRS loads LR1121 firmware F3.0104, which reports device type 0xF3. RadioLib only accepts 0x03, so try both.
  int16_t st = RADIOLIB_ERR_CHIP_NOT_FOUND;
  for (uint8_t type : {(uint8_t)0xF3, (uint8_t)RADIOLIB_LR11X0_DEVICE_LR1121}) {
    radio->chipType = type;
    st = radio->begin(LORA_FREQ, LORA_BW, LORA_SF, LORA_CR, RADIOLIB_LR11X0_LORA_SYNC_WORD_PRIVATE, 10, 16, 0);
    MESH_DEBUG_PRINTLN("LR1121 begin, device type 0x%02X: %d", type, st);
    if (st != RADIOLIB_ERR_CHIP_NOT_FOUND) break;
  }
  radio->chipType = RADIOLIB_LR11X0_DEVICE_LR1121; // RadioLib branches on this later
  if (st != RADIOLIB_ERR_NONE) die();
  radio->setCRC(2); radio->explicitHeader(); radio->setRfSwitchTable(dio, tab);
  auto rng = new StdRNG(); rng->begin(radio_driver.getRngSeed());
  auto store = new DataStore(LittleFS, rtc_clock); store->begin();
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
