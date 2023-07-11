#include "HNEP_util.h"

namespace xbrother {
namespace hnep_util {

bool CheckThridDIDRefersALL(const std::string& thridDid) {
  auto pos = thridDid.begin();
  while (pos != thridDid.end()) {
    if ('9' != *pos) {
      return false;
    }
    pos++;
  }
  return true;
}

bool CheckSPIDRefersALL(const std::string& spid) {
  if (spid.size() < 2) return false;
  auto pos = spid.begin() + 1;
  while (pos != spid.end()) {
    if ('9' != *pos) {
      return false;
    }
    pos++;
  }
  return true;
}

}  // namespace hnep_util
}  // namespace xbrother