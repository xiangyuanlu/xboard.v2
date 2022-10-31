//
// Created by a on 2022/4/17.
//
#pragma once
#ifndef LIBIEC61850_IEC61850MODEL_H
#define LIBIEC61850_IEC61850MODEL_H

#include <map>
#include <memory>
#include <string>

#include "board.h"
#include "iec61850Interface.h"
#include "iec61850connection.h"
#include "iec61850controllor.h"
#include "iec61850filecontrollor.h"
#include "iec61850reader.h"
#include "iec61850reportpool.h"
#include "iec61850writecontrollor.h"
#include "libiec61850/hal_thread.h"
#include "libiec61850/iec61850_client.h"

class IEC61850Board;

class IEC61850model {
 public:
  Board* board;
  std::string instance;  // 报告实例号
  std::string timezone_ = "0";
  std::string blobOption = "No";
  std::unordered_map<std::string, std::shared_ptr<iec61850::IBusiness>>
      businessPool;  // 业务池
  std::shared_ptr<iec61850::IConnection>
      conn;  // 这个conn放在最下面，应最先被析构

  // 业务的builder
  std::vector<std::function<std::pair<std::string, iec61850::IBusiness*>(
      IEC61850Board*)>>
      businessBuilder;
  void withBusinesses(
      std::function<
          std::pair<std::string, iec61850::IBusiness*>(IEC61850Board*)>
          builderFunc);
  void buildBusinesses();

  // 模型构建，conn为依赖注入
  IEC61850model(const std::string& timezone, const std::string& bloboption,
                const std::string& id, Board* board,
                std::shared_ptr<iec61850::IConnection> connection);

  // 连接
  IedClientError Connect(std::string& ip1, std::string& ip2, int port);
  IedConnection GetConnection();
  void Close();

  // 在线召模型（被弃用！）
  // std::vector<Spot*> CallModel();
};

#endif  // LIBIEC61850_IEC61850MODEL_H
