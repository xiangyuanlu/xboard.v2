//
// Created by QT-20210609 on 2022/4/28.
//

#include "iec61850filecontrollor.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>
#include <absl/strings/strip.h>

#include <algorithm>
#include <cstring>

#include "../iec61850_agent.h"
#include "../iec61850_board.h"
#include "iec61850model.h"

IEC61850filecontrollor::IEC61850filecontrollor(IEC61850model* model) {
  this->model = model;
  run = true;
  maxTimestamp = GetLastBlobTime(model->board->board_info_->resource_id);
}

IEC61850filecontrollor::~IEC61850filecontrollor() {}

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
  printf("received %i bytes\n", bytesRead);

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

bool IEC61850filecontrollor::collect() {
  std::this_thread::sleep_for(std::chrono::milliseconds(20));
  if (!run) return false;
  IedClientError error;

  int64_t timeNow = getMillisecondTimeNow();
  if (timeNow - lastTime < limit_interval) return false;
  lastTime = timeNow;
  // 1.sleep
  {
    // std::this_thread::sleep_for(
    //     std::chrono::milliseconds(this->limit_interval));
    std::unique_lock<std::mutex> lock(this->model->conn->mu_cv);
    if (this->model->conn == NULL ||
        this->model->conn->getTerminalFlag() == false) {
      std::cout << "file controller exit" << std::endl;
      Info("board {} file controller exit",
           model->board->board_info_->resource_id);
      return false;
    }
  }

  if (this->getBoardStatus() == XbrotherStatus::StopCollect) return false;
  if (this->getBoardStatus() == XbrotherStatus::CommunicationError) {
    return false;
  }
  if (!this->model->conn->available()) return false;
  // Info("board {} start blob ", model->board->board_info_->resource_id);
  //  std::cout << "board:  " << model->board->board_info_->resource_id
  //            << "start blob" << std::endl;
  //  3.设定变量
  int64_t roundMaxtimestamp = 0;  //这一轮最大的时间戳

  // 4.获取目录
  LinkedList remoteDirectory = IedConnection_getFileDirectory(
      this->model->conn->GetRunningConn(), &error, destiDirectoryPath.c_str());
  if (error != IED_ERROR_OK) {
    printf("Error retrieving file directory\n");
    Error("board {}  Error retrieving file directory",
          model->board->board_info_->resource_id);
    return false;
  }

  // 5.进入目录中处理文件
  LinkedList directoryEntry = LinkedList_getNext(remoteDirectory);
  while (directoryEntry != NULL) {
    FileDirectoryEntry entry = (FileDirectoryEntry)directoryEntry->data;
    // printf("%s %i %u\n", FileDirectoryEntry_getFileName(entry),
    //        FileDirectoryEntry_getFileSize(entry),
    //        FileDirectoryEntry_getLastModified(entry));

    std::string filename = FileDirectoryEntry_getFileName(entry);
    std::string timestamp =
        filename.substr(filename.size() - 23, 19);  // filename包括了时间戳

    auto rallfilename =
        filename.substr(filename.find_last_of("/") + 1, filename.size());
    //重复的代码，但不能去掉
    timestamp = timestamp.erase(timestamp.find("_"), 1);
    timestamp = timestamp.erase(timestamp.find("_"), 1);
    auto thisRoundTimestamp = std::atoll(timestamp.data());

    if (this->maxTimestamp < thisRoundTimestamp) {
      if (roundMaxtimestamp < thisRoundTimestamp) {  //本轮采集的最大值
        roundMaxtimestamp = thisRoundTimestamp;
      }

      auto abstract_agent = this->model->board->agent_.lock();
      auto iec61850_agent =
          std::dynamic_pointer_cast<IEC61850Agent>(abstract_agent);

      //后缀
      std::string suffix =
          rallfilename.substr(rallfilename.find_last_of(".") + 1,
                              rallfilename.size());  //录播文件的拓展名，后缀
      std::string filename_without_suffix =
          rallfilename.substr(0, rallfilename.size() - suffix.size());
      // key：加上设备id的1录波文件名
      std::string key = this->model->board->board_info_->resource_id + "|" +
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
              IedConnection_getFile(this->model->conn->GetRunningConn(), &error,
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
            Info("录波打包完成 board :{}",
                 model->board->board_info_->resource_id);

            iec61850_agent->iblobpusher->Write(&header, sizeof(PosixTarHeader));
            retWrite = iec61850_agent->iblobpusher->Write(
                &header, sizeof(PosixTarHeader));
            retClose = iec61850_agent->iblobpusher->Close();

            Info(
                "IEC61850录波:  ResourceID: {}  filename : {}  rallfilename "
                ":{} "
                "result :{}",
                this->model->board->board_info_->resource_id, filename,
                rallfilename, retWrite);
          }
        }
        //录波推送失败上次录波时间还不能刷新
        if (retOpen == 0 && retWrite == 0 && retClose == 0) {
          if (roundMaxtimestamp > this->maxTimestamp) {
            this->maxTimestamp = roundMaxtimestamp;
            SetLastBlobTime(this->model->board->board_info_->resource_id,
                            roundMaxtimestamp);
          }
        }
        comtradePool.erase(key);
      }
    }

    directoryEntry = LinkedList_getNext(directoryEntry);
  }
  // 6.退出目录的资源释放
  LinkedList_destroyDeep(
      remoteDirectory,
      (LinkedListValueDeleteFunction)FileDirectoryEntry_destroy);

  return true;
}

