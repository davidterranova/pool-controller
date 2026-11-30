#pragma once
// The probes' calibration offsets (device-settings.yaml's probe_offset_addresses
// and probe_offset_values), by probe: a DS18B20's error is its own, so its
// offset follows it whatever role it has, or none. Plain C++, no ESPHome, so
// tools/tests/ can run it on a host.

#include <array>
#include <cmath>
#include <cstdint>

namespace probe_calibration {

/// A probe's offset as stored: to the tenth of a degree (a DS18B20's 12 bits
/// read 0.0625 °C), so 0.3 set is 0.3 kept, not 0.30000001.
inline float round_offset(float value) { return std::round(value * 10.0f) / 10.0f; }

/// Slot i holds the offset of the probe at addresses[i] (ESPHome's
/// `address:`); address 0 is a free slot, and an offset of 0 takes none. Two
/// restored globals of these types (std ones: ESPHome declares globals before
/// it includes this file); a size other than the YAML's doesn't compile.
constexpr int SLOTS = 8;  // the bus holds 3 roles' probes and spares
using Addresses = std::array<uint64_t, SLOTS>;
using Offsets = std::array<float, SLOTS>;

/// The probe's offset, 0 when it has none (or for address 0: no probe).
inline float get(const Addresses &addresses, const Offsets &offsets, uint64_t address) {
  if (address == 0) return 0.0f;
  for (int i = 0; i < SLOTS; i++)
    if (addresses[i] == address) return offsets[i];
  return 0.0f;
}

/// The probe that gave up its slot to another, so the caller can log it.
struct Evicted {
  uint64_t address = 0;  // 0: none did
  float offset = 0.0f;   // the offset it lost
};

/// Sets the probe's offset (rounded); 0 frees its slot. With every slot taken,
/// a probe that holds none of `keep`'s roles gives up its slot (told in
/// `evicted` when given). Returns the offset kept.
inline float set(Addresses &addresses, Offsets &offsets, uint64_t address, float value, const uint64_t *keep,
                 int keep_count, Evicted *evicted = nullptr) {
  if (address == 0) return 0.0f;
  float v = round_offset(value);
  if (v == 0.0f) v = 0.0f;  // never -0
  int slot = -1, free_slot = -1, spare = -1;
  for (int i = 0; i < SLOTS; i++) {
    if (addresses[i] == address) {
      slot = i;
    } else if (addresses[i] == 0) {
      if (free_slot < 0) free_slot = i;
    } else if (spare < 0) {
      bool kept = false;
      for (int k = 0; k < keep_count; k++) kept = kept || keep[k] == addresses[i];
      if (!kept) spare = i;
    }
  }
  if (v == 0.0f) {
    if (slot >= 0) addresses[slot] = 0, offsets[slot] = 0.0f;
    return 0.0f;
  }
  if (slot < 0) {
    slot = free_slot >= 0 ? free_slot : spare;
    if (slot < 0) return get(addresses, offsets, address);  // full of roles' probes: can't happen with 3 roles
    if (slot == spare && evicted != nullptr) *evicted = {addresses[slot], offsets[slot]};
  }
  addresses[slot] = address;
  offsets[slot] = v;
  return v;
}

}  // namespace probe_calibration
