#include "media/BugImage.h"

#include <esp_heap_caps.h>
#include <stdio.h>

#include "app_types.h"
#include "storage/SdLayout.h"
#include "storage/StorageManager.h"

void BugImage::clear() {
  bug_ = Bug{};
  heap_caps_free(data_);
  data_ = nullptr;
}

void BugImage::load(const StorageManager& storage, const char* id) {
  clear();
  if (id == nullptr || id[0] == '\0') return;
  char path[MEDIA_PATH_MAX];
  snprintf(path, sizeof(path), "%s/%s.bug", sdpath::LOGOS, id);
  SdFile f;
  if (!storage.open(path, f)) {
    PLOG("BUG", "%s: not on the card (tools/make_bug.py)", path);
    return;
  }
  uint8_t head[BUG_HEADER_SIZE];
  uint16_t w = 0, h = 0;
  const size_t body = f.read(head, sizeof(head)) == sizeof(head) && parseBugHeader(head, sizeof(head), w, h)
                          ? bugBodySize(w, h)
                          : 0;
  data_ = body != 0 ? static_cast<uint8_t*>(heap_caps_malloc(body, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)) : nullptr;
  if (data_ == nullptr || f.read(data_, body) != body) {
    PLOG("BUG", "%s: not a usable bug file", path);
    f.close();
    clear();
    return;
  }
  f.close();
  bug_.w = w;
  bug_.h = h;
  bug_.rgb = reinterpret_cast<const uint16_t*>(data_);
  bug_.alpha = data_ + static_cast<size_t>(w) * h * 2;
  PLOG("BUG", "%s: %ux%u", path, static_cast<unsigned>(w), static_cast<unsigned>(h));
}
