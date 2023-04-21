#pragma once

#include <memory>

#include "internal/app/event/db/rule_option_db.h"
#include "internal/pkg/config/eventconf.h"

namespace xbrother {
namespace xboard {

class RuleOptionDBHelper {
 public:
  RuleOptionDBHelper() {}

  ~RuleOptionDBHelper() {}

  static RuleOptionDBHelper *GetInstance() { return g_pRuleOptionDBHelper; }

  //根据参数初始化数据库
  int Init(const EventDBConf *dbConf);

  //获取数据库实例
  const std::shared_ptr<IRuleOptionDB> &GetOptionDB() const {
    return m_optionDB;
  }

 private:
  static RuleOptionDBHelper *g_pRuleOptionDBHelper;  // helper单例
  std::shared_ptr<IRuleOptionDB> m_optionDB;         //选项数据库
};

}  // namespace xboard
}  // namespace xbrother
