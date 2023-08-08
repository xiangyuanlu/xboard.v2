#pragma once

#include "internal/app/event/output/output.h"
#include "internal/pkg/config/eventconf.h"

namespace xbrother {
namespace xboard {

class OutputDB : public IOutput {
 public:
  OutputDB() {}
  ~OutputDB() {}

  int Connect(IAppContext* context) override;
  int Write(const EventInfo& eventInfo) override;
  int Remove(const std::string& eventID) override;
  int Update(const std::string& eventID, const EventInfo& eventInfo) override;
  int Recover(const EventInfo& eventInfo) override;
  int Close() override;
  int GetCount() override;
  int BatchWrite(const std::vector<EventInfo>& events) override;
  int BatchRecove(const std::vector<EventInfo>& events) override;
};

}  // namespace xboard
}  // namespace xbrother
