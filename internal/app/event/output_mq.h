#pragma once

#include "internal/app/event/output.h"
#include "internal/pkg/broker/broker.h"
#include "internal/pkg/config/eventconf.h"

namespace xbrother {
namespace xboard {

class OutputMQ : public IOutput {
 public:
  OutputMQ() {}
  ~OutputMQ() {}

  //初始化
  int Connect(IAppContext* context) override;
  int Write(const EventInfo& eventInfo) override;
  int Close() override;

 public:
  static OutputMQ* GetInstance();

 private:
  static OutputMQ* g_pOutputMQ;               // 单实例
  IBroker* m_processApp{nullptr};             // 上游的数据处理服务
  std::shared_ptr<EventConf> m_cfg{nullptr};  // 服务配
};

}  // namespace xboard
}  // namespace xbrother
