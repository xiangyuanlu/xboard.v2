#include "iec61850_agent.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>
#include <absl/strings/strip.h>
#include <stdio.h>

#include <mutex>
#include <string_view>

#include "internal/pkg/env/env.h"

IEC61850Agent::IEC61850Agent(const BoardInfo& info) : AbstractAgent(info) {
  iblobpusher = IEC61850BlobManager::Instance().iblobpusher;
  blobDestroy = IEC61850BlobManager::Instance().blobDestroy;
  collectScheduler = std::make_shared<Threadscheduler>(*this);
  blobScheduler = std::make_shared<Threadscheduler>(*this);
}

IEC61850Agent::~IEC61850Agent() { blobDestroy(iblobpusher); }

// 判读是否要新建一个agent
// 因为iec61850暂时支持一种通信协议mms，所以全部的board都放入同一个agent内，即返回0
int IEC61850Agent::Match(std::string params) { return 0; }

int IEC61850Agent::DelBoard(std::string resource_id) {
  if (auto brd = boards_by_id_.find(resource_id); brd != boards_by_id_.end()) {
    auto iec61850_board = std::dynamic_pointer_cast<IEC61850Board>(brd->second);

    iec61850_board->model->exitModel();
    {
      std::lock_guard<std::mutex> lock(mtx_boards_);
      brd->second->Deleted = true;
      brd->second->agent_.reset();
      boards_.remove(brd->second);
      boards_by_id_.erase(brd);
    }
      this->ResetAgent();
  }

  return 0;
}

void IEC61850Agent::DelBoardNoReset(const std::string& resource_id) {
  if (auto brd = boards_by_id_.find(resource_id); brd != boards_by_id_.end()) {
    auto iec61850_board = std::dynamic_pointer_cast<IEC61850Board>(brd->second);
    if (iec61850_board && iec61850_board->model) {
      iec61850_board->model->exitModel();
    }
    {
      std::lock_guard<std::mutex> lock(mtx_boards_);
      brd->second->Deleted = true;
      brd->second->agent_.reset();
      boards_.remove(brd->second);
      boards_by_id_.erase(brd);
    }
  }
}

