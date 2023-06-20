#pragma once
#include "change_event_process.h"
#include "compress_process.h"
#include "fliter_process.h"
#include "lose_event_process.h"
#include "processor.h"
#include "soe_event_process.h"
#include "status_event_process.h"
#include "threshold_event_process.h"

namespace xbrother {
namespace xboard {

class IProcessor;
enum ProcessType { FILTER = 0,
                   COMPRESS,
                   THRESHOLD,
                   CHANGE,
                   LOSE,
                   STATUS,
                   SOE };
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
