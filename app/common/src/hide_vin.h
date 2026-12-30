/* SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 * Required Notice: Copyright (c) 2026 CarsDone
 * The car names itself and its hotspot after the end of its VIN ("BMW 12345", "Direct-BMW 12345", "BMW12345 CarPlay"). Logs are kept
 * and shared, so there it is "BMW *****": a brand, a space or none, and five capitals or digits, one digit at least. In place. */
#ifndef NBT_HIDE_VIN_H
#define NBT_HIDE_VIN_H
#include <string.h>

static inline int hide_vin_char(char c) { return (c >= '0' && c <= '9') ? 2 : (c >= 'A' && c <= 'Z') ? 1 : 0; }

static inline void hide_vin(char* s)
{
    static const char* const brands[] = {"BMW", "MINI", "Rolls-Royce"};
    unsigned i, k;
    for (i = 0; i < 3; ++i) {
        char* p = s;
        while ((p = strstr(p, brands[i])) != 0) {
            int digits = 0;
            p += strlen(brands[i]);
            if (*p == ' ')
                ++p;
            for (k = 0; k < 5 && hide_vin_char(p[k]); ++k)
                digits += hide_vin_char(p[k]) == 2;
            if (k == 5 && digits && !hide_vin_char(p[5]) && !(p[5] >= 'a' && p[5] <= 'z'))
                memset(p, '*', 5);
        }
    }
}
#endif