int IEC61850Agent::AddBoard(std::shared_ptr<Board> board) {
  /* 1. 读board的信息*/

  std::map<std::string_view, std::string_view> transferParams =
      absl::StrSplit(board->board_info_->transfer_param, absl::ByAnyChar(";="));
  std::map<std::string_view, std::string_view> protocolParams =
      absl::StrSplit(board->board_info_->protocol_param, absl::ByAnyChar(";="));

  /* 2. 建立模型和连接 */
  std::shared_ptr<iec61850::IConnection> conn;
  std::string a_ip, b_ip, port, savePath, instance, timezone;
  //是否开启录波的flag
  bool blobOption = true;
  a_ip = std::string(transferParams["ip1"]);
  b_ip = std::string(transferParams["ip2"]);
  port = std::string(transferParams["port"]);
  savePath = std::string(protocolParams["localpath"]);
  instance = std::string(protocolParams["instance"]);
  timezone = std::string(protocolParams["timezone"]);
  if (savePath.empty()) savePath = std::string(transferParams["localpath"]);
  if (instance.empty()) instance = std::string(transferParams["instance"]);
  if (timezone.empty()) timezone = std::string(transferParams["timezone"]);
  if ((a_ip.empty() && b_ip.empty()) || port.empty() || instance.empty()) {
    Error("invalid params,add board failed");
    return PARAMS_ERROR;
  }
  Info("a_ip {}  b_ip {}", a_ip, b_ip);

  //根据环境参数获取实力号
  std::vector<std::string_view> instanceVec = absl::StrSplit(instance, absl::ByAnyChar("|"));
  std::string nodeRoleStr = xbrother::EnvVar::GetInstance()->GetEnvString("NODE_ROLE");
  int nodeRole;
  if (absl::SimpleAtoi(nodeRoleStr, &nodeRole) == false) {
    nodeRole = 0;
  }
  if (instanceVec.size() < nodeRole + 1) {
    instance = instanceVec[0];
  } else {
    instance = instanceVec[nodeRole];
  }

  //区分单双网
  std::shared_ptr<NetParam> netParam = std::make_shared<NetParam>(a_ip, b_ip, std::stoi(port));

  std::string connectTimeoutStr = std::string(transferParams["connectTimeout"]);
  std::string reconnectRetriesStr = std::string(transferParams["reconnectRetries"]);
  std::string reconnectIntervalStr = std::string(transferParams["reconnectInterval"]);
  int tmpVal;
  if (!connectTimeoutStr.empty() && absl::SimpleAtoi(connectTimeoutStr, &tmpVal) && tmpVal > 0)
    netParam->connectTimeout = tmpVal;
  if (!reconnectRetriesStr.empty() && absl::SimpleAtoi(reconnectRetriesStr, &tmpVal) && tmpVal >= 0)
    netParam->reconnectRetries = tmpVal;
  if (!reconnectIntervalStr.empty() && absl::SimpleAtoi(reconnectIntervalStr, &tmpVal) && tmpVal > 0)
    netParam->reconnectInterval = tmpVal;

  Info("netParam connectTimeout:{} reconnectRetries:{} reconnectInterval:{}",
       netParam->connectTimeout, netParam->reconnectRetries, netParam->reconnectInterval);

  if (b_ip.empty() || b_ip == "0.0.0.0" || b_ip == a_ip)
    conn = std::make_shared<IEC61850Singleconnection>(netParam);
  else
    conn = std::make_shared<IEC61850connection>(netParam);

  if (savePath.empty() || savePath == "\"\"") blobOption = false;
  std::cout << savePath << blobOption << std::endl;
  if (timezone.empty()) timezone = "8";

  std::shared_ptr<IEC61850Model> iec61850Model =
      std::make_shared<IEC61850Model>(timezone, blobOption, instance, board, conn);

  //加载设备
  auto iec61850_board = std::dynamic_pointer_cast<IEC61850Board>(board);
  iec61850_board->model = iec61850Model;
  conn->model_ = iec61850_board->model;
  {
    std::lock_guard<std::mutex> lock(mtx_boards_);
    board->agent_ = weak_from_this();
    boards_.push_back(board);
    boards_by_id_[board->board_info_->resource_id] = board;  // 设置从 boardid 找到 board
  }

  /* 3. 注册业务的builder */
  if (!iec61850_board->readSpotMap.empty())
    iec61850Model->withBusinesses(IEC61850reader::build);
  if (blobOption) iec61850Model->withBusinesses(IEC61850FileControllor::build);
  if (!iec61850_board->reportMap.empty())
    iec61850Model->withBusinesses(IEC61850reportpool::build);
  iec61850Model->withBusinesses(IEC61850Controller::build);
  iec61850Model->withBusinesses(IEC61850WriteController::build);
  iec61850Model->withBusinesses(SettingGroupManager::build);

  iec61850Model->buildBusinesses();

  //先判断board状态再采集
  if (board->status_.Value() != XbrotherStatus::StopCollect) {
    auto err = conn->Connect();
    if (err != IED_ERROR_OK) {
      Info("connect err :{}", err);
    } else {
      for (auto& business : iec61850Model->businessPool) {
        business.second->start();
      }
    }
  }

  ResetAgent();
  return 0;
}

