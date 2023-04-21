#include "b_center.h"

#include "pkg/error/error_code.h"

namespace xbrother {
namespace xboard {

int BCenter::InitNorth(INorthPlatform* pl) {
  if (pl != nullptr) {
    m_pl = pl;
  } else {
    return NOT_EXIST_ERROR;
  }
  return SUCCESS_X;
}

int BCenter::StartOption(const XnorthOption& option) {}
int BCenter::UpdateOption(const XnorthOption& option) {}
int BCenter::RefreshOption(const XnorthOption& option) {}
int BCenter::StopOption(const XnorthOption& option) {}
int BCenter::GetOptionStatus(const XnorthOption& option, std::string& status) {}
int BCenter::DeleteOption(const XnorthOption& option) {}
int BCenter::FreeNorth() {}

int BCenter::AdvanceRPCNorth(const XnorthOption& option, const std::string& url,
                             const std::string& params, std::string& result) {}

int BCenter::LssuedAlarmRule(std::map<std::string, std::vector<JSRule>>& rules) {
  // return m_pl->LssuedAlarmRule(rules);
  return 0;
}

}  // namespace xboard
}  // namespace xbrother