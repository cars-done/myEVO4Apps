// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Required Notice: Copyright (c) 2026 nanaisu - NBT-AAD (https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)
#ifndef NBT_ENV_HPP
#define NBT_ENV_HPP

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

namespace nbt {

// Shared reading for the on/off settings.
// Unset, empty, or an unrecognised word returns -1 so the caller keeps its default.
// 0 / off / no / false return 0. 1 / on / yes / true return 1.
// A variable that is merely present does not turn a setting on.
inline int envFlag(const char* name) {
    const char* e = name ? getenv(name) : NULL;
    if (!e || !*e) return -1;
    if (strcmp(e, "0") == 0 || strcmp(e, "off") == 0 || strcmp(e, "no") == 0 ||
        strcmp(e, "false") == 0) return 0;
    if (strcmp(e, "1") == 0 || strcmp(e, "on") == 0 || strcmp(e, "yes") == 0 ||
        strcmp(e, "true") == 0) return 1;
    return -1;
}

// Connection "Wireless" (aa.sh): the phone gets the hotspot's name and password over Bluetooth and connects to us. 0: no
// Bluetooth part, a phone with Android Auto's own head unit server is looked for on the hotspot.
inline bool wirelessEnabled() {
    return envFlag("NBT_WIRELESS") != 0;   // unset stays on
}

// The car's position, heading, speed, gear and parking brake for the phone (car/gps, car/vehicle): only what the car's own
// programs send each other is read. NBT_CAR_GPS=0 / NBT_CAR_SPEED=0: off, the phone then has its own only.
inline bool carGpsEnabled() { return envFlag("NBT_CAR_GPS") != 0; }
inline bool carSpeedEnabled() { return envFlag("NBT_CAR_SPEED") != 0; }

// Maximum queued video frames. Default is a 15-frame cap
inline size_t videoQueueCapacity() {
    const char* e = getenv("NBT_VIDEO_QUEUE");
    if (!e || !*e) return 15;
    char* end = NULL;
    const unsigned long value = strtoul(e, &end, 10);
    return end != e && *end == 0 && value >= 1 && value <= 60 ? static_cast<size_t>(value) : 15;
}

// Connection "Wired (USB)" (aa.sh): Android Auto by cable (usb_accessory.cpp). It switches any Android phone that is plugged
// in into accessory mode, which takes it away from iDrive's USB media until it is plugged in again.
inline bool usbEnabled() { return envFlag("NBT_USB") == 1; }

// With Android Auto over USB on (usbEnabled()), read the phone through libusbdi, not devc-serusb-aoap (which it
// stops for the phone): see usb_direct.hpp. On by default, since the /dev/oap* path loses TLS records whenever another
// client reads the node and the phone ends the session; NBT_USB_DIRECT=0 / off / no / false goes back to /dev/oap*.
// Pure part (host-tested): NBT_USB_DIRECT's value (NULL = unset).
inline bool usbDirectSettingOn(const char* env) {
    if (!env || !*env) return true;
    return !(strcmp(env, "0") == 0 || strcmp(env, "off") == 0 || strcmp(env, "no") == 0 || strcmp(env, "false") == 0);
}

inline bool usbDirectEnabled() { return usbDirectSettingOn(getenv("NBT_USB_DIRECT")); }

// NBT_USB_CLAIM_DRIVER=0: with NBT_USB_DIRECT, stop devc-serusb-aoap after it has started instead of keeping it from
// starting (usb_direct.hpp). On by default.
inline bool usbClaimDriverEnabled() {
    const char* e = getenv("NBT_USB_CLAIM_DRIVER");
    if (!e || !*e) return true;
    return !(strcmp(e, "0") == 0 || strcmp(e, "off") == 0 || strcmp(e, "no") == 0 || strcmp(e, "false") == 0);
}

// A whole number setting clamped to [lo, hi]; unset or unparsable returns def.
inline long envRange(const char* name, long def, long lo, long hi) {
    const char* e = getenv(name);
    long v = def;
    if (e && *e) {
        char* end = NULL;
        long x = strtol(e, &end, 0);
        if (end && end != e) v = x;
    }
    return v < lo ? lo : (v > hi ? hi : v);
}

} // namespace nbt

#endif
