#pragma once

#include "internal/app/event/output/output.h"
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
  int Remove(const std::string& eventID) override;
  int Update(const std::string& eventID, const EventInfo& eventInfo) override;
  int Recover(const EventInfo& eventInfo) override;
  int Close() override;
  int GetCount() override;
  int BatchWrite(const std::vector<EventInfo>& events) override;
  int BatchRecove(const std::vector<EventInfo>& events) override;

 private:
  IBroker* m_processApp{nullptr};             // 上游的数据处理服务
  std::shared_ptr<EventConf> m_cfg{nullptr};  // 服务配
};

}  // namespace xboard
}  // namespace xbrother
