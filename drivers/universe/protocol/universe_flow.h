#pragma once

#include <runtime_lua.h>

#include <string>
#include <tuple>
#include <unordered_map>
class UniverseFlow {
 public:
  UniverseFlow(const std::map<std::string, std::string>& argsUsr, const std::string& flowId, const std::string& nowId,
               const std::string& args);

  std::tuple<int, std::string> DO(RuntimeLua& runtime);

  void UpdateArg(const std::string& k, const std::string& v);

 private:
  std::string flowId_;
  std::string nodeId_;

  std::map<std::string, std::string> args_;
};