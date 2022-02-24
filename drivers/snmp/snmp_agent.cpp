
#include "snmp_agent.h"

#include "util/util.h"
#include "iostream"
SnmpAgent::SnmpAgent(const std::string& params) : AbstractAgent(params) {
  executor_ = std::make_shared<PingpongCommandExecutor>();
  // StartTrap();
}

SnmpAgent::~SnmpAgent() {}

// StartTrap(params) {
//   auto transfer = xbrother::transfer::CreateTransfer(tranferParam.c_str());
//   trapTransfer = <TrapServerTransfer()>(transfer);
//   trapTransfer->StartListen();
//   while (true) {
//     len = transfer->recv(devAddr);
//     boardMgr->GetBoard();
//     findBoard;
//     findSpot;
//   }
// }

// commands.request_ = ip + port + pdu;