#pragma once

#include "104connection.h"

class IEC104Board;
class ConnectionManager {
 private:
  /* data */
  std::vector<std::unique_ptr<IEC104Model>> connections;  //正常的连接

  std::vector<std::unique_ptr<IEC104Model>> failedConnections;  //待重连的连接

  std::thread reactorThread;      //业务总线程
  std::thread connectionsSentry;  //哨兵线程，拉起失败的连接

  std::condition_variable mCondition;  //条件变量唤醒哨兵线程
  std::mutex failedConnectionsMutex;

  bool actFailedTrigger;  //活跃连接中断触发器
  int activeConnection;  //冗余组中唯一活跃的连接号
  int limitInterval;     //采集间隔（总召和电度总召间隔）
  int64_t nextGITime;    //下一次总召时间

  int running;  // 1:运行 0:停采 -1:删除
  std::mutex runMutex;

  std::weak_ptr<Board> mboard;

 public:
  ConnectionManager(std::shared_ptr<Board> board);
  void startCollect();
  void stopCollect();
  int controlValue(const std::string& spot_id, const std::variant<int64_t, double, std::string>& value);

  void addConnection(std::shared_ptr<Board> board, const std::string& host, int tcpPort, int addr,
                     std::shared_ptr<CS104_APCIParameters> parameters, std::shared_ptr<CS101_AppLayerParameters> appLayerParameters);
  void workHandler();
  void recover();
  int isRunning();
  void pushInvalidValue(XbrotherStatus status);

  void setlimitInterval(int value);
  ~ConnectionManager();
};
