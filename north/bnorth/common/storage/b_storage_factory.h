#pragma once
#include "CTC/ctc_storage_absolute.h"
#include "CTC/ctc_storage_interval.h"
#include "CTC/ctc_storage_multiple.h"
#include "CTC/ctc_storage_precent.h"

namespace xbrother {
namespace xboard {

class IBStorage;
// enum BStorageType { CTC_ABSOLUTE = 0, CTC_RELATUVE, CTC_INTERVEL, CTC_ABSOLUTEANDRELATUVE };
// class BStorageFactory {
//  public:
//   static IBStorage *CreateStorage(BStorageType type) {
//     switch (type) {
//       case BStorageType::CTC_ABSOLUTE:
//         return new CTCStorageByAbsolute();
//       case BStorageType::CTC_RELATUVE:
//         return new CTCStorageByPrecent();
//       case BStorageType::CTC_INTERVEL:
//         return new CTCStorageByInterval();
//       case BStorageType::CTC_ABSOLUTEANDRELATUVE:
//         return new CTCStorageByMultiple();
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
class CTCFactory : public AbstractFactory {
 public:
  IBStorage *CreateAbsolute() override { return new CTCStorageByAbsolute(); }
  IBStorage *CreatePrecent() override { return new CTCStorageByPrecent(); }
  IBStorage *CreateInterval() override { return new CTCStorageByInterval(); }
  IBStorage *CreateMultiple() override { return new CTCStorageByMultiple(); }
};

}  // namespace xboard
}  // namespace xbrother
