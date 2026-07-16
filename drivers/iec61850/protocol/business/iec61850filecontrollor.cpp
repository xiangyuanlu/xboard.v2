//
// Created by QT-20210609 on 2022/4/28.
//

#include "iec61850filecontrollor.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>
#include <absl/strings/strip.h>

#include <algorithm>
#include <cstring>
#include <regex>

#include "../iec61850_agent.h"
#include "../iec61850_board.h"
#include "iec61850model.h"
std::vector<std::string> times = {"%y", "%m", "%d", "%h", "%M", "%s", "%S"};

IEC61850FileControllor::IEC61850FileControllor(std::shared_ptr<IEC61850Model> model) {
  this->model = model;
  run = false;
  maxTimestamp = GetLastBlobTime(model->board.lock()->board_info_->resource_id);
  maxTimestamp = -1;
}

IEC61850FileControllor::~IEC61850FileControllor() {}

struct dlparam {
  IEC61850Agent* agent;
  std::string path;
};

struct dlbuffer {
  std::vector<uint8_t> buffer;
  int len = 0;
};

static bool downloadRecallback(void* parameter, uint8_t* buffer,
                               uint32_t bytesRead) {
  dlbuffer* dlbuf = (dlbuffer*)parameter;
  dlbuf->buffer.resize(dlbuf->len + bytesRead);
  std::copy_n(buffer, bytesRead, dlbuf->buffer.begin() + dlbuf->len);
  dlbuf->len += bytesRead;
  return true;
}

static bool tarHandler(void* parameter, uint8_t* buffer, uint32_t bytesRead) {
  auto param = (dlparam*)parameter;

  std::string& filename = param->path;
  auto rallfilename =
      filename.substr(filename.find_last_of("/") + 1, filename.size());
  std::cout << rallfilename << std::endl;

  auto agent = param->agent;

  PosixTarHeader header;                                 //包头
  lindenb::io::init(&header);                            //初始化包头
  lindenb::io::filename(&header, rallfilename.c_str());  //包头添加文件名
  header.typeflag[0] = 0;
  lindenb::io::size((void*)&header, bytesRead);  //包头添加大小
  lindenb::io::checksum((void*)&header);         //包头添加校验和
  agent->iblobpusher->Write(&header,
                            sizeof(PosixTarHeader));  //录波pusher写入包头

  //包体存在写入包体
  if (bytesRead > 0) {
    agent->iblobpusher->Write(buffer, bytesRead);
  }

  // add \0 to 对齐
  if ((bytesRead % sizeof(PosixTarHeader)) != 0) {
    auto difference =
        sizeof(PosixTarHeader) - (bytesRead % sizeof(PosixTarHeader));
    void* buffer = malloc(sizeof(char) * difference);
    memset(buffer, '\0', difference);
    agent->iblobpusher->Write(buffer, difference);
    free(buffer);
  }
  return true;
}

