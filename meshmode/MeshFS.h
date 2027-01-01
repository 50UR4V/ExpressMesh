#pragma once
// The file system ExpressLRS keeps on the module's storage partition. MeshCore's ESP32 code calls it SPIFFS.
#if MESH_ELRS >= 4
#include <LittleFS.h>
#define SPIFFS LittleFS
#else
#include <SPIFFS.h>
#endif
