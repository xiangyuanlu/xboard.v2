//
// Created by QT-20210609 on 2022/4/28.
//

#include "iec61850filecontrollor.h"

#include <cstring>

#include "../iec61850_agent.h"
#include "iec61850model.h"

iec61850filecontrollor::iec61850filecontrollor(iec61850model* model) {
  this->model = model;
  this->maxTimestamp = 0;
}

iec61850filecontrollor::~iec61850filecontrollor() {
  if (trapThread.joinable()) {
    trapThread.join();
  }
}

struct dlparam {
  IEC61850Agent* agent;
  std::string path;
};

static bool downloadHandler(void* parameter, uint8_t* buffer,
                            uint32_t bytesRead) {
  auto param = (dlparam*)parameter;

  std::string& filename = param->path;
  auto rallfilename =
      filename.substr(filename.find_last_of("/") + 1, filename.size());
  std::cout << rallfilename << std::endl;

  auto agent = param->agent;
  printf("received %i bytes\n", bytesRead);

  PosixTarHeader header;
  lindenb::io::init(&header);
  lindenb::io::filename(&header, rallfilename.c_str());
  header.typeflag[0] = 0;
  lindenb::io::size((void*)&header, bytesRead);
  lindenb::io::checksum((void*)&header);
  agent->iblobpusher->Write(&header, sizeof(PosixTarHeader));
  if (bytesRead > 0) {
    agent->iblobpusher->Write(buffer, bytesRead);
  }

  // add \0 to align
  if ((bytesRead % sizeof(PosixTarHeader)) != 0) {
    auto difference =
        sizeof(PosixTarHeader) - (bytesRead % sizeof(PosixTarHeader));
    void* buffer = malloc(sizeof(char) * difference);
    memset(buffer, '\0', difference);
    agent->iblobpusher->Write(buffer, difference);
    free(buffer);
  }

  // char c = '\0';
  // while ((bytesRead % sizeof(PosixTarHeader)) != 0) {
  //   agent->iblobpusher->Write(&c, sizeof(char));
  //   ++bytesRead;
  // }
  return true;
}

void iec61850filecontrollor::trap() {
  IedClientError error;
  bool moreFollows = false;
  std::this_thread::sleep_for(std::chrono::seconds(1));
  while (1) {
    // 1.sleep
    std::unique_lock<std::mutex> lock(this->model->conn.mu_cv);
    this->model->conn.cv.wait_for(lock,
                                  std::chrono::milliseconds(limit_interval));
    if (this->model->conn.getTerminalFlag() == 0) {
      std::cout << "file controller exit" << std::endl;
      lock.unlock();
      return;
    }
    lock.unlock();

    // 2.设定变量
    long long roundMaxtimestamp = 0;

    // 3.每次查询一下conn的状态吧，连接断掉退出轮询
    if (this->model->conn.getTerminalFlag() == 0) {
      std::cout << "filecontrol trapper exit" << std::endl;
      break;
    }

    // 4.获取目录
    LinkedList remoteDirectory = IedConnection_getFileDirectory(
        this->model->conn.GetRunningConn(), &error, destiDirectoryPath.c_str());
    if (error != IED_ERROR_OK) {
      printf("Error retrieving file directory\n");
      continue;
    }

    // 5.进入目录中处理文件
    LinkedList directoryEntry = LinkedList_getNext(remoteDirectory);
    while (directoryEntry != NULL) {
      FileDirectoryEntry entry = (FileDirectoryEntry)directoryEntry->data;
      // printf("%s %i %u\n", FileDirectoryEntry_getFileName(entry),
      //        FileDirectoryEntry_getFileSize(entry),
      //        FileDirectoryEntry_getLastModified(entry));

      std::string filename = FileDirectoryEntry_getFileName(entry);
      std::string timestamp = filename.substr(filename.size() - 23, 19);

      auto rallfilename =
          filename.substr(filename.find_last_of("/") + 1, filename.size());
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

        std::string suffix = rallfilename.substr(
            rallfilename.find_last_of(".") + 1, rallfilename.size());
        std::string filename_without_suffix =
            rallfilename.substr(0, rallfilename.size() - suffix.size());

        std::string key = this->model->board->board_info_->resource_id + "|" +
                          filename_without_suffix + "tar";
        auto& comtrade = this->comtradePool[key];
        comtrade.key_path[suffix] = filename;
        comtrade.count++;

        if (comtrade.count >= 4) {
          BlobInfo info;
          info.Key = key;
          info.Mime = "application/x-tar";

          {
            std::lock_guard<std::mutex> mu(iec61850_agent->mu_blobpusher);
            iec61850_agent->iblobpusher->Open(info);
            struct dlparam param;
            for (auto& iter : comtrade.key_path) {
              param.agent = iec61850_agent.get();
              param.path = iter.second;
              IedConnection_getFile(this->model->conn.GetRunningConn(), &error,
                                    param.path.c_str(), downloadHandler,
                                    &param);
            }

            PosixTarHeader header;
            std::memset((void*)&header, 0, sizeof(PosixTarHeader));
            iec61850_agent->iblobpusher->Write(&header, sizeof(PosixTarHeader));
            iec61850_agent->iblobpusher->Write(&header, sizeof(PosixTarHeader));
            iec61850_agent->iblobpusher->Close();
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
  }
}

void iec61850filecontrollor::startTrap() {
  trapThread = std::thread(&iec61850filecontrollor::trap, this);
}

void iec61850filecontrollor::Connect(std::string localDirectoryPath,
                                     std::string destiDirectoryPath) {
  this->localDirectoryPath = localDirectoryPath.c_str();
  this->destiDirectoryPath = destiDirectoryPath.c_str();
}