bool IEC61850FileControllor::collect() {
  std::this_thread::sleep_for(std::chrono::milliseconds(20));
  if (!run) return false;
  IedClientError error;

  int64_t timeNow = getMillisecondTimeNow();
  if (timeNow - lastTime < limit_interval) return false;
  lastTime = timeNow;

  auto temModel = model.lock();
  if (temModel == nullptr) {
    Error("model is null");
    return false;
  }
  auto temBoard = temModel->board.lock();
  if (temBoard == nullptr) {
    Error("board is null");
    return false;
  }
  // 1.sleep
  {
    if (temModel->conn == nullptr || temModel->conn->getTerminalFlag() == false) {
      Info("board {} file controller exit", temBoard->board_info_->resource_id);
      return false;
    }
  }

  // 维护期（UpdateBoard/DelBoard 进行中）跳过本轮采集与状态推送，
  // 避免连接重建窗口期向上层误报"通信中断"测点
  if (this->IsBoardInMaintenance()) return false;


  if (this->getBoardStatus() == XbrotherStatus::StopCollect) return false;
  if (this->getBoardStatus() == XbrotherStatus::CommunicationError) {
    return false;
  }
  if (!temModel->conn->available()) return false;
  // Info("board {} start blob ", model->board->board_info_->resource_id);
  //  std::cout << "board:  " << model->board->board_info_->resource_id
  //            << "start blob" << std::endl;
  //  3.设定变量
  int64_t roundMaxtimestamp = 0;  //这一轮最大的时间戳

  // 4.获取目录
  LinkedList remoteDirectory = IedConnection_getFileDirectory(
      temModel->conn->GetRunningConn(), &error, destiDirectoryPath.c_str());
  if (error != IED_ERROR_OK) {
    Error("board {}  Error retrieving file directory",
          temBoard->board_info_->resource_id);
    return false;
  }

  // 5.进入目录中处理文件
  LinkedList directoryEntry = LinkedList_getNext(remoteDirectory);
  while (directoryEntry != NULL) {
    FileDirectoryEntry entry = (FileDirectoryEntry)directoryEntry->data;

    std::string filename = FileDirectoryEntry_getFileName(entry);
    // std::string timestamp =
    //     filename.substr(filename.size() - 23, 19);  // filename包括了时间戳

    auto rallfilename =
        filename.substr(filename.find_last_of("/") + 1, filename.size());

    int64_t timestamp = getTimestampOfFile(rallfilename);

    // //重复的代码，但不能去掉
    // timestamp = timestamp.erase(timestamp.find("_"), 1);
    // timestamp = timestamp.erase(timestamp.find("_"), 1);
    auto thisRoundTimestamp = timestamp;
    Debug("blob maxTimestamp {}, thisRoundTimestamp {}, rallfilename {}, path {}", this->maxTimestamp, thisRoundTimestamp, rallfilename, filename);
    if (this->maxTimestamp < thisRoundTimestamp) {
      if (roundMaxtimestamp < thisRoundTimestamp) {  //本轮采集的最大值
        roundMaxtimestamp = thisRoundTimestamp;
      }

      auto abstract_agent = temBoard->agent_.lock();
      auto iec61850_agent =
          std::dynamic_pointer_cast<IEC61850Agent>(abstract_agent);

      //后缀
      std::string suffix =
          rallfilename.substr(rallfilename.find_last_of(".") + 1,
                              rallfilename.size());  //录播文件的拓展名，后缀
      std::string filename_without_suffix =
          rallfilename.substr(0, rallfilename.size() - suffix.size());
      // key：加上设备id的1录波文件名
      std::string key = temBoard->board_info_->resource_id + "|" +
                        filename_without_suffix + "tar";
      auto& comtrade = this->comtradePool[key];
      auto iter = comtrade.key_path.find(suffix);
      if (iter == comtrade.key_path.end()) {
        comtrade.key_path[suffix] = filename;
        comtrade.count++;
      }

      if (comtrade.count == 4) {
        BlobInfo info;
        info.Key = key;
        info.Mime = "application/x-tar";
        info.prvParam = "/buckets/comtrade/objects/";
        int retOpen = -1, retWrite = -1, retClose = -1;
        {
          std::lock_guard<std::mutex> mu(iec61850_agent->mu_blobpusher);
          retOpen = iec61850_agent->iblobpusher->Open(info);
          Info("open blob  {} ", retOpen);
          if (retOpen == 0) {
            struct dlparam param;
            for (auto& iter : comtrade.key_path) {
              param.agent = iec61850_agent.get();
              param.path = iter.second;

              dlbuffer* dlbuf = new dlbuffer;
              IedConnection_getFile(temModel->conn->GetRunningConn(), &error,
                                    param.path.c_str(), downloadRecallback,
                                    dlbuf);

              tarHandler(&param, &(dlbuf->buffer[0]), dlbuf->len);
              delete dlbuf;
              // IedConnection_getFile(this->model->conn->GetRunningConn(),
              // &error, param.path.c_str(), downloadHandler, &param);
            }

            PosixTarHeader header;
            //初始化结构体header
            std::memset((void*)&header, 0, sizeof(PosixTarHeader));
            Info("录波打包完成 board :{}", temBoard->board_info_->resource_id);

            iec61850_agent->iblobpusher->Write(&header, sizeof(PosixTarHeader));
            retWrite = iec61850_agent->iblobpusher->Write(
                &header, sizeof(PosixTarHeader));
            retClose = iec61850_agent->iblobpusher->Close();

            Info("IEC61850录波:  ResourceID: {}  filename : {}  rallfilename :{} result :{}",
                 temBoard->board_info_->resource_id, filename, rallfilename, retWrite);
          }
        }
        //录波推送失败上次录波时间还不能刷新
        if (retOpen == 0 && retWrite == 0 && retClose == 0) {
          if (roundMaxtimestamp > this->maxTimestamp) {
            this->maxTimestamp = roundMaxtimestamp;
            SetLastBlobTime(temBoard->board_info_->resource_id,
                            roundMaxtimestamp);
          }
        }
        comtradePool.erase(key);
      }
    }

    directoryEntry = LinkedList_getNext(directoryEntry);
  }
  for (auto it = comtradePool.begin(); it != comtradePool.end();) {
    if (pushBlob(it->first, it->second)) {
      it = comtradePool.erase(it);
    } else {
      it++;
    }
  }
  // 6.退出目录的资源释放
  LinkedList_destroyDeep(
      remoteDirectory,
      (LinkedListValueDeleteFunction)FileDirectoryEntry_destroy);

  return true;
}