int IEC61850Agent::InitAddBoard(std::shared_ptr<Board> board) {
  /* 1. 读board的信息*/

  std::map<std::string_view, std::string_view> transferParams =
      absl::StrSplit(board->board_info_->transfer_param, absl::ByAnyChar(";="));
  std::map<std::string_view, std::string_view> protocolParams =
      absl::StrSplit(board->board_info_->protocol_param, absl::ByAnyChar(";="));

  /* 2. 建立模型和连接 */
  std::shared_ptr<iec61850::IConnection> conn;
  std::string a_ip, b_ip, port, savePath, instance, timezone;
  //是否开启录波的flag
  bool blobOption = true;
  a_ip = std::string(transferParams["ip1"]);
  b_ip = std::string(transferParams["ip2"]);
  port = std::string(transferParams["port"]);
  savePath = std::string(protocolParams["localpath"]);
  instance = std::string(protocolParams["instance"]);
  timezone = std::string(protocolParams["timezone"]);
  if (savePath.empty()) savePath = std::string(transferParams["localpath"]);
  if (instance.empty()) instance = std::string(transferParams["instance"]);
  if (timezone.empty()) timezone = std::string(transferParams["timezone"]);
  if ((a_ip.empty() && b_ip.empty()) || port.empty() || instance.empty()) {
    Error("invalid params,add board failed");
    return PARAMS_ERROR;
  }
  Info("a_ip {}  b_ip {}", a_ip, b_ip);

  //根据环境参数获取实力号
  std::vector<std::string_view> instanceVec =
      absl::StrSplit(instance, absl::ByAnyChar("|"));
  std::string nodeRoleStr =
      xbrother::EnvVar::GetInstance()->GetEnvString("NODE_ROLE");
  int nodeRole;
  if (absl::SimpleAtoi(nodeRoleStr, &nodeRole) == false) {
    nodeRole = 0;
  }
  if (instanceVec.size() < nodeRole + 1) {
    instance = instanceVec[0];
  } else {
    instance = instanceVec[nodeRole];
  }

  //区分单双网
  std::shared_ptr<NetParam> netParam =
      std::make_shared<NetParam>(a_ip, b_ip, std::stoi(port));

  std::string connectTimeoutStr = std::string(transferParams["connectTimeout"]);
  std::string reconnectRetriesStr = std::string(transferParams["reconnectRetries"]);
  std::string reconnectIntervalStr = std::string(transferParams["reconnectInterval"]);
  int tmpVal;
  if (!connectTimeoutStr.empty() && absl::SimpleAtoi(connectTimeoutStr, &tmpVal) && tmpVal > 0)
    netParam->connectTimeout = tmpVal;
  if (!reconnectRetriesStr.empty() && absl::SimpleAtoi(reconnectRetriesStr, &tmpVal) && tmpVal >= 0)
    netParam->reconnectRetries = tmpVal;
  if (!reconnectIntervalStr.empty() && absl::SimpleAtoi(reconnectIntervalStr, &tmpVal) && tmpVal > 0)
    netParam->reconnectInterval = tmpVal;

  Info("netParam connectTimeout:{} reconnectRetries:{} reconnectInterval:{}",
       netParam->connectTimeout, netParam->reconnectRetries, netParam->reconnectInterval);

  if (b_ip.empty() || b_ip == "0.0.0.0" || b_ip == a_ip)
    conn = std::make_shared<IEC61850Singleconnection>(netParam);
  else
    conn = std::make_shared<IEC61850connection>(netParam);

  if (savePath.empty() || savePath == "\"\"") blobOption = false;
  std::cout << savePath << blobOption << std::endl;
  if (timezone.empty()) timezone = "8";

  std::shared_ptr<IEC61850Model> iec61850Model =
      std::make_shared<IEC61850Model>(timezone, blobOption, instance, board,
                                      conn);

  //加载设备
  auto iec61850_board = std::dynamic_pointer_cast<IEC61850Board>(board);
  iec61850_board->model = iec61850Model;
  conn->model_ = iec61850_board->model;
  {
    std::lock_guard<std::mutex> lock(mtx_boards_);
    board->agent_ = weak_from_this();
    boards_.push_back(board);
    boards_by_id_[board->board_info_->resource_id] =
        board;  // 设置从 boardid 找到 board
  }

  /* 3. 注册业务的builder */
  if (!iec61850_board->readSpotMap.empty())
    iec61850Model->withBusinesses(IEC61850reader::build);
  if (blobOption) iec61850Model->withBusinesses(IEC61850FileControllor::build);
  if (!iec61850_board->reportMap.empty())
    iec61850Model->withBusinesses(IEC61850reportpool::build);
  iec61850Model->withBusinesses(IEC61850Controller::build);
  iec61850Model->withBusinesses(IEC61850WriteController::build);
  iec61850Model->withBusinesses(SettingGroupManager::build);

  iec61850Model->buildBusinesses();

  //先判断board状态再采集
  if (board->status_.Value() != XbrotherStatus::StopCollect) {
    auto err = conn->Connect();
    if (err != IED_ERROR_OK) {
      Info("connect err :{}", err);
    } else {
      for (auto& business : iec61850Model->businessPool) {
        business.second->start();
      }
    }
  }

  return 0;
}

