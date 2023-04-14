#pragma once
#include "b_storage_absolute.h"
#include "b_storage_interval.h"
#include "b_storage_relatuve.h"

namespace xbrother {
namespace xboard {

class IBStorage;
enum BStorageType { ABSOLUTE = 0,
                    RELATUVE,
                    INTERVEL };
class BStorageFactory {
 public:
  static IBStorage *CreateStorage(BStorageType type) {
    switch (type) {
      case BStorageType::ABSOLUTE:
        return new BStorageByAbsolute();
      case BStorageType::RELATUVE:
        return new BStorageByRelatuve();
      case BStorageType::INTERVEL:
        return new BStorageByInterval();
      default:
        break;
    }
    return nullptr;
  }
};

}  // namespace xboard
}  // namespace xbrother
