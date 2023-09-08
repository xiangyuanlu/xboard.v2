#pragma once
#include "../CTCC/ctcc_storage/ctcc_storage_absolute.h"
#include "../CTCC/ctcc_storage/ctcc_storage_interval.h"
#include "../CTCC/ctcc_storage/ctcc_storage_multiple.h"
#include "../CTCC/ctcc_storage/ctcc_storage_precent.h"
#include "../HNEP/hnep_storage/hnep_storage_absolute.h"
#include "../HNEP/hnep_storage/hnep_storage_interval.h"
#include "../HNEP/hnep_storage/hnep_storage_multiple.h"
#include "../HNEP/hnep_storage/hnep_storage_precent.h"

namespace xbrother {
namespace xboard {

class IBStorage;
//抽象工厂
class AbstractFactory {
 public:
  virtual std::shared_ptr<IBStorage> CreateAbsolute() = 0;
  virtual std::shared_ptr<IBStorage> CreatePrecent() = 0;
  virtual std::shared_ptr<IBStorage> CreateInterval() = 0;
  virtual std::shared_ptr<IBStorage> CreateMultiple() = 0;
};

//电信工厂
class CTCCFactory : public AbstractFactory {
 public:
  std::shared_ptr<IBStorage> CreateAbsolute() override { return std::make_shared<CTCCStorageByAbsolute>(); }
  std::shared_ptr<IBStorage> CreatePrecent() override { return std::make_shared<CTCCStorageByPrecent>(); }
  std::shared_ptr<IBStorage> CreateInterval() override { return std::make_shared<CTCCStorageByInterval>(); }
  std::shared_ptr<IBStorage> CreateMultiple() override { return std::make_shared<CTCCStorageByMultiple>(); }
};

//电信工厂
class HNEPFactory : public AbstractFactory {
 public:
  std::shared_ptr<IBStorage> CreateAbsolute() override { return std::make_shared<HNEPStorageByAbsolute>(); }
  std::shared_ptr<IBStorage> CreatePrecent() override { return std::make_shared<HNEPStorageByPrecent>(); }
  std::shared_ptr<IBStorage> CreateInterval() override { return std::make_shared<HNEPStorageByInterval>(); }
  std::shared_ptr<IBStorage> CreateMultiple() override { return std::make_shared<HNEPStorageByMultiple>(); }
};

}  // namespace xboard
}  // namespace xbrother
