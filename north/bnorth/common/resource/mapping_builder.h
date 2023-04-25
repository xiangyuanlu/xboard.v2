
#pragma once
#include "b_define.h"

namespace xbrother {
namespace xboard {

class MappingBuilder {
 public:
  bool Parse(const std::string& mappingPath);

 private:
  std::unordered_map<std::string, std::string> resourceID2thirdDid;
};

}  // namespace xboard
}  // namespace xbrother