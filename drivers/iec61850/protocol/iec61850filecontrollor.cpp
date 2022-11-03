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

iec61850filecontrollor::iec61850filecontrollor(IEC61850model* model) {
  this->model = model;
  this->maxTimestamp = 0;
}

iec61850filecontrollor::~iec61850filecontrollor() {}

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

bool iec61850filecontrollor::collect() {
  if (!run) return false;
  IedClientError error;

  auto now = std::chrono::system_clock::now();
  time_t timeNow = std::chrono::system_clock::to_time_t(now);
  if (timeNow - lastTime < (limit_interval / 1000)) return false;
  lastTime = timeNow;
  // 1.sleep
  {
    // std::this_thread::sleep_for(
    //     std::chrono::milliseconds(this->limit_interval));
    std::unique_lock<std::mutex> lock(this->model->conn->mu_cv);
    // this->model->conn->cv.wait_for(
    //     lock, std::chrono::milliseconds(this->limit_interval));
    if (this->model->conn == NULL ||
        this->model->conn->getTerminalFlag() == false) {
      std::cout << "file controller exit" << std::endl;
      return false;
    }
  }

  if (this->getBoardStatus() == XbrotherStatus::StopCollect) return false;
  if (this->getBoardStatus() == XbrotherStatus::CommunicationError) {
    return false;
  }
  if (!this->model->conn->available()) return false;

  // 3.设定变量
  long long roundMaxtimestamp = 0;  //这一轮最大的时间戳

  // 4.获取目录
  LinkedList remoteDirectory = IedConnection_getFileDirectory(
      this->model->conn->GetRunningConn(), &error, destiDirectoryPath.c_str());
  if (error != IED_ERROR_OK) {
    printf("Error retrieving file directory\n");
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
    // std::cout << "录波222" << filename << std::endl;
    std::string timestamp =
        filename.substr(filename.size() - 23, 19);  // filename包括了时间戳
    // std::cout << "录波333" << timestamp << std::endl;

    auto rallfilename =
        filename.substr(filename.find_last_of("/") + 1, filename.size());

    // std::cout << "录波444" << rallfilename << std::endl;
    // std::cout << filename << std::endl;

    timestamp = timestamp.erase(timestamp.find("_"), 1);
    timestamp = timestamp.erase(timestamp.find("_"), 1);
    auto lltimestamp = std::atoll(timestamp.data());
    if (this->maxTimestamp < lltimestamp) {
      if (roundMaxtimestamp < lltimestamp) {  //本轮采集的最大值
        roundMaxtimestamp = lltimestamp;
      }
      auto abstract_agent = this->model->board->agent_.lock();
      auto iec61850_agent =
          std::dynamic_pointer_cast<IEC61850Agent>(abstract_agent);

      std::string suffix =
          rallfilename.substr(rallfilename.find_last_of(".") + 1,
                              rallfilename.size());  //录播文件的拓展名，后缀
      std::string filename_without_suffix =
          rallfilename.substr(0, rallfilename.size() - suffix.size());
      // key：加上设备id的1录波文件名
      std::string key = this->model->board->board_info_->resource_id + "|" +
                        filename_without_suffix + "tar";
      auto& comtrade = this->comtradePool[key];
      comtrade.key_path[suffix] = filename;
      comtrade.count++;

      if (comtrade.count == 4) {
        BlobInfo info;
        info.Key = key;
        info.Mime = "application/x-tar";
        info.prvParam = "/buckets/comtrade/objects/";

        {
          std::lock_guard<std::mutex> mu(iec61850_agent->mu_blobpusher);
          iec61850_agent->iblobpusher->Open(info);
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
          std::memset((void*)&header, 0, sizeof(PosixTarHeader));
          iec61850_agent->iblobpusher->Write(&header, sizeof(PosixTarHeader));
          iec61850_agent->iblobpusher->Write(&header, sizeof(PosixTarHeader));
          iec61850_agent->iblobpusher->Close();

          Info("IEC61850录波:  ResourceID: {}  filename : {}  rallfilename :{}",
               this->model->board->board_info_->resource_id, filename,
               rallfilename);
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
  if (roundMaxtimestamp > this->maxTimestamp)
    this->maxTimestamp = roundMaxtimestamp;

  return true;
}

bool iec61850filecontrollor::start() {
  run = true;
  // fileCollector = std::thread(&iec61850filecontrollor::trap, this);
  return true;
}

bool iec61850filecontrollor::exit() {
  // if (fileCollector.joinable()) {
  //   fileCollector.join();
  // }
  run = false;
  return true;
}

bool iec61850filecontrollor::restart() {
  run = true;
  return true;
}

std::pair<std::string, iec61850::IBusiness*> iec61850filecontrollor::build(
    IEC61850Board* board) {
  auto filecontrollor = new iec61850filecontrollor(board->model.get());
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