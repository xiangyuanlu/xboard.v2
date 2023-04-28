
#pragma once

#include <set>
#include <string>

namespace xbrother {

namespace string_util {
std::string_view GetParentID(const std::string& sourceID);

template <typename T>
T& GetOrAddSet(std::set<T>& targetSet, const T& targetData);
}  // namespace string_util

}  // namespace xbrother