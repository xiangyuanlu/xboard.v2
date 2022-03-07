#ifdef CAKE_INCLUDE_UTILS
#include "strings/x_split.h"
#else
#include "pkg/util/strings/x_split.h"
#endif

namespace xbrother {
namespace util {

void SplitString(const std::string &s, const std::string &c, std::vector<std::string> &v) {
  std::string::size_type size = c.size();
  std::string::size_type pos1 = 0;
  std::string::size_type pos2 = s.find(c);
  while (std::string::npos != pos2) {
    v.emplace_back(s.substr(pos1, pos2 - pos1));
    pos1 = pos2 + size;
    pos2 = s.find(c, pos1);
  }
  if (pos1 != s.length()) v.emplace_back(s.substr(pos1));
}

void SplitStringToMap(const std::string &src, const std::string &first, const std::string &second, std::unordered_map<std::string, std::string> &kv) {
  std::vector<std::string> split_first, split_second;
  SplitString(src, first, split_first);
  for (auto &i : split_first) {
    split_second.clear();
    SplitString(i, second, split_second);
    if (split_second.size() == 1) {
      kv[i] = split_second[0];
    } else if (split_second.size() == 2) {
      kv[split_second[0]] = split_second[1];
    }
  }
}

std::string GetDeviceIDByResourceID(const std::string resource_id) {
  // split测点数字并跳过子系统ID
  std::vector<std::string> nums;
  SplitString(resource_id, "_", nums);
  size_t i, j, size = nums.size();
  for (i = 0; i < size; ++i) {
    if (nums[i] == "0") break;
  }

  if (i + 2 > size) return "";

  //组装设备ID
  std::string devID = nums[0];
  for (j = 1; j < i + 2; ++j) {
    devID += "_" + nums[j];
  }

  return devID;
}

}  // namespace util
}  // namespace xbrother