bool IEC61850FileControllor::start() {
  run = true;
  //预处理录波文件规则
  // originFileRules.emplace_back("vamp_%dd-%mm-%yyyy_%hh-%MM-%ss");
  // originFileRules.emplace_back("%yyyy%mm%dd_%hh%MM%ss_%SSS");
  preprocess();
  return true;
}

bool IEC61850FileControllor::exit() {
  run = false;
  return true;
}

bool IEC61850FileControllor::restart() {
  return start();
}

long long IEC61850FileControllor::GetLastBlobTime(std::string& board_id) {
  std::lock_guard<std::mutex> lock(blobtimeFileLock);
  std::string blobBoardTimefile = ".iec61850BlobTime" + board_id + ".txt";
  std::ifstream fin(blobBoardTimefile);
  long long blobLast = 0;
  if (!fin) {
    std::ofstream fout(blobBoardTimefile);
    if (fout) {
      fout << blobLast;
      fout.close();
    }
  } else {
    fin >> blobLast;
    fin.close();
  }
  return blobLast;
}

void IEC61850FileControllor::SetLastBlobTime(std::string board_id,
                                             long long t) {
  std::lock_guard<std::mutex> lock(blobtimeFileLock);
  std::string blobBoardTimefile = ".iec61850BlobTime" + board_id + ".txt";
  std::ofstream fout(blobBoardTimefile);
  if (fout) {
    fout.clear();
    fout << t;
    fout.close();
  }
}

int64_t IEC61850FileControllor::getMillisecondTimeNow() {
  std::chrono::time_point<std::chrono::system_clock, std::chrono::milliseconds>
      tp = std::chrono::time_point_cast<std::chrono::milliseconds>(
          std::chrono::system_clock::now());
  auto tmp = std::chrono::duration_cast<std::chrono::milliseconds>(
      tp.time_since_epoch());
  return tmp.count();
}

