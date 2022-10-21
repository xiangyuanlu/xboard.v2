#pragma once

#include <memory>

#include "internal/app/event/event_option_db.h"
#include "internal/pkg/config/eventconf.h"

namespace xbrother {
namespace xboard {

class EventOptionDBHelper {
 public:
  EventOptionDBHelper() {}

  ~EventOptionDBHelper() {}

  static EventOptionDBHelper *GetInstance() { return g_pEventOptionDBHelper; }

  //根据参数初始化数据库
  int Init(const OptionDBConf *dbConf);

  //获取数据库实例
  const std::shared_ptr<IEventOptionDB> &GetOptionDB() const {
    return optionDB_;
  }

 private:
  static EventOptionDBHelper *g_pEventOptionDBHelper;  // helper单例
  std::shared_ptr<IEventOptionDB> optionDB_;           //选项数据库
};

}  // namespace xboard
}  // namespace xbrother
