#pragma once

#include "104connection.h"

class IEC104Board;
class ConnectionManager {
 private:
  /* data */
  std::vector<std::shared_ptr<IEC104Model>> connections;
  std::thread reactorThread;      //业务总线程
  std::thread connectionsSentry;  //哨兵线程，拉起失败的连接

 public:
  ConnectionManager(/* args */);
  void addConnection(std::shared_ptr<Board> board, const std::string& host, int tcpPort,
                     std::shared_ptr<CS104_APCIParameters> parameters, std::shared_ptr<CS101_AppLayerParameters> appLayerParameters);
  void workHandler();
  ~ConnectionManager();
};
