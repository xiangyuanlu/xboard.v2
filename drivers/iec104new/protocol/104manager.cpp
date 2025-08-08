#include "104manager.h"

#include <config/collect_config.h>
#include <spdlog/fmt/fmt.h>

#include <algorithm>
#include <iostream>

#include "hal/inc/hal_socket.h"
#include "iec104_board.h"
#include "pkg/util/log/log.h"
#include "spot_value_manager.h"
#include "tcp/tcp_transfer.h"
ConnectionManager::ConnectionManager(std::shared_ptr<Board> board) {
  running = -1;
  limitInterval = 10000;  //默认10s
  nextGITime = 0;
  nextTimeClock = 0;
  activeConnection = -1;
  mboard = board;
  actFailedTrigger = false;
}

ConnectionManager::~ConnectionManager() {
  for (const auto& connect : connections) {
    if (connect->isRunning()) {
      connect->connectionClose();
    }
  }
  {
    std::lock_guard<std::mutex> guard(runMutex);
    running = -1;
  }
  mCondition.notify_one();

  if (connectionsSentry.joinable()) connectionsSentry.join();

  if (reactorThread.joinable()) reactorThread.join();

  //清除连接
  failedConnections.clear();
  connections.clear();
}

void ConnectionManager::startCollect() {
  actFailedTrigger = true;
  activeConnection = -1;
  int preStatus = isRunning();
  for (const auto& connect : connections) {
    if (!connect->isRunning()) {
      connect->connectionStart();
    }
  }

  {
    std::lock_guard<std::mutex> guard(runMutex);
    running = 1;
  }

  //设置活跃连接
  if (connections.size() > 0) {
    connectionsSentry = std::thread(&ConnectionManager::recover, this);
  }
  if (preStatus == -1)
    reactorThread = std::thread(&ConnectionManager::workHandler, this);

  nextGITime = 0;
}

void ConnectionManager::stopCollect() {
  {
    std::lock_guard<std::mutex> guard(runMutex);
    running = 0;
  }

  mCondition.notify_one();
  for (const auto& connect : connections) {
    if (connect->isRunning()) {
      connect->connectionClose();
    }
  }

  if (connectionsSentry.joinable()) {
    connectionsSentry.join();
  }
  std::cout << "stop collect" << std::endl;
  nextGITime = 0;

  //把失败的线程转移到正常的容器中
  if (!failedConnections.empty()) {
    for (int i = 0; i < (int)failedConnections.size(); i++) {
      connections.push_back(std::move(failedConnections[i]));
      failedConnections.erase(failedConnections.begin() + i);
      i--;
    }
  }
  std::cout << "stop collect" << std::endl;
}

int ConnectionManager::controlValue(
    const std::string& spot_id,
    const std::variant<int64_t, double, std::string>& value) {
  if (activeConnection != -1) {
    return connections[activeConnection]->control(spot_id, value);
  } else {
    Info("board {} control failed,communicate error",
         mboard.lock()->board_info_->resource_id);
    return -1;
  }
}

void ConnectionManager::addConnection(
    std::shared_ptr<Board> board, const std::string& host, int tcpPort,
    int addr, std::shared_ptr<CS104_APCIParameters> parameters,
    std::shared_ptr<CS101_AppLayerParameters> appLayerParameters) {
  connections.push_back(std::make_unique<IEC104Model>(
      board, host, tcpPort, addr, parameters, appLayerParameters));
  connectParams.emplace_back(host, tcpPort);
}

void ConnectionManager::workHandler() {
  //创建监听数组
  HandleSet handleSet = Handleset_new();
  bool loopRunning = true;
  while (loopRunning) {
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    BoardMetric boardMetric;
    auto temBoard = mboard.lock();
    boardMetric.resource_id_ = temBoard->board_info_->resource_id;
    OrderMetric orderMetric;
    orderMetric.id_ = -1;
    SpotValueManager::Instance().GetMetric(
        boardMetric.resource_id_, orderMetric.id_, boardMetric, orderMetric);
    auto begin_timestamp = std::chrono::system_clock::now();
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
        if (std::find(fds.begin(), fds.end(),
                      Socket_getFd(connections[i]->getSocket())) != fds.end())
          connections[i]->connectionListen();
      }
    }
    for (uint i = 0; i < connections.size(); i++) {
      if (connections[i]->isRunning()) connections[i]->connectionCheck();
      if (activeConnection == (int)i && connections[i]->isRunning()) {
        auto timeNow = IEC104Model::getTimeMsNow();
        if (timeNow > nextGITime) {
          connections[i]->sendInterrogationCommand(
              CS101_COT_ACTIVATION, connections[i]->addr, IEC60870_QOI_STATION);
          connections[i]->sendCounterInterrogationCommand(
              CS101_COT_ACTIVATION, connections[i]->addr, 0x5);
          nextGITime = timeNow + limitInterval;
        }

        timeNow = IEC104Model::getTimeMsNow();
        if (timeNow > nextTimeClock) {
          connections[i]->sendClockSyncCommand(connections[i]->addr, timeNow);
          nextTimeClock = timeNow + timeClockInterval * 1000;
        }
      }
      if (connections[i]->isFailure() && isRunning() > 0) {
        std::cout << "failed" << std::endl;
        //将断连的连接转移到待恢复的数组，设置条件变量唤醒重联线程
        {
          std::lock_guard<std::mutex> guard(failedConnectionsMutex);
          failedConnections.push_back(std::move(connections[i]));
          connections.erase(connections.begin() + i);
          i--;
          mCondition.notify_one();
        }
        //检查活跃连接
        if (activeConnection == i + 1) {
          actFailedTrigger = true;
        }
      }
    }

    //检查活跃连接
    if (actFailedTrigger) {
      //未断连接不为0时，取第一个为活跃
      if (!connections.empty()) {
        activeConnection = 0;
        actFailedTrigger = false;
        connections[activeConnection]->sendStartDT();
      }
    }

    //收到关闭信号则退出
    if (isRunning() < 0)
      break;
    else if (isRunning() == 0 && IEC104Model::getTimeMsNow() > nextGITime) {
      pushInvalidValue(XbrotherStatus::StopCollect);
      nextGITime = IEC104Model::getTimeMsNow() + limitInterval;
    }

    if (connections.empty() && IEC104Model::getTimeMsNow() > nextGITime) {
      pushInvalidValue(XbrotherStatus::CommunicationError);
      nextGITime = IEC104Model::getTimeMsNow() + limitInterval;
      boardMetric.other_error_count_++;
    }
    auto end_timestamp = std::chrono::system_clock::now();
    uint64_t send_interval =
        std::chrono::duration_cast<std::chrono::milliseconds>(
            end_timestamp.time_since_epoch())
            .count() -
        std::chrono::duration_cast<std::chrono::milliseconds>(
            begin_timestamp.time_since_epoch())
            .count();
    boardMetric.sum_count_++;
    SpotValueManager::Instance().AddMetric(boardMetric, orderMetric);
  }
  Handleset_destroy(handleSet);
  handleSet = nullptr;
}

