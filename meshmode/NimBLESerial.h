#pragma once
#include <helpers/BaseSerialInterface.h>
#include <NimBLEDevice.h>
#include <freertos/queue.h>
class NimBLESerial : public BaseSerialInterface, NimBLEServerCallbacks, NimBLECharacteristicCallbacks {
  struct Frame { uint8_t len; uint8_t buf[MAX_FRAME_SIZE]; };
  QueueHandle_t rx, tx; NimBLECharacteristic *txc = nullptr;
  volatile bool authed = false, on = false; uint32_t pin = 0, last = 0;
#if MESH_ELRS >= 4 // NimBLE 2.x
  uint32_t onPassKeyDisplay() override { return pin; }
  void onAuthenticationComplete(NimBLEConnInfo &i) override {
    authed = i.isEncrypted() && i.isAuthenticated();
    if (!authed) NimBLEDevice::getServer()->disconnect(i.getConnHandle()); }
  void onDisconnect(NimBLEServer *, NimBLEConnInfo &, int) override { closed(); }
  void onWrite(NimBLECharacteristic *c, NimBLEConnInfo &) override { received(c); }
#else // NimBLE 1.x
  uint32_t onPassKeyRequest() override { return pin; } // asked when the PIN is the default 123456
  void onAuthenticationComplete(ble_gap_conn_desc *d) override {
    authed = d->sec_state.encrypted && d->sec_state.authenticated;
    if (!authed) NimBLEDevice::getServer()->disconnect(d->conn_handle); }
  void onDisconnect(NimBLEServer *) override { closed(); }
  void onWrite(NimBLECharacteristic *c) override { received(c); }
#endif
  void closed() { authed = false; xQueueReset(tx); if (on) NimBLEDevice::startAdvertising(); }
  void received(NimBLECharacteristic *c) {
    NimBLEAttValue v = c->getValue(); if (v.size() > MAX_FRAME_SIZE) return;
    Frame f; f.len = v.size(); memcpy(f.buf, v.data(), f.len); xQueueSend(rx, &f, 0); }
public:
  void begin(const char *name, uint32_t p) {
    pin = p; rx = xQueueCreate(4, sizeof(Frame)); tx = xQueueCreate(4, sizeof(Frame));
    NimBLEDevice::init(name); NimBLEDevice::setMTU(MAX_FRAME_SIZE + 3);
    NimBLEDevice::setSecurityAuth(true, true, true); NimBLEDevice::setSecurityPasskey(p);
    NimBLEDevice::setSecurityIOCap(BLE_HS_IO_DISPLAY_ONLY);
    auto s = NimBLEDevice::createServer(); s->setCallbacks(this, false); s->advertiseOnDisconnect(false);
    auto svc = s->createService("6E400001-B5A3-F393-E0A9-E50E24DCCA9E");
    txc = svc->createCharacteristic("6E400003-B5A3-F393-E0A9-E50E24DCCA9E", NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::READ_ENC | NIMBLE_PROPERTY::READ_AUTHEN | NIMBLE_PROPERTY::NOTIFY);
    auto r = svc->createCharacteristic("6E400002-B5A3-F393-E0A9-E50E24DCCA9E", NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_ENC | NIMBLE_PROPERTY::WRITE_AUTHEN);
    r->setCallbacks(this); svc->start();
    auto a = NimBLEDevice::getAdvertising(); a->addServiceUUID(svc->getUUID());
#if MESH_ELRS >= 4
    a->enableScanResponse(true);
#else
    a->setScanResponse(true);
#endif
    a->setName(name); }
  void enable() override { on = true; NimBLEDevice::startAdvertising(); }
  void disable() override { on = false; NimBLEDevice::stopAdvertising(); }
  bool isEnabled() const override { return on; }
  bool isConnected() const override { return authed; }
  bool isWriteBusy() const override { return uxQueueSpacesAvailable(tx) == 0; }
  size_t writeFrame(const uint8_t *s, size_t n) override {
    if (!authed || !n || n > MAX_FRAME_SIZE) return 0; Frame f; f.len = n; memcpy(f.buf, s, n);
    return xQueueSend(tx, &f, 0) == pdTRUE ? n : 0; }
  size_t checkRecvFrame(uint8_t *d) override { Frame f;
    if (millis() - last >= 60 && xQueueReceive(tx, &f, 0) == pdTRUE) { last = millis(); txc->setValue(f.buf, f.len); txc->notify(); }
    if (xQueueReceive(rx, &f, 0) == pdTRUE) { memcpy(d, f.buf, f.len); return f.len; } return 0; }
};
