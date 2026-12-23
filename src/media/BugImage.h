#pragma once

// The tuned channel's bug (mosca), read from the card into PSRAM. Loop task only, and only while
// no programme plays: MediaPlayer's video task reads the buffer while it does.

#include "media/Bug.h"

class StorageManager;

class BugImage {
 public:
  BugImage() = default;
  BugImage(const BugImage&) = delete;
  BugImage& operator=(const BugImage&) = delete;
  ~BugImage() { clear(); }

  // /retrotv/logos/<id>.bug. Empty afterwards when id is empty or the file is missing or broken
  // (the log says which): the channel then plays without it.
  void load(const StorageManager& storage, const char* id);
  void clear();
  const Bug* get() const { return bug_.valid() ? &bug_ : nullptr; }

 private:
  Bug bug_;
  uint8_t* data_ = nullptr;  // PSRAM: RGB565 then alpha
};