void ConnectionManager::recover() {
  while (true) {
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    std::unique_lock<std::mutex> lock(failedConnectionsMutex);
    mCondition.wait(lock, [&]() {
      return ((this->isRunning() < 1) || (!this->failedConnections.empty()));
    });
    if (isRunning() < 1) break;
    for (int i = 0; i < (int)failedConnections.size(); i++) {
      //主动关闭则退出，异常关闭则重新连接
      if (failedConnections[i]->isClose()) return;
      failedConnections[i]->connectionStart();
      if (failedConnections[i]->isRunning()) {
        //重联成功move到正常连接池让reator线程监听
        connections.push_back(std::move(failedConnections[i]));
        failedConnections.erase(failedConnections.begin() + i);
        i--;
      }
    }
  }
}

int ConnectionManager::isRunning() {
  int isRunning;
  {
    std::lock_guard<std::mutex> guard(runMutex);
    isRunning = running;
  }
  return isRunning;
}

void ConnectionManager::pushInvalidValue(XbrotherStatus status) {
  auto temBoard = mboard.lock();
  auto iec104Board = std::dynamic_pointer_cast<IEC104Board>(temBoard);
  if (iec104Board != nullptr) {
    //获取采集逻辑
    std::string ver;
    CollectConfig::Instance().ConfigGet("collect_rule", ver);

    auto& readSpots = iec104Board->getReadSpots();
    std::vector<SpotValue> spotValues;

    auto now = std::chrono::system_clock::now();
    auto now_ms = std::chrono::time_point_cast<std::chrono::milliseconds>(now)
                      .time_since_epoch()
                      .count();

    for (auto& par : readSpots) {
      std::variant<int64_t, double, std::string> result;
      XbrotherValueQuality quality = XbrotherValueQuality::Invaild;
      //第一次采集就失败
      if (par.second->data_ms == 0) {
        par.second->lastValue_ = temBoard->break_off_value_;
      }
      result = temBoard->break_off_value_;
      quality = XbrotherValueQuality::Invaild;
      if (ver == "new") {
        //新采集逻辑显示最后采集到的值
        result = par.second->lastValue_;
        if (par.second->lastValue_ != temBoard->break_off_value_) {
          quality = XbrotherValueQuality::OldData;
        }
      }

      std::string valTxt;
      switch (result.index()) {
        case 0:
          valTxt = std::to_string(std::get<0>(result));
          break;
        case 1:
          valTxt = fmt::format("{:.8G}", std::get<1>(result));
          break;
        case 2:
          valTxt = std::get<2>(result);
          break;
      }

      spotValues.emplace_back(
          quality, par.second->spot_type, NoLable, par.second->data_ms / 1000,
          par.second->data_ms, static_cast<uint64_t>(now_ms), par.second->id,
          status, par.second->resource_id, par.second->standard_id, valTxt);
    }

    SpotValue brdVal;
    brdVal.resource_id = temBoard->board_info_->resource_id;
    brdVal.status = status;
    brdVal.value = std::to_string((int)brdVal.status);
    brdVal.timestamp = static_cast<uint64_t>(now_ms) / 1000;

    SpotValueManager::Instance().AddValue(brdVal, spotValues);
  }
}

void ConnectionManager::setlimitInterval(int value) { limitInterval = value; }

bool ConnectionManager::tesetConnect() {
  if (connections.empty()) return -1;

  bool flag = false;
  for (auto& param : connectParams) {
    auto tcpconnect = std::make_shared<xbrother::transfer::TcpTransfer>(
        param.ip.c_str(), param.port, 1000);
    if (tcpconnect->Connect() == 0) {
      flag = true;
      break;
    }
  }
  return flag;
}