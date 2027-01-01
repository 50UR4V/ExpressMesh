#pragma once
#define RADIOLIB_STATIC_ONLY 1
#include <RadioLib.h>
#include <helpers/radiolib/RadioLibWrappers.h>
#if defined(RADIO_SX127X)
#define RADIOLIB_SX126X_SYNC_WORD_PRIVATE RADIOLIB_SX127X_SYNC_WORD // only for an unused function in the header below
#include <helpers/radiolib/CustomSX1276Wrapper.h>
typedef CustomSX1276Wrapper RadioWrapper;
#else
#include <helpers/radiolib/CustomLR1121Wrapper.h>
typedef CustomLR1121Wrapper RadioWrapper;
#endif
#include <helpers/ESP32Board.h>
#include <helpers/SensorManager.h>
class MeshBoard : public ESP32Board {
public:
  const char* getManufacturerName() const override { return "ELRS Mesh Mode"; }
};
extern MeshBoard &board;
extern RadioWrapper &radio_driver;
extern ESP32RTCClock &rtc_clock;
extern SensorManager &sensors;
mesh::LocalIdentity radio_new_identity();
