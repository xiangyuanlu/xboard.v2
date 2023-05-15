
#pragma once

#include <nlohmann/json.hpp>
#include <set>
#include <string>

namespace xbrother {

namespace bnorth_util {
std::string_view GetParentID(const std::string& sourceID);

std::string_view GetParentID(const std::string_view& sourceID);

bool ParseJsonFile(const std::string& filePath, nlohmann::json& result);

template <typename T>
T& GetOrAddSet(std::set<T>& targetSet, const T& targetData);

}  // namespace bnorth_util

}  // namespace xbrother