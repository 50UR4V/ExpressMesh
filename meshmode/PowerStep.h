#pragma once
#include <stdint.h>
// Picks the amplifier settings for a requested total output, from the ELRS hardware layout.
struct PowerStep {
  int8_t total; // dBm the layout promises for this step
  int8_t chip;  // LR1121 output, dBm
  int16_t dac;  // amplifier bias, or -1 if the module has none
  bool below;   // asked for less than the lowest calibrated step
};
// values: DAC bias if values2 (chip dBm) is given, otherwise chip dBm. `first` is the layout's power_min.
inline PowerStep powerStep(int dbm, const int16_t *values, const int16_t *values2, int count, int first) {
  static const int8_t total[] = {10, 14, 17, 20, 24, 27, 30, 33}; // ELRS PowerLevels_e, 10 mW to 2 W
  if (first < 0) first = 0;
  if (count > 8 - first) count = 8 - first;
  int i = 0;
  while (i + 1 < count && total[first + i + 1] <= dbm) i++; // round down, never above the table
  PowerStep s = {total[first + i], (int8_t)(values2 ? values2[i] : values[i]), (int16_t)(values2 ? values[i] : -1), dbm < total[first]};
  if (s.below && !values2) { // no bias to set, so turn the chip down by the difference, as far as it goes
    int chip = s.chip - (total[first] - dbm);
    s.chip = chip < -17 ? -17 : chip;
  }
  return s;
}