bool IEC61850filecontrollor::start() {
  Info("board {} blob start", model->board->board_info_->resource_id);
  run = true;
  return true;
}

bool IEC61850filecontrollor::exit() {
  run = false;
  return true;
}

bool IEC61850filecontrollor::restart() {
  Info("board {} restart blob ", model->board->board_info_->resource_id);
  run = true;
  return true;
}

long long IEC61850filecontrollor::GetLastBlobTime(std::string board_id) {
  std::lock_guard<std::mutex> lock(blobtimeFileLock);
  std::string blobBoardTimefile = ".iec61850BlobTime" + board_id + ".txt";
  std::ifstream fin(blobBoardTimefile);
  long long blobLast = 0;
  if (!fin) {
    // time_t timep;
    // struct tm* tmNow;
    // time(&timep);
    // tmNow = localtime(&timep);
    // char timestamp[255] = "\0";
    // strftime(timestamp, sizeof(timestamp), "%Y%m%d%H%M%S", tmNow);
    // blobLast = std::atoll(timestamp);
    // blobLast = blobLast * 1000;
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

void IEC61850filecontrollor::SetLastBlobTime(std::string board_id,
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

int64_t IEC61850filecontrollor::getMillisecondTimeNow() {
  std::chrono::time_point<std::chrono::system_clock, std::chrono::milliseconds>
      tp = std::chrono::time_point_cast<std::chrono::milliseconds>(
          std::chrono::system_clock::now());
  auto tmp = std::chrono::duration_cast<std::chrono::milliseconds>(
      tp.time_since_epoch());
  return tmp.count();
}

std::pair<std::string, iec61850::IBusiness*> IEC61850filecontrollor::build(
    IEC61850Board* board) {
  auto filecontrollor = new IEC61850filecontrollor(board->model.get());
  if (board->model->GetConnection() == nullptr) {
    return std::pair<std::string, iec61850::IBusiness*>("filecontrollor",
                                                        filecontrollor);
  }
  std::map<std::string_view, std::string_view> p_params =
      absl::StrSplit(board->board_info_->protocol_param, absl::ByAnyChar(";="));

  std::string localpath = std::string(p_params["localpath"]);
  std::string remotepath = std::string(p_params["remotepath"]);
  std::string comtrade_interval = std::string(p_params["comtrade_interval"]);

  if (remotepath.length() != 0 && comtrade_interval.length() != 0) {
    std::cout << localpath << remotepath << comtrade_interval << std::endl;
    filecontrollor->limit_interval = std::stoi(comtrade_interval);
    filecontrollor->localDirectoryPath = localpath;
    filecontrollor->destiDirectoryPath = remotepath;
  }

  return std::pair<std::string, iec61850::IBusiness*>("filecontrollor",
                                                      filecontrollor);
}