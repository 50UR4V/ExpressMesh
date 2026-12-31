#pragma once
#define RADIOLIB_STATIC_ONLY 1
#include <RadioLib.h>
#include <helpers/radiolib/RadioLibWrappers.h>
#include <helpers/radiolib/CustomLR1121Wrapper.h>
#include <helpers/ESP32Board.h>
#include <helpers/SensorManager.h>
class MeshBoard : public ESP32Board {
public:
  uint8_t paLevel = 0; int8_t paPin = -1;
  void onBeforeTransmit() override { if (paPin >= 0) dacWrite(paPin, paLevel); MESH_DEBUG_PRINTLN("PA on, DAC=%u", paLevel); }
  void onAfterTransmit() override { if (paPin >= 0) dacWrite(paPin, 0); MESH_DEBUG_PRINTLN("PA off"); }
  const char* getManufacturerName() const override { return "ELRS Mesh Mode"; }
};
extern MeshBoard &board;
extern CustomLR1121Wrapper &radio_driver;
extern ESP32RTCClock &rtc_clock;
extern SensorManager &sensors;
mesh::LocalIdentity radio_new_identity();
