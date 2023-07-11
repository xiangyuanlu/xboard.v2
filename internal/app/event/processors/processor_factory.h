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
enum ProcessType { FILTER = 0, COMPRESS, THRESHOLD, CHANGE, LOSE, STATUS, SOE };
class ProcessorFactory {
 public:
  static std::shared_ptr<IProcessor> CreateProcess(ProcessType type) {
    switch (type) {
      case ProcessType::FILTER:
        return std::make_shared<FilterProcess>();
      case ProcessType::COMPRESS:
        return std::make_shared<CompressProcess>();
      case ProcessType::THRESHOLD:
        return std::make_shared<ThresholdEventProcesss>();
      case ProcessType::CHANGE:
        return std::make_shared<ChangeEventProcess>();
      case ProcessType::LOSE:
        return std::make_shared<LostEventProcess>();
      case ProcessType::STATUS:
        return std::make_shared<StatusEventProcess>();
      case ProcessType::SOE:
        return std::make_shared<SOEEventProcess>();
      default:
        break;
    }
    return nullptr;
  }
};

}  // namespace xboard
}  // namespace xbrother
