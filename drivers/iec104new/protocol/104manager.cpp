#include "104manager.h"

#include <algorithm>
#include <iostream>

#include "hal/inc/hal_socket.h"
ConnectionManager::ConnectionManager(/* args */) {
  running = false;
  limitInterval = 10000;  //默认10s
  nextGITime = 0;
  activeConnection = -1;
}

ConnectionManager::~ConnectionManager() {
  stopCollect();
}

void ConnectionManager::startCollect() {
  for (const auto& connect : connections) {
    if (!connect->isRunning()) {
      connect->connectionStart();
    }
  }
  //设置活跃连接
  if (connections.size() > 0) {
    activeConnection = 0;
    reactorThread = std::thread(&ConnectionManager::workHandler, this);
  }
  connections[activeConnection]->sendStartDT();
}

void ConnectionManager::stopCollect() {
  for (const auto& connect : connections) {
    if (connect->isRunning()) {
      connect->connectionClose();
    }
  }
  {
    std::lock_guard<std::mutex> guard(runMutex);
    running = false;
  }
  if (reactorThread.joinable()) {
    reactorThread.join();
  }
  if (connectionsSentry.joinable()) {
    connectionsSentry.join();
  }
}

void ConnectionManager::addConnection(std::shared_ptr<Board> board, const std::string& host, int tcpPort, int addr,
                                      std::shared_ptr<CS104_APCIParameters> parameters, std::shared_ptr<CS101_AppLayerParameters> appLayerParameters) {
  connections.push_back(std::make_unique<IEC104Model>(board, host, tcpPort, addr, parameters, appLayerParameters));
}

void ConnectionManager::workHandler() {
  //创建监听数组
  HandleSet handleSet = Handleset_new();
  bool loopRunning = true;
  while (loopRunning) {
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    Handleset_reset(handleSet);

    //将跑起来的连接的对象纳入监管
    for (auto& connection : connections) {
      if (connection->isRunning()) {
        Handleset_addSocket(handleSet, connection->getSocket());
      }
    }

    //检测到可读则读取
    std::vector<int> fds = std::vector<int>(connections.size(), 0);
    int num;
    if (Handleset_waitReady_withfds(handleSet, 200, fds.data(), &num)) {
      fds.resize(num);
      for (uint i = 0; i < connections.size(); i++) {
        if (std::find(fds.begin(), fds.end(), Socket_getFd(connections[i]->getSocket())) != fds.end()) {
          connections[i]->connectionListen();
        }
      }
    }
    for (uint i = 0; i < connections.size(); i++) {
      if (connections[i]->isRunning())
        connections[i]->connectionCheck();
      if (activeConnection == i && connections[i]->getTimeMsNow() > nextGITime) {
        if (connections[i]->isRunning()) {
          connections[i]->sendInterrogationCommand(CS101_COT_ACTIVATION, connections[i]->addr, IEC60870_QOI_STATION);
          // connections[i]->sendCounterInterrogationCommand(CS101_COT_ACTIVATION, connections[i]->addr, 0x45);
          nextGITime = connections[i]->getTimeMsNow() + limitInterval;
        }
      }
      if (connections[i]->isFailure()) {
        std::cout << "failed" << std::endl;
        //将断连的连接转移到待恢复的数组，设置条件变量唤醒重联线程
        {
          std::lock_guard<std::mutex> guard(failedConnectionsMutex);
          
        }
      }
    }
  }
}

bool ConnectionManager::isRunning() {
  bool isRunning;
  {
    std::lock_guard<std::mutex> guard(runMutex);
    isRunning = running;
  }
  return isRunning;
}

void ConnectionManager::setlimitInterval(int value) {
  limitInterval = value;
}