#pragma once

#include <memory>

#include "internal/app/event/db/event_option_db.h"
#include "internal/pkg/config/eventconf.h"

namespace xbrother {
namespace xboard {

class EventOptionDBHelper {
 public:
  EventOptionDBHelper() {}

  ~EventOptionDBHelper() {}

  static EventOptionDBHelper *GetInstance() { return g_pEventOptionDBHelper; }

  //根据参数初始化数据库
  int Init(const EventDBConf *dbConf);

  //获取数据库实例
  const std::shared_ptr<IEventOptionDB> &GetOptionDB() const {
    return m_optionDB;
  }

 private:
  static EventOptionDBHelper *g_pEventOptionDBHelper;  // helper单例
  std::shared_ptr<IEventOptionDB> m_optionDB;          //选项数据库
};

}  // namespace xboard
}  // namespace xbrother