int IEC61850Agent::StartCollectAfterInit() {
  if (isInit_) {
    return 0;
  }
  ResetAgent();
  isInit_ = true;
  return 0;
}

int IEC61850Agent::UpdateBoard(std::shared_ptr<Board> board) {
  DelBoardNoReset(board->board_info_->resource_id);
  AddBoard(board);
  return 0;
}
int IEC61850Agent ::ResetAgent() {
  for (auto& brd : boards_) {
    brd->Deleted = true;
  }
  collectScheduler->Concurrency(0, "collect");  //停止所有采集线程
  blobScheduler->Concurrency(0, "blob");
  //重新排列业务池
  collectPool.clear();
  blobPool.clear();
  for (auto brd : boards_) {
    brd->Deleted = false;
    auto iec61850board = std::dynamic_pointer_cast<IEC61850Board>(brd);
    for (auto& par : iec61850board->model->businessPool) {
      if (par.first == "reader" || par.first == "reportPool") {
        collectPool.push_back(par.second);
      }
      if (par.first == "filecontrollor") blobPool.push_back(par.second);
    }
  }

  if (boards_.size() <= 0) return 0;
  int collectThreadnum = 1;
  int blobThreadnum = 1;
  //给采集线程分配业务数量
  if (collectPool.size() % 10 > 0) {
    collectThreadnum = collectPool.size() / 10 + 1;
  } else {
    collectThreadnum = collectPool.size() / 10;
  }
  if (collectThreadnum < 1 || collectThreadnum > 64) {
    collectThreadnum = 1;
  }
  collectScheduler->Concurrency(collectThreadnum, "collect");

  //给录波线程分配录波业务数量
  if (blobPool.size() % 10 > 0) {
    blobThreadnum = blobPool.size() / 10 + 1;
  } else {
    blobThreadnum = blobPool.size() / 10;
  }
  if (blobThreadnum < 1 || blobThreadnum > 64) {
    blobThreadnum = 1;
  }
  blobScheduler->Concurrency(blobThreadnum, "blob");

  return 0;
}

int IEC61850Agent ::UpdateScheduler(
    std::shared_ptr<IEC61850Board> iec61850board) {
  // for (auto& brd : boards_) {
  //   brd->Deleted = true;
  // }
  // collectScheduler->Concurrency(0);  //停止所有采集线程
  // blobScheduler->Concurrency(0);
  // //重新排列业务池
  // collectPool.clear();
  // blobPool.clear();
  // for (auto brd : boards_) {
  //   brd->Deleted = false;
  //   auto iec61850board = std::dynamic_pointer_cast<IEC61850Board>(brd);
  //   // par.first == "reader" ||
  //   for (auto& par : iec61850board->model->businessPool) {
  //     if (par.first == "reader" || par.first == "reportPool") {
  //       collectPool.push_back(par.second);
  //     }
  //     if (par.first == "filecontrollor") blobPool.push_back(par.second);
  //   }
  // }

  // if (boards_.size() <= 0) return 0;
  // int collectThreadnum = 1;
  // int blobThreadnum = 1;
  // //给采集线程分配业务数量
  // if (collectPool.size() % 5 > 0) {
  //   collectThreadnum = collectPool.size() / 5 + 1;
  // } else {
  //   collectThreadnum = collectPool.size() / 5;
  // }
  // if (collectThreadnum < 1 || collectThreadnum > 64) {
  //   collectThreadnum = 1;
  // }
  // collectScheduler->Concurrency(collectThreadnum);

  // //给录波线程分配录波业务数量
  // if (blobPool.size() % 5 > 0) {
  //   blobThreadnum = blobPool.size() / 5 + 1;
  // } else {
  //   blobThreadnum = blobPool.size() / 5;
  // }
  // if (blobThreadnum < 1 || blobThreadnum > 64) {
  //   blobThreadnum = 1;
  // }
  // blobScheduler->Concurrency(blobThreadnum);

  return 0;
}