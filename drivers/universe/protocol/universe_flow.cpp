#include "universe_flow.h"

#include <absl/strings/str_split.h>

#include <iostream>

UniverseFlow::UniverseFlow(const std::map<std::string, std::string>& argsUsr, const std::string& flowId, const std::string& nodeId, const std::string& args)
    : flowId_(flowId), nodeId_(nodeId) {
  args_ = absl::StrSplit(args, absl::ByAnyChar(";；="), absl::SkipEmpty());

  for (auto& kv : argsUsr) {
    args_[kv.first] = kv.second;
  }
}

sol::optional<sol::table> UniverseFlow::DO(RuntimeLua& runtime) {
  runtime.LoadParam(args_);

  int res = runtime.Call(flowId_, nodeId_);
  if (res < 0) {
    std::string param;
    for (auto& kv : args_) {
      param += kv.first + " -----> " + kv.second;
    }
    std::string errorStr = "lua call failed! lua param " + param;
    throw std::runtime_error(errorStr);
  }

  return runtime.Result();
}

void UniverseFlow::UpdateArg(const std::string& k, const std::string& v) { args_[k] = v; }