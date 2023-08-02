#include <string>

namespace xbrother {
namespace xboard {
namespace hnep_util {

//组合两种ID：使用SignalID空格SignalNumber作为SPID
template <typename T>
std::string CombineID(const std::string& strID, T numberID) {
  return strID + ' ' + std::to_string(numberID);
}

}  // namespace hnep_util
}  // namespace xboard
}  // namespace xbrother