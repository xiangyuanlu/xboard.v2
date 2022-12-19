#pragma once
#include <functional>

#include "blob_info.h"

class IEC61850BlobManager {
 private:
  IEC61850BlobManager();
  ~IEC61850BlobManager();
  IEC61850BlobManager(const IEC61850BlobManager &) = delete;
  IEC61850BlobManager &operator=(const IEC61850BlobManager &) = delete;

 public:
  static IBlobPusher *iblobpusher;
  static std::function<int(IBlobPusher *)> blobDestroy;

  static IEC61850BlobManager &Instance() {
    static IEC61850BlobManager blobManager;
    return blobManager;
  }
};
