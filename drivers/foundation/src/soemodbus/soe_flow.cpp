#include "soe_flow.h"

#include <absl/strings/str_split.h>

#include <iostream>

SoeFlow::SoeFlow(const std::map<std::string, std::string>& argsUsr, const std::string& flowId, const std::string& nodeId, const std::string& args)
    : flowId_(flowId), nodeId_(nodeId) {
  args_ = absl::StrSplit(args, absl::ByAnyChar(";；="), absl::SkipEmpty());

  for (auto& kv : argsUsr) {
    args_[kv.first] = kv.second;
  }
}

sol::optional<sol::table> SoeFlow::DO(RuntimeLua& runtime) {
  runtime.LoadParam(args_);

  runtime.Call(flowId_, nodeId_);

  return runtime.Result();
}

void SoeFlow::UpdateArg(const std::string& k, const std::string& v) { args_[k] = v; }