#pragma once
#include <stdint.h>
// Picks the amplifier settings for a requested total output, from the ELRS hardware layout.
struct PowerStep {
  int8_t total; // dBm the layout promises for this step
  int8_t chip;  // radio chip setting: dBm on LR1121, PA_CONFIG bits 0-6 on SX127x
  int16_t dac;  // amplifier bias, or -1 if the module has none
  bool below;   // turned down below the lowest calibrated step
};
struct PowerLayout {
  const int16_t *values;  // amplifier bias if `dac`, otherwise chip setting
  const int16_t *values2; // chip setting for modules with a bias, or null if it is fixed
  int count, first;       // number of steps, and the layout's power_min
  bool dac;
  int fixedChip;          // chip setting when `dac` is set and values2 is null
};
// `floor` gives the lowest chip setting that may replace the given one
template <class Floor> inline PowerStep powerStep(int dbm, const PowerLayout &l, Floor floor) {
  static const int8_t total[] = {10, 14, 17, 20, 24, 27, 30, 33}; // ELRS PowerLevels_e, 10 mW to 2 W
  const int first = l.first < 0 ? 0 : l.first, count = l.count > 8 - first ? 8 - first : l.count;
  int i = 0;
  while (i + 1 < count && total[first + i + 1] <= dbm) i++; // round down, never above the table
  int chip = !l.dac ? l.values[i] : l.values2 ? l.values2[i] : l.fixedChip;
  // Modules that start at 50 mW or more: turn the chip down by the difference, as far as it goes.
  // With a bias pin, only then: lower-power modules are left at their calibrated minimum.
  const bool below = dbm < total[first] && (!l.dac || total[first] > 14);
  const int lowest = floor(chip);
  if (below) chip -= total[first] - dbm;
  if (chip < lowest) chip = lowest;
  return {total[first + i], (int8_t)chip, (int16_t)(l.dac ? l.values[i] : -1), below};
}
