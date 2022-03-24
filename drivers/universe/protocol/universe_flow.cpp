#include "universe_flow.h"

#include <absl/strings/str_split.h>

#include <iostream>

UniverseFlow::UniverseFlow(const std::string& flowId, const std::string& nodeId, const std::string& args)
    : flowId_(flowId), nodeId_(nodeId) {
  args_ = absl::StrSplit(args, absl::ByAnyChar(";；="), absl::SkipEmpty());
}

std::pair<int, std::string> UniverseFlow::DO() { return {-1, ""}; }