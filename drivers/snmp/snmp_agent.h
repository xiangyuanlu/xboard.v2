

#pragma once

#include <atomic>
#include <unordered_map>

#include "abstract_agent.h"
#include "scheduler_worker.h"
#include "snmp_pp/auth_priv.h"
#include "snmp_pp/collect.h"
#include "snmp_pp/notifyqueue.h"
#include "snmp_pp/snmp_pp.h"
#include "snmp_pp/snmpmsg.h"
#include "snmp_pp/uxsnmp.h"
#ifdef SNMP_PP_NAMESPACE
using namespace Snmp_pp;
#endif
class BoarddPreInfo {
  public:
  XbrotherStatus status_;
  int update_t_;
  std::string protocol_;
};

class SnmpAgent : public AbstractAgent {
  public:
  SnmpAgent(const BoardInfo& info);
  ~SnmpAgent();
  int AddBoard(std::shared_ptr<Board> board) override;  //
  int DelBoard(std::string resource_id) override;
  int InitAddBoard(std::shared_ptr<Board> board) override;
  int StartCollectAfterInit() override;

  void StartTrap(std::string params);
  int Match(std::string params) override;
  void StartSnmpTrap(std::string params);
  static void callback(int reason, Snmp *snmp, Pdu &pdu, SnmpTarget &target, void *cd);
  std::unordered_map<std::string, std::shared_ptr<Board>> &get_board_map() { return board_map_;}
  std::unordered_map<std::string, std::shared_ptr<BoarddPreInfo>> &get_board_pre_info(){return board_pre_info_;}
  std::mutex &get_trap_mutex() {return mtx_trap_;}

  void RegularUpdateTrapSpots(std::string  dummy_param);
  private:
  std::thread trapThread_;
  std::thread trapUpdateThd_;
  std::atomic<bool> stopTrapUpdate_{false};
  std::mutex mtx_trap_;
  std::unordered_map<std::string, std::shared_ptr<Board>> board_map_;
  std::unordered_map<std::string, std::shared_ptr<BoarddPreInfo>> board_pre_info_;
  //  map<ip + port, resource_id>;
};
