#pragma once

#include <memory>

#include "board.h"
#include "iec104_command_log.h"
#include "protocol/104manager.h"
// #include "protocol/iec61850_command.h"

class IEC104Board : public Board {
 public:
  IEC104Board(){};
  ~IEC104Board();
  int testIedConnect();

  void addReadSpot(int addr, std::shared_ptr<Spot> spotinfo);
  void addWriteSpot(std::string resourceID, std::shared_ptr<Spot> spotinfo);

  int getDebugInfo(const std::string& debugId, std::string& result);
  void addConnect(std::shared_ptr<Board> board, const std::string& host, int tcpPort, int addr,
                  std::shared_ptr<CS104_APCIParameters> parameters, std::shared_ptr<CS101_AppLayerParameters> appLayerParameters);
  void setManager(std::shared_ptr<ConnectionManager> iec104manager);
  std::unordered_map<int, std::shared_ptr<Spot>>& getReadSpots();
  std::unordered_map<std::string, std::shared_ptr<Spot>>& getWriteSpots();

  int controlValue(const std::string& spot_id, const std::variant<int64_t, double, std::string>& value);

  int addDebugLog(std::shared_ptr<IEC104CommandLog> log);

  bool testConnect();

  std::shared_ptr<ConnectionManager> manager;
  std::mutex debugMutex;
  std::list<std::shared_ptr<IEC104CommandLog>> debugLogs;
  std::map<uint32_t, std::string> spotidToUnit_;

 private:
  std::mutex spotsMapMutex;

  std::unordered_map<int, std::shared_ptr<Spot>> readSpots;
  std::unordered_map<std::string, std::shared_ptr<Spot>> writeSpots;
};