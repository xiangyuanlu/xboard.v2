#include "internal/app/event/compress_plugin_manager.h"

#include "internal/app/event/compress_plugin.h"
#include "internal/app/event/register.h"
#include "pkg/error/error_code.h"

namespace xbrother {
namespace xboard {

CompressPluginManager::CompressPluginManager() {}

CompressPluginManager::~CompressPluginManager() {}

int CompressPluginManager::Init() { return SUCCESS_X; }

int CompressPluginManager::CreateInstance(std::string name) {
  // ProcessorRegister<IProcessor, CompressPlugin> comp(name);
  return SUCCESS_X;
}

int CompressPluginManager::GetFilerByName(
    const std::string &compressName, std::shared_ptr<IProcessor> &compress) {
  // IProcessor *proc =
  // ProcessorFactory<IProcessor>::Instance().GetProcessor(compressName);
  return SUCCESS_X;
}

}  // namespace xboard
}  // namespace xbrother
