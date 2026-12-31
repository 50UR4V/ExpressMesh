// MeshCore's ESP32 code names SPIFFS; ELRS keeps LittleFS on the same partition.
#pragma once
#include <LittleFS.h>
#define SPIFFS LittleFS
#define SPIFFSFS LittleFSFS
