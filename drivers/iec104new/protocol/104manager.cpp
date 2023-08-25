#include "104manager.h"

#include <algorithm>

#include "hal/inc/hal_socket.h"
ConnectionManager::ConnectionManager(/* args */) {
}

ConnectionManager::~ConnectionManager() {
}

void ConnectionManager::addConnection(std::shared_ptr<Board> board, const std::string& host, int tcpPort,
                                      std::shared_ptr<CS104_APCIParameters> parameters, std::shared_ptr<CS101_AppLayerParameters> appLayerParameters) {
  auto connect = std::make_shared<IEC104Model>(board, host, tcpPort, parameters, appLayerParameters);
  connections.emplace_back(connect);
}

void ConnectionManager::workHandler() {
  //创建监听数组
  HandleSet handleSet = Handleset_new();
  bool loopRunning = true;
  while (loopRunning) {
    Handleset_reset(handleSet);
    //将跑起来的连接的对象纳入监管
    for (auto& connection : connections) {
      if (connection->isRunning()) {
        Handleset_addSocket(handleSet, connection->getSocket());
      }
    }
    //检测到可读
    std::vector<int> fds = std::vector<int>(connections.size(), 0);
    int num;
    if (Handleset_waitReady_withfds(handleSet, 200, fds.data(), &num)) {
      fds.resize(num);
      for (int i = 0; i < connections.size(); i++) {
        if (std::find(fds.begin(), fds.end(), Socket_getFd(connections[i]->getSocket())) != fds.end()) {
          connections[i]->connectionListen();
        }
      }
    }
    for (int i = 0; i < connections.size(); i++) {
      if (connections[i]->isRunning())
        connections[i]->connectionCheck();
      if (connections[i]->isFailure()) {
        connections[i]->connectionStart();
      }
    }
  }
}