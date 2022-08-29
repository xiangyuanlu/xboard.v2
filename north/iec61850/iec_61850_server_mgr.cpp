#include "iec_61850_server_mgr.h"

namespace xbrother {
namespace xboard {
IecServerMgr::IecServerMgr(/* args */) {
  IecServer::GetInstance().Init();
}

IecServerMgr::~IecServerMgr() {}

bool IecServerMgr::AddServer(std::shared_ptr<TNorthOption> option) {
  // std::lock_guard<std::mutex> lock(m_mutex);
  // std::shared_ptr<IecServer> server = std::make_shared<IecServer>(option);
  // if (server->Init() && server->Connect()) {
  //   server->Start();
  //   m_mapAddr2server[option->sId] = server;
  //   return true;
  // } else {
  //   // Error("{} server init or connect failed, option:{}", __FUNCTION__,
  //   //       option->ToString());
  // }

  return true;
}

bool IecServerMgr::DeServer(std::shared_ptr<TNorthOption> option) {
  //   std::lock_guard<std::mutex> lock(m_mutex);
  //   auto iter = m_mapAddr2server.find(option->sId);
  //   if (iter->second != nullptr) {
  //     m_mapAddr2server.erase(option->sId);
  //     return true;
  //   } else {
  //     //Error("{} can not find this option:{}", __FUNCTION__,option->ToString());
  //   }
  return true;
}

// std::shared_ptr<IecServer> IecServerMgr::GetServer(
//     std::shared_ptr<TNorthOption> option) {
//     std::lock_guard<std::mutex> lock(m_mutex);
//     auto iter = m_mapAddr2server.find(option->sId);
//     if (iter != m_mapAddr2server.end()) {
//       return iter->second;
//     }
//   return nullptr;
// }

// IecServer* IecServerMgr::GetServer(){
//   return &(IecServer::GetInstance());
// }
// std::unordered_map<std::string, std::shared_ptr<IecServer>>&
// IecServerMgr::GetAllServer() {
//   return m_mapAddr2server;
// }

void IecServerMgr::ClearServer() {
  // Info("ClearServer");
  //std::lock_guard<std::mutex> lock(m_mutex);
  //m_mapAddr2server.clear();
  //delete m_server;
}

}  // namespace xboard
}  // namespace xbrother