#include "iec61850_agent.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>
#include <absl/strings/strip.h>
#include <stdio.h>

#include <mutex>
#include <string_view>

#include "iec61850/iec61850model.h"
#include "iec61850/iec61850report.h"
#include "iec61850_board.h"
#include "iostream"
#include "protocol/iec61850_command.h"
#include "spot_value_manager.h"
#include "util/util.h"

// transfer=UdpServerTransfer;port=162;timeout=4000
IEC61850Agent::IEC61850Agent(const std::string& params, std::shared_ptr<IBlobPusher> iblobpusher)
    : AbstractAgent(params), iblobpusher(iblobpusher) {
  trapThread_ = std::thread(&IEC61850Agent::StartTrap, this, (params));
}

IEC61850Agent::~IEC61850Agent() {
  if (trapThread_.joinable()) {
    trapThread_.join();
  }
}

// 判读是否要新建一个agent
// 因为iec61850暂时支持一种通信协议mms，所以全部的board都放入同一个agent内，即返回0
int IEC61850Agent::Match(std::string params) {
  // std::map<std::string_view, std::string_view> paramKV = absl::StrSplit(params, absl::ByAnyChar(";="));

  // auto transfer = paramKV["transfer"];

  // if (transfer == "doubleipTcpTransfer") {
  //   if (paramKV["ip1"] != params_["ip1"] || paramKV["ip2"] != params_["ip2"] || paramKV["port"] != params_["port"]){
  //     return -1;
  //   }
  // }
  return 0;
}

// 每个回调函数传入
// 1. addvalue函数的地址(这个好像不用传...，直接去instance找即可)
// 2. report 的dataset
// 3. report对应的测点的id
// 4. report对应的测点的spot info
void reportCallbackFunction(void* parameter, ClientReport report) {
  auto reportcontroller = (ReportController*)parameter;
  auto board = reportcontroller->model->board;

  auto iec61850_board = static_cast<IEC61850Board*>(board);
  // std::shared_ptr<IEC61850Command> cmd = std::dynamic_pointer_cast<IEC61850Command>(board->read_commands_[0]);

  iec61850_board->reportMap_mu.lock();
  auto spot_list = iec61850_board->reportMap_.at(reportcontroller->refwithoutinstance);
  iec61850_board->reportMap_mu.unlock();

  MmsValue* dataSetValues = ClientReport_getDataSetValues(report);

  // printf("received report for %s with rptId %s\n", ClientReport_getRcbReference(report),
  // ClientReport_getRptId(report)); if(reportcontroller->datasetRef.find("YX")!=std::string::npos){
  //     auto entryid = ClientReport_getEntryId(report);
  //     uint8_t *id = MmsValue_getOctetStringBuffer(entryid);
  //     for(auto i=0;i<8;i++){
  //         reportcontroller->mms_entryid[i] = id[i];
  //     }
  // }

  time_t unixTime = std::time(nullptr);
  if (ClientReport_hasTimestamp(report)) {
    unixTime = ClientReport_getTimestamp(report) / 1000;
#ifdef WIN32
    char* timeBuf = ctime(&unixTime);
#else
    char timeBuf[30];
    ctime_r(&unixTime, timeBuf);
#endif
    // printf("  report contains timestamp (%u): %s", (unsigned int) unixTime, timeBuf);
  }

  std::vector<SpotValue> valList;
  if (!dataSetValues) {
    return;
  }

  int i;
  for (i = 0; i < spot_list.size(); i++) {
    char valBuffer[500];
    sprintf(valBuffer, "no value");

    MmsValue* value = MmsValue_getElement(dataSetValues, i);
    if (value) {
      auto& spotinfo = spot_list[i];

      // 判断spot类型
      std::string val_str = "";

      auto& index = spotinfo->valueIndex;
      for (auto iter = index.begin(); iter != index.end(); iter++) {
        value = MmsValue_getElement(value, std::atoi(iter->c_str()));
      }

      if (value == NULL) {
        MmsValue_printToBuffer(value, valBuffer, 500);
        val_str = std::string(valBuffer);
      } else if (spotinfo->valueType == "float") {
        val_str = std::string(std::to_string(MmsValue_toFloat(value)));
      } else if (spotinfo->valueType == "bool") {
        val_str = std::string(std::to_string(MmsValue_getBoolean(value)));
      } else if (spotinfo->valueType == "int") {
        val_str = std::string(std::to_string(MmsValue_toInt32(value)));
      } else {
        MmsValue_printToBuffer(value, valBuffer, 500);
        val_str = std::string(valBuffer);  //这里直接把所有信息扔上来，不仅仅取数据信息
      }

      valList.emplace_back(spotinfo->id, spotinfo->resource_id, val_str, XbrotherStatus::Normal, unixTime);
    }

    // LinkedList entry = LinkedList_get(dataSetDirectory, i);
    // char* entryName = (char*) entry->data;
    // printf("  %s (included for reason %i): %s\n", entryName, reason, valBuffer);
  }
  SpotValue brdVal;
  brdVal.resource_id = board->board_info_->resource_id;
  brdVal.status = board->status_.Value();  // board->status_.Value();
  brdVal.value = std::to_string((int)brdVal.status);
  brdVal.timestamp = std::time(nullptr);
  SpotValueManager::Instance().AddValue(brdVal, valList);
}

