#pragma once
#include "CTCC/ctcc_storage_absolute.h"
#include "CTCC/ctcc_storage_interval.h"
#include "CTCC/ctcc_storage_multiple.h"
#include "CTCC/ctcc_storage_precent.h"

namespace xbrother {
namespace xboard {

class IBStorage;
// enum BStorageType { CTCC_ABSOLUTE = 0, CTCC_RELATUVE, CTCC_INTERVEL, CTCC_ABSOLUTEANDRELATUVE };
// class BStorageFactory {
//  public:
//   static IBStorage *CreateStorage(BStorageType type) {
//     switch (type) {
//       case BStorageType::CTCC_ABSOLUTE:
//         return new CTCCStorageByAbsolute();
//       case BStorageType::CTCC_RELATUVE:
//         return new CTCCStorageByPrecent();
//       case BStorageType::CTCC_INTERVEL:
//         return new CTCCStorageByInterval();
//       case BStorageType::CTCC_ABSOLUTEANDRELATUVE:
//         return new CTCCStorageByMultiple();
//       default:
//         break;
//     }
//     return nullptr;
//   }
// };

//抽象工厂
class AbstractFactory {
 public:
  virtual IBStorage *CreateAbsolute() = 0;
  virtual IBStorage *CreatePrecent() = 0;
  virtual IBStorage *CreateInterval() = 0;
  virtual IBStorage *CreateMultiple() = 0;
};

//电信工厂
class CTCCFactory : public AbstractFactory {
 public:
  IBStorage *CreateAbsolute() override { return new CTCCStorageByAbsolute(); }
  IBStorage *CreatePrecent() override { return new CTCCStorageByPrecent(); }
  IBStorage *CreateInterval() override { return new CTCCStorageByInterval(); }
  IBStorage *CreateMultiple() override { return new CTCCStorageByMultiple(); }
};

}  // namespace xboard
}  // namespace xbrother
