#pragma once
#include "device.h"
// Optional mesh mode for ELRS TX modules. Build with -D MESH_MODE.
// The choice is made at boot, so in RC mode no mesh code runs and no mesh memory is allocated.
namespace MeshMode {
bool requested();        // true once after reboot(); consumes the request
void reboot();           // restart into mesh mode
[[noreturn]] void run(); // never returns: ELRS radio, timers and devices are never started
}
extern device_t MeshMode_device; // one-shot check: no handset since power-up -> mesh mode
