// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 nanaisu - NBT-AAD (https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)
// What nbt-aad.log may contain by default (#324). Users post their logs publicly, so by default the log leaves out:
//   - the phone's Bluetooth address (all but the last two bytes),
//   - the end of the VIN in the names of the car and its hotspot (hide_vin.h), and the roads driven on,
//   - raw DSI payload bytes (they carry the phone's name and address, contact data, ...).
// NBT_VERBOSE=1 logs all of it again, together with every Android Auto frame (aa_session.cpp).
#ifndef NBT_LOG_PRIVACY_HPP
#define NBT_LOG_PRIVACY_HPP

#include "hide_vin.h"
#include "nbt_env.hpp"

#include <stdio.h>
#include <string>

namespace nbt {

inline bool logVerbose() {
    static int v = -1;
    if (v < 0) v = envFlag("NBT_VERBOSE") > 0 ? 1 : 0;
    return v == 1;
}

// A position for the log: the coordinates with NBT_VERBOSE=1, otherwise only that one was there.
inline std::string logPosition(long lat_e7, long lon_e7) {
    if (!logVerbose()) return "(position hidden, NBT_VERBOSE=1 shows it)";
    char b[64];
    snprintf(b, sizeof(b), "%.6f, %.6f", lat_e7 / 1e7, lon_e7 / 1e7);
    return b;
}

// The car's or the hotspot's name, or a text with one in it, for the log.
inline std::string logName(const std::string& name) {
    if (logVerbose()) return name;
    std::string s = name + '\0';
    hide_vin(&s[0]);
    s.resize(name.size());
    return s;
}

// A road's name for the log: that there is one.
inline std::string logRoad(const std::string& road) { return logVerbose() || road.empty() ? road : "(hidden)"; }

} // namespace nbt

#endif
