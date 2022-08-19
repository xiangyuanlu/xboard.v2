#pragma once

#include <string>
#include <tuple>
#include <unordered_map>

#include "interp/runtime_lua.h"
class SoeFlow {
  public:
  SoeFlow(const std::map<std::string, std::string>& argsUsr, const std::string& flowId, const std::string& nowId, const std::string& args);

  sol::optional<sol::table> DO(RuntimeLua& runtime);

  void UpdateArg(const std::string& k, const std::string& v);

  private:
  std::string flowId_;
  std::string nodeId_;

  std::map<std::string, std::string> args_;
};