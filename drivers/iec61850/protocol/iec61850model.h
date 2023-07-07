//
// Created by a on 2022/4/17.
//
#pragma once

#include <map>
#include <memory>
#include <string>

#include "board.h"
#include "business/iec61850controllor.h"
#include "business/iec61850filecontrollor.h"
#include "business/iec61850reader.h"
#include "business/iec61850reportpool.h"
#include "business/iec61850writecontrollor.h"
#include "business/settingGroupManager.h"
#include "connection/iec61850connection.h"
#include "hal_thread.h"
#include "iec61850Interface.h"
#include "iec61850_client.h"
#include "pkg/util/log/log.h"

class IEC61850Board;

class IEC61850Model {
 public:
  std::weak_ptr<Board> board;
  std::string instance;  // 报告实例号
  std::string timezone_ = "0";
  bool blobOption = false;
  /*61850功能业务
   *reportPool
   *reader
   *controller
   *filecontrollor
   *writecontroller
   *settingGroupManager
   */
  std::unordered_map<std::string, std::shared_ptr<iec61850::IBusiness>>
      businessPool;  // 业务池
  std::shared_ptr<iec61850::IConnection>
      conn;  // 这个conn放在最下面，应最先被析构

  // 业务的builder
  std::vector<std::function<
      std::pair<std::string, std::shared_ptr<iec61850::IBusiness>>(
          std::shared_ptr<IEC61850Board>)>>
      businessBuilder;
  void withBusinesses(std::function<std::pair<std::string, std::shared_ptr<iec61850::IBusiness>>(
                          std::shared_ptr<IEC61850Board>)>
                          builderFunc);
  void buildBusinesses();

  // 模型构建，conn为依赖注入
  IEC61850Model(const std::string& timezone, bool bloboption, const std::string& id,
                std::shared_ptr<Board> board, std::shared_ptr<iec61850::IConnection> connection);
  // 连接
  IedClientError Connect(const std::string& ip1, const std::string& ip2,int port);
  IedConnection GetConnection();
  void Close();

  void startAll();
  void stopAll();
  void exitModel();
};
