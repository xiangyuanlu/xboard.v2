#pragma once

#include <memory>

#include "b_storage_db.h"

namespace xbrother {
namespace xboard {

class StorageOptionDBHelper {
 public:
  StorageOptionDBHelper() {}

  ~StorageOptionDBHelper() {}

  static StorageOptionDBHelper *GetInstance() { return g_pStorageOptionDBHelper; }

  //根据参数初始化数据库
  int Init(const std::string &path);

  //获取数据库实例
  const std::shared_ptr<IStorageOptionDB> &GetOptionDB() const { return m_optionDB; }

 private:
  static StorageOptionDBHelper *g_pStorageOptionDBHelper;  // helper单例
  std::shared_ptr<IStorageOptionDB> m_optionDB;            //选项数据库
};

}  // namespace xboard
}  // namespace xbrother
