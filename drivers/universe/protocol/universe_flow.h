#pragma once

#include <string>
#include <unordered_map>

class UniverseFlow {
 public:
  UniverseFlow(const std::string& flowId, const std::string& nowId, const std::string& args);

  std::pair<int, std::string> DO();

 private:
  std::string flowId_;
  std::string nodeId_;

  std::unordered_map<std::string, std::string> args_;
};