
#include "snmp_agent.h"

#include "iostream"
#include "snmp_command_executor.h"
#include "util/util.h"
SnmpAgent::SnmpAgent(const std::string& params) : AbstractAgent(params) {
  executor_ = std::make_shared<SnmpPingpongCommandExecutor>();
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