bool IEC61850FileControllor::pushBlob(const std::string& key, const iec61850comtrade& comtrade) {
  auto temModel = model.lock();
  if (temModel == nullptr) {
    Error("model is null");
    return false;
  }
  auto temBoard = temModel->board.lock();
  if (temBoard == nullptr) {
    Error("board is null");
    return false;
  }
  auto abstract_agent = temBoard->agent_.lock();
  auto iec61850_agent = std::dynamic_pointer_cast<IEC61850Agent>(abstract_agent);
  IedClientError error;

  if (comtrade.count == 4 ||
      (comtrade.key_path.find("dat") != comtrade.key_path.end() && comtrade.key_path.find("cfg") != comtrade.key_path.end())) {
    auto filename = key.substr(key.find_last_of("|") + 1, key.size());
    int64_t timestamp = getTimestampOfFile(filename);
    // auto rallfilename =
    //     filename.substr(filename.find_last_of("/") + 1, filename.size());
    // std::string suffix =
    //     rallfilename.substr(rallfilename.find_last_of(".") + 1,
    //                         rallfilename.size());  //录播文件的拓展名，后缀
    // std::string filename_without_suffix =
    //     rallfilename.substr(0, rallfilename.size() - suffix.size());
    // std::string key = temBoard->board_info_->resource_id + "|" +
    //                   filename_without_suffix + "tar";
    BlobInfo info;
    info.Key = key;
    info.Mime = "application/x-tar";
    info.prvParam = "/buckets/comtrade/objects/";
    int retOpen = -1, retWrite = -1, retClose = -1;
    {
      std::lock_guard<std::mutex> mu(iec61850_agent->mu_blobpusher);
      retOpen = iec61850_agent->iblobpusher->Open(info);
      Info("open blob  {} ", retOpen);
      if (retOpen == 0) {
        struct dlparam param;
        for (auto& iter : comtrade.key_path) {
          param.agent = iec61850_agent.get();
          param.path = iter.second;

          dlbuffer* dlbuf = new dlbuffer;
          IedConnection_getFile(temModel->conn->GetRunningConn(), &error,
                                param.path.c_str(), downloadRecallback,
                                dlbuf);

          tarHandler(&param, &(dlbuf->buffer[0]), dlbuf->len);
          delete dlbuf;
          // IedConnection_getFile(this->model->conn->GetRunningConn(),
          // &error, param.path.c_str(), downloadHandler, &param);
        }

        PosixTarHeader header;
        //初始化结构体header
        std::memset((void*)&header, 0, sizeof(PosixTarHeader));
        Info("录波打包完成 board :{}", temBoard->board_info_->resource_id);

        iec61850_agent->iblobpusher->Write(&header, sizeof(PosixTarHeader));
        retWrite = iec61850_agent->iblobpusher->Write(
            &header, sizeof(PosixTarHeader));
        retClose = iec61850_agent->iblobpusher->Close();

        Info("IEC61850录波:  ResourceID: {}  filename : {}   result :{}",
             temBoard->board_info_->resource_id, key, retWrite);
      }
    }
    // 录波推送失败上次录波时间还不能刷新
    if (retOpen == 0 && retWrite == 0 && retClose == 0) {
      if (timestamp > this->maxTimestamp) {
        this->maxTimestamp = timestamp;
        SetLastBlobTime(temBoard->board_info_->resource_id,
                        timestamp);
      }
      return true;
    }
  }
  Info("pushblob failed: {}", key);
  return false;
}

void IEC61850FileControllor::preprocess() {
  fileRulesAndOrders.clear();
  for (auto& originrule : originFileRules) {
    fileRulesAndOrders.emplace_back(preprocessFileNameRule(originrule));
  }
}

int64_t IEC61850FileControllor::getTimestampOfFile(const std::string& fileName) {
  for (auto& pair : fileRulesAndOrders) {
    auto resTime = getTimestampFromName(fileName, pair.first, pair.second);
    if (resTime > 0) {
      return resTime;
    }
  }
  return 0;
}

