#include "HNEP_context.h"

namespace xbrother {
namespace xboard {

void HNEPContext::Clear() {
  spotCache->Clear();
  resourceMgr->Clear();
  storageMgr->Clear();
  alarmMgr->Clear();
  ftpServerMgr->Clear();
  //客户端最好放在最后一个清理
  clientMgr->Clear();
}

}  // namespace xboard
}  // namespace xbrother