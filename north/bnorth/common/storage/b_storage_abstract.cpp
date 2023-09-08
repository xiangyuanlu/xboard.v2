#include "b_storage_abstract.h"

#include "file/b_file_csv.h"
#include "file/b_file_xml.h"
#include "pkg/util/system/system.h"
namespace xbrother {
namespace xboard {
BStorageByAbstract::BStorageByAbstract() {}
BStorageByAbstract::~BStorageByAbstract() {}

int BStorageByAbstract::Init(const std::string& type) { return SUCCESS_X; }

int BStorageByAbstract::Unmarshal(const std::string& rule) {
  StorageDataConvert::Json2BStorageRule(rule, m_rule);
  return SUCCESS_X;
}

int BStorageByAbstract::Storage(const SpotValue& spot) { return SUCCESS_X; }

int BStorageByAbstract::Check() { return SUCCESS_X; }

int BStorageByAbstract::SetParam(const std::string& type, const std::string& param) {
  //
  if (type == "GUID") {
    m_SUID = param;
  }
  return SUCCESS_X;
}

}  // namespace xboard
}  // namespace xbrother