int64_t IEC61850FileControllor::getTimestampFromName(const std::string& fileName, const std::string& nameRule, std::vector<std::pair<std::string_view, size_t>>& timeOrder) {
  //获取映射
  std::unordered_map<std::string_view, size_t> timeOrderMap;
  for (size_t i = 0; i < timeOrder.size(); i++) {
    timeOrderMap[timeOrder[i].first] = timeOrder[i].second;
  }
  //提取文件名中的时间
  std::regex pattern(nameRule);
  std::smatch match;
  try {
    if (!std::regex_search(fileName, match, pattern)) {
      return 0;
    }
  } catch (const std::exception& e) {
    Error("board {} get time from blobfile error : {}", model.lock()->board.lock()->board_info_->resource_id, e.what());
    return 0;
  }

  int64_t resTime = 0;
  for (uint i = 0; i < timeOrder.size(); i++) {
    int64_t conrrectVal = std::pow(10, 13) / std::pow(10, i * 2);
    if (i == 6) {
      conrrectVal = std::pow(10, 13) / std::pow(10, i * 2 + 1);
    }
    resTime += std::stoi(match.str(timeOrderMap[times[i]] + 1)) * conrrectVal;
  }
  return resTime;
}

std::pair<std::string, std::vector<std::pair<std::string_view, size_t>>>
IEC61850FileControllor::preprocessFileNameRule(const std::string& nameRule) {
  std::string ruleCopy = nameRule;
  std::vector<std::pair<std::string_view, size_t>> timeOrders;
  //字符串替换
  for (auto& singleTime : times) {
    size_t pos = nameRule.find(singleTime);
    if (pos == std::string::npos)
      continue;
    int nums = 1;
    int i = 2;
    while (1) {
      if (pos + i < nameRule.length() && singleTime[1] == nameRule[pos + i]) {
        nums++;
      } else {
        ruleCopy.replace(ruleCopy.find(singleTime), size_t(nums + 1), "(\\d{" + std::to_string(nums) + "})");
        break;
      }
      i++;
    }
    timeOrders.emplace_back(std::pair<std::string_view, size_t>(singleTime, pos));
  }
  ////获取时间次序
  std::sort(timeOrders.begin(), timeOrders.end(), [](const auto& left, const auto& right) {
    return left.second < right.second;
  });
  for (size_t i = 0; i < timeOrders.size(); i++) {
    timeOrders[i].second = i;
  }
  return std::make_pair(ruleCopy, timeOrders);
}

std::pair<std::string, std::shared_ptr<iec61850::IBusiness>> IEC61850FileControllor::build(
    std::shared_ptr<IEC61850Board> iec61850Board) {
  auto filecontrollor =
      std::make_shared<IEC61850FileControllor>(iec61850Board->model);

  std::map<std::string_view, std::string_view> p_params = absl::StrSplit(
      iec61850Board->board_info_->protocol_param, absl::ByAnyChar(";="));
  std::map<std::string_view, std::string_view> t_params =
      absl::StrSplit(iec61850Board->board_info_->transfer_param, absl::ByAnyChar(";="));

  std::string localpath = std::string(p_params["localpath"]);
  std::string remotepath = std::string(p_params["remotepath"]);
  std::string blobFileNameRule = std::string(p_params["blobFileNameRule"]);
  std::string comtrade_interval = std::string(p_params["comtrade_interval"]);
  if (localpath.empty()) localpath = std::string(t_params["localpath"]);
  if (remotepath.empty()) remotepath = std::string(t_params["remotepath"]);
  if (comtrade_interval.empty()) comtrade_interval = std::string(t_params["comtrade_interval"]);
  if (blobFileNameRule.empty()) blobFileNameRule = std::string(t_params["blobFileNameRule"]);

  if (remotepath.length() != 0 && comtrade_interval.length() != 0) {
    filecontrollor->limit_interval = std::stoi(comtrade_interval);
    filecontrollor->localDirectoryPath = localpath;
    filecontrollor->destiDirectoryPath = remotepath;
  }

  //获取录波命名规则
  filecontrollor->originFileRules = absl::StrSplit(blobFileNameRule, absl::ByAnyChar("|"));

  return std::pair<std::string, std::shared_ptr<iec61850::IBusiness>>(
      "filecontrollor", filecontrollor);
}