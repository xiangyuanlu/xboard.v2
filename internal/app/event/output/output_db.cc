#include "internal/app/event/output/output_db.h"

#include "configs/config_json.h"
#include "internal/app/app.h"
#include "internal/app/event/db/event_option_db_helper.h"
#include "internal/appmgr/app_manager.h"
#include "internal/pkg/config/eventconf.h"
#include "internal/pkg/env/env.h"
#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"

namespace xbrother {
namespace xboard {

int OutputDB::Connect(IAppContext* context) {
  //获取EventApp配置
  AppManager* appmgr = dynamic_cast<AppManager*>(context);
  if (appmgr == nullptr) {
    Error("dynamic_cast AppManager failed");
    return PARAMS_ERROR;
  }
  AppConf* appConf = appmgr->GetAppConfByName("event");
  if (!appConf) {
    Error("GetAppConfByName event return null");
    return PARAMS_ERROR;
  }
  std::shared_ptr<EventConf> cfg{nullptr};
  xbrother::EnvVar::GetInstance()->CombineConf<EventConf>(appConf->conf, event_json, cfg);

  Info("OutputDB Connect: dbName:{},rule path:{}", cfg->eventDB.name, cfg->rule.rule_path);
  //初始化数据库管理器
  int ret = -1;
  if (SUCCESS_X != (ret = EventOptionDBHelper::GetInstance()->Init(&cfg->eventDB))) {
    Error("event db helper init failed:{}", getErrMsg(ret));
    return ret;
  }
  Info("event db helper init success");
  return SUCCESS_X;
}

int OutputDB::Write(const EventInfo& eventInfo) {
  // EventOptionDBHelper::GetInstance()->GetOptionDB()->BatchOperation();
  return EventOptionDBHelper::GetInstance()->GetOptionDB()->AddEvent(eventInfo);
}

int OutputDB::Close() { return SUCCESS_X; }

int OutputDB::Remove(const std::string& eventID) {
  return EventOptionDBHelper::GetInstance()->GetOptionDB()->DeleteEvent(eventID);
}

int OutputDB::Update(const std::string& eventID, const EventInfo& eventInfo) {
  return EventOptionDBHelper::GetInstance()->GetOptionDB()->UpdateEvent(eventID, eventInfo);
}
int OutputDB::Recover(const EventInfo& eventInfo) {
  return EventOptionDBHelper::GetInstance()->GetOptionDB()->RecoverEvent(eventInfo);
}
int OutputDB::BatchRecove(const std::vector<EventInfo>& events) {
  return EventOptionDBHelper::GetInstance()->GetOptionDB()->BatchRecoveEvent(events);
}

int OutputDB::GetCount() { return EventOptionDBHelper::GetInstance()->GetOptionDB()->GetEventCount(); }

int OutputDB::BatchWrite(const std::vector<EventInfo>& events) {
  return EventOptionDBHelper::GetInstance()->GetOptionDB()->BatchAddEvent(events);
}

}  // namespace xboard
}  // namespace xbrother
