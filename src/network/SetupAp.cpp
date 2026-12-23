#include "network/SetupAp.h"

#include <stdio.h>

void setupApSsid(const uint8_t mac[6], char* out, size_t cap) {
  snprintf(out, cap, "RETROTV-%02X%02X", mac[4], mac[5]);
}

void setupApPassword(uint32_t (*random)(), char* out, size_t cap) {
  static constexpr char ALPHABET[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";  // 32: five random bits each
  size_t i = 0;
  for (; i < SETUP_PASSWORD_LEN && i + 1 < cap; ++i) out[i] = ALPHABET[random() & 31u];
  if (cap > 0) out[i] = '\0';
}

size_t setupApQr(const char* ssid, const char* password, char* out, size_t cap) {
  const int n = snprintf(out, cap, "WIFI:T:WPA;S:%s;P:%s;;", ssid, password);
  return n > 0 && static_cast<size_t>(n) < cap ? static_cast<size_t>(n) : 0;
}
