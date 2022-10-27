#include "internal/app/event/eventgen_plugin_manager.h"

#include "internal/app/event/eventgen_plugin.h"
#include "internal/app/event/register.h"
#include "pkg/error/error_code.h"

namespace xbrother {
namespace xboard {

int EventGenPluginManager::Init() { return SUCCESS_X; }

int EventGenPluginManager::CreateInstance(std::string name) {
  // ProcessorRegister<IProcessor, ThresholdEventPlugin> evengen(name);
  return SUCCESS_X;
}

int EventGenPluginManager::GetEventGenByName(
    const std::string &eventGenName, std::shared_ptr<IProcessor> &eventGen) {
  // IProcessor *proc =
  // ProcessorFactory<IProcessor>::Instance().GetProcessor(eventGenName);
  return SUCCESS_X;
}

}  // namespace xboard
}  // namespace xbrother
