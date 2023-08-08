#pragma once

#include <string>

#include "internal/app/event/event_struct.h"
#include "internal/appcontext.h"
namespace xbrother {
namespace xboard {

class IOutput {
 public:
  IOutput() {}
  virtual ~IOutput() {}

  virtual int Connect(IAppContext* context) = 0;

  virtual int Write(const EventInfo& eventInfo) = 0;

  virtual int BatchWrite(const std::vector<EventInfo>& events) = 0;

  virtual int BatchRecove(const std::vector<EventInfo>& events) = 0;

  virtual int Remove(const std::string& eventID) = 0;

  virtual int Update(const std::string& eventID, const EventInfo& eventInfo) = 0;

  virtual int Recover(const EventInfo& eventInfo) = 0;

  virtual int GetCount() = 0;

  virtual int Close() = 0;
};
}  // namespace xboard
}  // namespace xbrother
