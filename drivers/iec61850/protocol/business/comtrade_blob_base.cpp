#include "comtrade_blob_base.h"

#include <absl/strings/str_split.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstring>
#include <regex>
#include <string_view>
#include <thread>

#include "../iec61850_agent.h"
#include "../iec61850_board.h"
#include "iec61850model.h"
#include "pkg/util/log/log.h"

namespace {

const std::vector<std::string> kTimeFields = {"%y", "%m", "%d", "%h", "%M", "%s", "%S"};

std::string TimeFieldPattern(char field) {
  if (field == 'y') return "(\\d{4})";
  if (field == 'S') return "(\\d{1,3})";
  return "(\\d{1,2})";
}

bool IsValidTimeValue(std::string_view field, int value) {
  if (field == "%y") return value >= 0 && value <= 9999;
  if (field == "%m") return value >= 1 && value <= 12;
  if (field == "%d") return value >= 1 && value <= 31;
  if (field == "%h") return value >= 0 && value <= 23;
  if (field == "%M") return value >= 0 && value <= 59;
  if (field == "%s") return value >= 0 && value <= 59;
  if (field == "%S") return value >= 0 && value <= 999;
  return false;
}

std::string BaseName(const std::string& path) {
  auto pos = path.find_last_of("/\\");
  if (pos == std::string::npos) return path;
  return path.substr(pos + 1);
}

std::string LowerCopy(std::string value) {
  std::transform(value.begin(), value.end(), value.begin(),
                 [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return value;
}

}  // namespace

ComtradeBlobControllorBase::ComtradeBlobControllorBase(std::shared_ptr<IEC61850Model> model) {
  this->model = model;
  run = false;
  lastTime = 0;
  maxTimestamp = 0;
  auto temModel = this->model.lock();
  if (temModel) {
    auto temBoard = temModel->board.lock();
    if (temBoard) {
      maxTimestamp = GetLastBlobTime(temBoard->board_info_->resource_id);
    }
  }
}

bool ComtradeBlobControllorBase::start() {
  run = true;
  preprocess();
  return true;
}

bool ComtradeBlobControllorBase::exit() {
  run = false;
  return true;
}

bool ComtradeBlobControllorBase::restart() {
  return start();
}

long long ComtradeBlobControllorBase::GetLastBlobTime(std::string& board_id) {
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

void ComtradeBlobControllorBase::SetLastBlobTime(const std::string& board_id, long long t) {
  std::lock_guard<std::mutex> lock(blobtimeFileLock);
  std::string blobBoardTimefile = ".iec61850BlobTime" + board_id + ".txt";
  std::ofstream fout(blobBoardTimefile);
  if (fout) {
    fout.clear();
    fout << t;
    fout.close();
  }
}

int64_t ComtradeBlobControllorBase::getMillisecondTimeNow() {
  std::chrono::time_point<std::chrono::system_clock, std::chrono::milliseconds> tp =
      std::chrono::time_point_cast<std::chrono::milliseconds>(std::chrono::system_clock::now());
  auto tmp = std::chrono::duration_cast<std::chrono::milliseconds>(tp.time_since_epoch());
  return tmp.count();
}

void ComtradeBlobControllorBase::preprocess() {
  fileRulesAndOrders.clear();
  for (auto& originrule : originFileRules) {
    if (!originrule.empty()) {
      fileRulesAndOrders.emplace_back(preprocessFileNameRule(originrule));
    }
  }
}

int64_t ComtradeBlobControllorBase::getTimestampOfFile(const std::string& fileName) {
  for (auto& pair : fileRulesAndOrders) {
    auto resTime = getTimestampFromName(fileName, pair.first, pair.second);
    if (resTime > 0) {
      return resTime;
    }
  }
  return 0;
}

int64_t ComtradeBlobControllorBase::getTimestampFromName(
    const std::string& fileName, const std::string& nameRule,
    std::vector<std::pair<std::string_view, size_t>>& timeOrder) {
  std::unordered_map<std::string_view, size_t> timeOrderMap;
  for (size_t i = 0; i < timeOrder.size(); i++) {
    timeOrderMap[timeOrder[i].first] = timeOrder[i].second;
  }

  std::regex pattern(nameRule);
  std::smatch match;
  try {
    if (!std::regex_search(fileName, match, pattern)) {
      return 0;
    }
  } catch (const std::exception& e) {
    auto temModel = model.lock();
    auto temBoard = temModel ? temModel->board.lock() : nullptr;
    Error("board {} get time from blobfile error : {}",
          temBoard ? temBoard->board_info_->resource_id : "", e.what());
    return 0;
  }

  int64_t resTime = 0;
  for (size_t i = 0; i < timeOrder.size(); i++) {
    auto fieldIter = timeOrderMap.find(kTimeFields[i]);
    if (fieldIter == timeOrderMap.end()) return 0;

    int timeValue = 0;
    try {
      timeValue = std::stoi(match.str(fieldIter->second + 1));
    } catch (const std::exception&) {
      return 0;
    }
    if (!IsValidTimeValue(kTimeFields[i], timeValue)) return 0;

    int64_t correctVal = std::pow(10, 13) / std::pow(10, i * 2);
    if (i == 6) {
      correctVal = std::pow(10, 13) / std::pow(10, i * 2 + 1);
    }
    resTime += timeValue * correctVal;
  }
  return resTime;
}

std::pair<std::string, std::vector<std::pair<std::string_view, size_t>>>
ComtradeBlobControllorBase::preprocessFileNameRule(const std::string& nameRule) {
  std::string ruleCopy = nameRule;
  std::vector<std::pair<std::string_view, size_t>> timeOrders;
  for (auto& singleTime : kTimeFields) {
    size_t pos = nameRule.find(singleTime);
    if (pos == std::string::npos) continue;
    int nums = 1;
    int i = 2;
    while (true) {
      if (pos + i < nameRule.length() && singleTime[1] == nameRule[pos + i]) {
        nums++;
      } else {
        ruleCopy.replace(ruleCopy.find(singleTime), size_t(nums + 1),
                         TimeFieldPattern(singleTime[1]));
        break;
      }
      i++;
    }
    timeOrders.emplace_back(std::pair<std::string_view, size_t>(singleTime, pos));
  }
  std::sort(timeOrders.begin(), timeOrders.end(), [](const auto& left, const auto& right) {
    return left.second < right.second;
  });
  for (size_t i = 0; i < timeOrders.size(); i++) {
    timeOrders[i].second = i;
  }
  return std::make_pair(ruleCopy, timeOrders);
}

bool ComtradeBlobControllorBase::writeTarEntry(IEC61850Agent* agent, const std::string& path,
                                               const uint8_t* buffer, uint32_t bytesRead) {
  if (agent == nullptr || agent->iblobpusher == nullptr) return false;

  auto filename = BaseName(path);
  PosixTarHeader header;
  lindenb::io::init(&header);
  lindenb::io::filename(&header, filename.c_str());
  header.typeflag[0] = 0;
  lindenb::io::size((void*)&header, bytesRead);
  lindenb::io::checksum((void*)&header);

  if (agent->iblobpusher->Write(&header, sizeof(PosixTarHeader)) != 0) return false;
  if (bytesRead > 0 && agent->iblobpusher->Write((void*)buffer, bytesRead) != 0) return false;

  if ((bytesRead % sizeof(PosixTarHeader)) != 0) {
    auto difference = sizeof(PosixTarHeader) - (bytesRead % sizeof(PosixTarHeader));
    std::vector<char> padding(difference, '\0');
    if (agent->iblobpusher->Write(padding.data(), difference) != 0) return false;
  }
  return true;
}

bool ComtradeBlobControllorBase::isComtradeComplete(const ComtradeBlobFileGroup& comtrade) const {
  return comtrade.key_path.find("dat") != comtrade.key_path.end() &&
         comtrade.key_path.find("cfg") != comtrade.key_path.end();
}

bool ComtradeBlobControllorBase::pushBlob(const std::string& key,
                                          const ComtradeBlobFileGroup& comtrade,
                                          FileDownloadFunc downloader,
                                          FileCleanupFunc cleanup) {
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
  if (iec61850_agent == nullptr || iec61850_agent->iblobpusher == nullptr) {
    Error("board {} blob pusher is null", temBoard->board_info_->resource_id);
    return false;
  }
  if (!isComtradeComplete(comtrade)) {
    return false;
  }

  auto filename = key.substr(key.find_last_of("|") + 1, key.size());
  int64_t timestamp = getTimestampOfFile(filename);
  BlobInfo info;
  info.Key = key;
  info.Mime = "application/x-tar";
  info.prvParam = "/buckets/comtrade/objects/";
  int retOpen = -1;
  int retWrite = -1;
  int retClose = -1;
  bool writeOk = true;

  {
    std::lock_guard<std::mutex> mu(iec61850_agent->mu_blobpusher);
    retOpen = iec61850_agent->iblobpusher->Open(info);
    Info("open blob {} key {}", retOpen, key);
    if (retOpen == 0) {
      for (auto& iter : comtrade.key_path) {
        std::vector<uint8_t> buffer;
        if (!downloader(iter.second, buffer)) {
          Error("download comtrade file {} failed", iter.second);
          writeOk = false;
          break;
        }
        if (!writeTarEntry(iec61850_agent.get(), iter.second,
                           buffer.empty() ? nullptr : buffer.data(), buffer.size())) {
          Error("write comtrade file {} to tar failed", iter.second);
          writeOk = false;
          break;
        }
      }

      PosixTarHeader header;
      std::memset((void*)&header, 0, sizeof(PosixTarHeader));
      if (writeOk) {
        retWrite = iec61850_agent->iblobpusher->Write(&header, sizeof(PosixTarHeader));
        if (retWrite == 0) {
          retWrite = iec61850_agent->iblobpusher->Write(&header, sizeof(PosixTarHeader));
        }
      }
      retClose = iec61850_agent->iblobpusher->Close();
      Info("IEC61850录波: ResourceID: {} filename: {} result: {}",
           temBoard->board_info_->resource_id, key, retWrite);
    }
  }

  if (retOpen == 0 && retWrite == 0 && retClose == 0 && writeOk) {
    if (cleanup) {
      for (const auto& iter : comtrade.key_path) {
        cleanup(iter.second);
      }
    }

    if (timestamp > this->maxTimestamp) {
      this->maxTimestamp = timestamp;
      SetLastBlobTime(temBoard->board_info_->resource_id, timestamp);
    }
    return true;
  }

  Info("pushblob failed: {}", key);
  return false;
}

bool ComtradeBlobControllorBase::processComtradePool(FileDownloadFunc downloader,
                                                     FileCleanupFunc cleanup) {
  bool allCompleteSucceeded = true;
  for (auto it = comtradePool.begin(); it != comtradePool.end();) {
    if (!isComtradeComplete(it->second)) {
      allCompleteSucceeded = false;
      ++it;
      continue;
    }
    if (pushBlob(it->first, it->second, downloader, cleanup)) {
      it = comtradePool.erase(it);
    } else {
      allCompleteSucceeded = false;
      ++it;
    }
  }
  return allCompleteSucceeded;
}

void ComtradeBlobControllorBase::addFileToPool(const std::string& resourceId,
                                               const std::string& filename,
                                               int64_t& roundMaxtimestamp) {
  auto baseName = BaseName(filename);
  int64_t timestamp = getTimestampOfFile(baseName);
  if (timestamp <= 0) {
    return;
  }

  auto dotPos = baseName.find_last_of(".");
  if (dotPos == std::string::npos || dotPos + 1 >= baseName.size()) {
    return;
  }
  std::string suffix = LowerCopy(baseName.substr(dotPos + 1));
  std::string filenameWithoutSuffix = baseName.substr(0, baseName.size() - suffix.size());
  std::string key = resourceId + "|" + filenameWithoutSuffix + "tar";
  if (this->maxTimestamp >= timestamp && this->comtradePool.find(key) == this->comtradePool.end()) {
    return;
  }
  if (roundMaxtimestamp < timestamp) {
    roundMaxtimestamp = timestamp;
  }
  auto& comtrade = this->comtradePool[key];
  auto iter = comtrade.key_path.find(suffix);
  if (iter == comtrade.key_path.end()) {
    comtrade.key_path[suffix] = filename;
    comtrade.count++;
  }
}

bool ComtradeBlobControllorBase::shouldCollectNow() {
  std::this_thread::sleep_for(std::chrono::milliseconds(20));
  if (!run) return false;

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
  if (this->IsBoardInMaintenance()) return false;
  if (this->getBoardStatus() == XbrotherStatus::StopCollect) return false;
  return true;
}

bool ComtradeBlobControllorBase::isBoardReadyForBlob() {
  auto temModel = model.lock();
  if (temModel == nullptr) return false;
  auto temBoard = temModel->board.lock();
  if (temBoard == nullptr) return false;
  if (this->IsBoardInMaintenance()) return false;
  return this->getBoardStatus() != XbrotherStatus::StopCollect;
}
