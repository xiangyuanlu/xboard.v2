#include "b_storage_db_helper.h"

#include "b_storage_db_sqlite.h"
#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"

namespace xbrother {
namespace xboard {

StorageOptionDBHelper *StorageOptionDBHelper::g_pStorageOptionDBHelper = new StorageOptionDBHelper;

int StorageOptionDBHelper::Init(const std::string &path) {
  m_optionDB = std::make_shared<StorageOptionDBSqlite>();
  return m_optionDB->Init(path);
}

}  // namespace xboard
}  // namespace xbrother
