#pragma once
#include "../CTCC/ctcc_storage/ctcc_storage_absolute.h"
#include "../CTCC/ctcc_storage/ctcc_storage_interval.h"
#include "../CTCC/ctcc_storage/ctcc_storage_multiple.h"
#include "../CTCC/ctcc_storage/ctcc_storage_precent.h"

namespace xbrother {
namespace xboard {

class IBStorage;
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
