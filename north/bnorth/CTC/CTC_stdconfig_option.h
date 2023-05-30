#include <string>
#include <unordered_map>
#include <vector>

#include "resource/resource_mgr.h"

namespace xbrother {
namespace xboard {

using VecStdConfig = std::vector<StdConfigOption>;
class StdOptionMgr {
 private:
  StdOptionMgr() = default;
  ~StdOptionMgr() = default;

 public:
  static StdOptionMgr& GetInstance() {
    static StdOptionMgr instance;
    return instance;
  }
  StdOptionMgr(const StdOptionMgr&) = delete;
  StdOptionMgr& operator=(const StdOptionMgr&) = delete;

  int LoadStdFile(const std::string& path);
  bool GetStdConfig(const std::string& spid, int option, StdConfigOption& cfg);  // spid前8位作索引

 private:
  std::unordered_map<std::string, VecStdConfig> m_mapStdConfig;
};

}  // namespace xboard
}  // namespace xbrother