int IEC61850Agent::DelBoard(std::string resource_id) {
  std::lock_guard<std::mutex> lock(mtx_boards_);

  if (auto brd = boards_by_id_.find(resource_id); brd != boards_by_id_.end()) {
    brd->second->Deleted = true;
    brd->second->agent_.reset();
    boards_.remove(brd->second);
    boards_by_id_.erase(brd);
  }

  return 0;
}

// 新建板卡的时候被调用，把板卡信息添加到agent上
// 这里要在agent上做一个映射，告诉iec61850board，每个report对应哪个board中的第几个测点，也就是 spot.resourceid -> report
// 每个回调函数传入
// 1. addvalue函数的地址(这个好像不用传...，直接去instance找即可)
// 2. report 的dataset
// 3. report对应的测点的id
// 4. report对应的测点的spot info
int IEC61850Agent::AddBoard(std::shared_ptr<Board> board) {
  /* 读board的信息 */
  std::lock_guard<std::mutex> lock(mtx_boards_);
  // paramLine_ = board->board_info_->transfer_param;

  std::map<std::string_view, std::string_view> params =
      absl::StrSplit(board->board_info_->transfer_param, absl::ByAnyChar(";="));

  std::string a_ip = std::string(params["ip1"]);
  std::string b_ip = std::string(params["ip2"]);  // b 网ip

  std::cout << "agent add bord ip:" << a_ip << std::endl;

  auto b_port = std::string(params["port"]);

  std::map<std::string_view, std::string_view> p_params =
      absl::StrSplit(board->board_info_->protocol_param, absl::ByAnyChar(";="));
  std::string b_instance = std::string(p_params["instance"]);  // instance 我认为是不属于模板信息的

  limit_interval = board->board_info_->limit_interval;  //设置采集间隔

  boards_.push_back(board);
  boards_by_id_[board->board_info_->resource_id] = board;  // 设置从 boardid 找到 board

  /* 先判断是否能连上 */
  auto model = new iec61850model(b_instance, board.get());
  auto error = model->Connect(a_ip, b_ip, std::atoi(b_port.c_str()));
  std::cout << error << std::endl;

  if (error != IED_ERROR_OK) {  // 使得连接失败也不会挂掉
    auto iec61850_board = std::static_pointer_cast<IEC61850Board>(board);
    iec61850_board->model = std::shared_ptr<iec61850model>(model);
    // model->reportpool.startTrap();
    // model->filecontrollor.startTrap();
    // model->controller.startTrap();
    std::cout << "exit!!!" << std::endl;
    board->status_.StopCollet();
    return -1;
  }

  /* 录播地址和间隔设置 */
  std::string localpath = std::string(p_params["localpath"]);
  std::string remotepath = std::string(p_params["remotepath"]);
  std::string comtrade_interval = std::string(p_params["comtrade_interval"]);
  std::cout << localpath << remotepath << comtrade_interval << std::endl;

  if (localpath.length() != 0 && remotepath.length() != 0 && comtrade_interval.length() != 0) {
    std::cout << localpath << remotepath << comtrade_interval << std::endl;
    model->filecontrollor.limit_interval = std::atoi(comtrade_interval.c_str());
    model->filecontrollor.Connect(localpath, remotepath);
  }

  auto iec61850_board = std::static_pointer_cast<IEC61850Board>(board);
  iec61850_board->model = std::shared_ptr<iec61850model>(model);
  // std::shared_ptr<IEC61850Command> cmd = std::dynamic_pointer_cast<IEC61850Command>(board->read_commands_[0]);
  for (auto& reportItem : iec61850_board->reportMap_) {
    auto reportref = reportItem.first;
    std::cout << "report reference : " << reportref << std::endl;

    model->reportpool.AddReportFromRef(reportref);
    auto& report = model->reportpool.Pool[reportref];
    std::cout << "report dataset reference : " << report.datasetRef << std::endl;

    if (reportref.find("BR") != std::string::npos) {  //如果是有缓冲report
      std::cout << "this is a buffered report" << std::endl;
      char buf[8] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
      report.SetEntryId(buf);
    }

    // 这里应该传入 addvalue函数的地址 report 的dataset，report对应的测点的id，report对应的测点的spot info
    report.Install(reportCallbackFunction, &report);
    report.SetTrgOps(TRG_OPT_ALL);
    report.Enable();
  }

  model->reportpool.startTrap();
  model->filecontrollor.startTrap();
  model->controller.startTrap();

  board->agent_ = weak_from_this();
  // this->icdboard.AddModel(board->board_info_->resource_id, model);
  // board->status_.StartCollect();

  //  Reset();
  return 0;
}

// param是输入agent的信息,即command
// 这个循环读取GI就好了
void IEC61850Agent::StartTrap(std::string params) {
  std::this_thread::sleep_for(std::chrono::milliseconds(1000));
  while (limit_interval != 0) {
    std::cout << "GI" << std::endl;
    {
      std::lock_guard<std::mutex> lock(mtx_boards_);

      if (boards_.size() == 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(limit_interval));
        continue;
      }
      for (auto& board : boards_) {
        std::this_thread::sleep_for(std::chrono::milliseconds((int)(limit_interval / boards_.size())));
        auto iec61850_board = std::static_pointer_cast<IEC61850Board>(board);
        iec61850_board->model->reportpool.GIALL();
      }
    }
  }
}
