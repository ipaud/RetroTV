#pragma once

// The first-time setup network: what the TV calls it, its password and the QR a phone scans to join.
// Pure C++ (tested on the host); WifiManager owns the radio.

#include <stddef.h>
#include <stdint.h>

constexpr size_t SETUP_PASSWORD_LEN = 8;
constexpr size_t SETUP_SSID_CAP = 16;  // "RETROTV-A1B2" and the end
constexpr size_t SETUP_QR_CAP = 48;    // "WIFI:T:WPA;S:RETROTV-A1B2;P:XXXXXXXX;;" and the end

// "RETROTV-A1B2": the last two bytes of the MAC, so two TVs in one house do not collide.
void setupApSsid(const uint8_t mac[6], char* out, size_t cap);

// SETUP_PASSWORD_LEN characters (the end is written too) from an alphabet without 0/O/1/I, since it
// is read off the screen when the camera does not do the QR. `random` gives 32 random bits.
void setupApPassword(uint32_t (*random)(), char* out, size_t cap);

// The text a phone camera reads as "join this network": WIFI:T:WPA;S:<ssid>;P:<password>;;
// No escaping: both come from the two functions above, which never produce ; , : \ or ". Returns
// the length, 0 when it does not fit.
size_t setupApQr(const char* ssid, const char* password, char* out, size_t cap);
