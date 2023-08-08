#include "internal/app/event/output/output_mq.h"

#include "configs/config_json.h"
#include "internal/appmgr/app_manager.h"
#include "internal/pkg/config/eventconf.h"
#include "internal/pkg/env/env.h"
#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"

namespace xbrother {
namespace xboard {
int OutputMQ::Connect(IAppContext* context) {
  //获取EventApp配置
  AppManager* appmgr = dynamic_cast<AppManager*>(context);
  if (appmgr == nullptr) {
    Error("dynamic_cast AppManager failed");
    return PARAMS_ERROR;
  }
  //获取上游的处理器
  auto app = appmgr->GetAppByName("process");
  if (app == nullptr) {
    Error("GetAppByName process failed:{}", getErrMsg(APP_START_ERROR));
    return APP_START_ERROR;
  }
  m_processApp = dynamic_cast<IBroker*>(app.get());
  if (m_processApp == nullptr) {
    Error("dynamic_cast IBroker failed:{}", getErrMsg(APP_START_ERROR));
    return APP_START_ERROR;
  }

  AppConf* appConf = appmgr->GetAppConfByName("event");
  if (!appConf) {
    Error("GetAppConfByName event return null");
    return PARAMS_ERROR;
  }
  xbrother::EnvVar::GetInstance()->CombineConf<EventConf>(appConf->conf, event_json, m_cfg);
  return SUCCESS_X;
}
int OutputMQ::Write(const EventInfo& eventInfo) {
  m_processApp->PushEvent(m_cfg->subscribe.eventQueue.topic, eventInfo);
  return SUCCESS_X;
}

int OutputMQ::Close() { return SUCCESS_X; }

int OutputMQ::Remove(const std::string& eventID) { return SUCCESS_X; }

int OutputMQ::Update(const std::string& eventID, const EventInfo& eventInfo) { return SUCCESS_X; }
int OutputMQ::Recover(const EventInfo& eventInfo) { return SUCCESS_X; }

int OutputMQ::GetCount() { return SUCCESS_X; }
int OutputMQ::BatchWrite(const std::vector<EventInfo>& events) { return SUCCESS_X; }
int OutputMQ::BatchRecove(const std::vector<EventInfo>& events) { return SUCCESS_X; }
}  // namespace xboard
}  // namespace xbrother
