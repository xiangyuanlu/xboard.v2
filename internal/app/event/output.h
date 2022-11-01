#pragma once

#include <string>

#include "internal/appcontext.h"
#include "internal/app/event/event_struct.h"
namespace xbrother {
namespace xboard {

class IOutput {
 public:
  IOutput() {}
  virtual ~IOutput() {}

  virtual int Connect(IAppContext* context) = 0;

  virtual int Write(const EventInfo& eventInfo) = 0;

  virtual int Close() = 0;
};
}  // namespace xboard
}  // namespace xbrother
