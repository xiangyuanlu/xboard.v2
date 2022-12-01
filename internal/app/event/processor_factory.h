#pragma once
#include "internal/app/event/change_event_process.h"
#include "internal/app/event/compress_process.h"
#include "internal/app/event/fliter_process.h"
#include "internal/app/event/lose_event_process.h"
#include "internal/app/event/processor.h"
#include "internal/app/event/soe_event_process.h"
#include "internal/app/event/status_event_process.h"
#include "internal/app/event/threshold_event_process.h"

namespace xbrother {
namespace xboard {

class IProcessor;
enum ProcessType { FILTER = 0, COMPRESS, THRESHOLD, CHANGE, LOSE, STATUS, SOE };
class ProcessorFactory {
 public:
  static IProcessor *CreateProcess(ProcessType type) {
    switch (type) {
      case ProcessType::FILTER:
        return new FilterProcess();
      case ProcessType::COMPRESS:
        return new CompressProcess();
      case ProcessType::THRESHOLD:
        return new ThresholdEventProcesss();
      case ProcessType::CHANGE:
        return new ChangeEventProcess();
      case ProcessType::LOSE:
        return new LostEventProcess();
      case ProcessType::STATUS:
        return new StatusEventProcess();
      case ProcessType::SOE:
        return new SOEEventProcess();
      default:
        break;
    }
    return nullptr;
  }
};
/*template <typename ProcessortImpl>
class ProcessorFactory {
 public:
  ProcessorFactory() {}
  ~ProcessorFactory() {}
  static IProcessor *CreateProcess() { return new ProcessortImpl(); }
};*/

}  // namespace xboard
}  // namespace xbrother
