#pragma once

#include <memory>

#include "board.h"
#include "protocol/104manager.h"
// #include "protocol/iec61850_command.h"

class IEC104Board : public Board {
 public:
  ~IEC104Board(){};
  int testIedConnect();

  void addReadSpot(int addr, std::shared_ptr<Spot> spotinfo);
  void addWriteSpot(int addr, std::shared_ptr<Spot> spotinfo);

  int getDebugInfo(const std::string& debugId, std::string& result);
  void addConnect(std::shared_ptr<Board> board, const std::string& host, int tcpPort,
                  std::shared_ptr<CS104_APCIParameters> parameters, std::shared_ptr<CS101_AppLayerParameters> appLayerParameters);
  void setManager(std::shared_ptr<ConnectionManager> iec104manager);
  std::unordered_map<int, std::shared_ptr<Spot>>& getReadSpots();
  std::unordered_map<int, std::shared_ptr<Spot>>& getWriteSpots();

 private:
  std::shared_ptr<ConnectionManager> manager;

  std::unordered_map<int, std::shared_ptr<Spot>> readSpots;
  std::unordered_map<int, std::shared_ptr<Spot>> writeSpots;
};