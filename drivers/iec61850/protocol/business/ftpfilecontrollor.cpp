#include "ftpfilecontrollor.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>
#include <curl/curl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <map>
#include <mutex>
#include <thread>
#include <unordered_map>

#include "../iec61850_board.h"
#include "iec61850model.h"
#include "pkg/util/log/log.h"

namespace {

std::once_flag g_curlInitOnce;

std::string ParamValue(const std::map<std::string_view, std::string_view>& protocolParams,
                       const std::map<std::string_view, std::string_view>& transferParams,
                       const std::string& key, const std::string& defaultValue = "") {
  auto p = protocolParams.find(key);
  if (p != protocolParams.end() && !p->second.empty()) return std::string(p->second);
  auto t = transferParams.find(key);
  if (t != transferParams.end() && !t->second.empty()) return std::string(t->second);
  return defaultValue;
}

int ParamInt(const std::map<std::string_view, std::string_view>& protocolParams,
             const std::map<std::string_view, std::string_view>& transferParams,
             const std::string& key, int defaultValue) {
  int value = defaultValue;
  std::string text = ParamValue(protocolParams, transferParams, key);
  if (!text.empty()) absl::SimpleAtoi(text, &value);
  return value;
}

std::string BaseName(const std::string& path) {
  auto pos = path.find_last_of("/\\");
  if (pos == std::string::npos) return path;
  return path.substr(pos + 1);
}

std::string JoinPath(const std::string& dir, const std::string& file) {
  if (dir.empty() || dir == ".") return file;
  if (dir.back() == '/') return dir + file;
  return dir + "/" + file;
}

std::string LowerCopy(std::string value) {
  std::transform(value.begin(), value.end(), value.begin(),
                 [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return value;
}

std::string FileSuffix(const std::string& filename) {
  auto dotPos = filename.find_last_of(".");
  if (dotPos == std::string::npos || dotPos + 1 >= filename.size()) return "";
  return LowerCopy(filename.substr(dotPos + 1));
}

std::string FileNameWithoutSuffix(const std::string& filename) {
  std::string suffix = FileSuffix(filename);
  if (suffix.empty()) return "";
  return filename.substr(0, filename.size() - suffix.size());
}

std::string ComtradeKey(const std::string& resourceId, const std::string& filename) {
  std::string filenameWithoutSuffix = FileNameWithoutSuffix(filename);
  if (filenameWithoutSuffix.empty()) return "";
  return resourceId + "|" + filenameWithoutSuffix + "tar";
}

uint16_t CounterDelta(uint16_t previous, uint16_t current) {
  if (current >= previous) return current - previous;
  return 0;
}

struct RemoteComtradeRecord {
  std::string key;
  int64_t timestamp = 0;
  std::unordered_map<std::string, std::string> files;
};

bool MakeDirRecursive(const std::string& dir) {
  if (dir.empty()) return true;
  std::string path;
  for (char c : dir) {
    path.push_back(c);
    if (c != '/') continue;
    if (path.size() <= 1) continue;
    if (mkdir(path.c_str(), 0755) != 0 && errno != EEXIST) return false;
  }
  if (mkdir(path.c_str(), 0755) != 0 && errno != EEXIST) return false;
  return true;
}

size_t WriteStringCallback(char* ptr, size_t size, size_t nmemb, void* userdata) {
  auto* text = static_cast<std::string*>(userdata);
  size_t bytes = size * nmemb;
  text->append(ptr, bytes);
  return bytes;
}

size_t WriteFileCallback(char* ptr, size_t size, size_t nmemb, void* userdata) {
  auto* file = static_cast<FILE*>(userdata);
  return fwrite(ptr, size, nmemb, file);
}

void SetCommonCurlOptions(CURL* curl, const std::string& user, const std::string& pass,
                          bool passive, char* errorBuffer) {
  curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
  curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT_MS, 3000L);
  curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, 60000L);
  curl_easy_setopt(curl, CURLOPT_FTP_RESPONSE_TIMEOUT, 10L);
  curl_easy_setopt(curl, CURLOPT_ERRORBUFFER, errorBuffer);
  curl_easy_setopt(curl, CURLOPT_PATH_AS_IS, 1L);
  if (!user.empty()) {
    curl_easy_setopt(curl, CURLOPT_USERNAME, user.c_str());
    curl_easy_setopt(curl, CURLOPT_PASSWORD, pass.c_str());
  }
  if (!passive) {
    curl_easy_setopt(curl, CURLOPT_FTPPORT, "-");
  }
}

}  // namespace

FTPFileControllor::FTPFileControllor(std::shared_ptr<IEC61850Model> model)
    : ComtradeBlobControllorBase(model) {
  std::call_once(g_curlInitOnce, []() { curl_global_init(CURL_GLOBAL_DEFAULT); });
}

FTPFileControllor::~FTPFileControllor() = default;

bool FTPFileControllor::collect() {
  if (!shouldCollectNow()) return false;
  if (!hasNewComtradeByModbus()) return false;

  auto temModel = model.lock();
  auto temBoard = temModel ? temModel->board.lock() : nullptr;
  if (temBoard == nullptr) {
    Error("ftp file controllor board is null");
    return false;
  }

  ensureLocalDirectory();

  std::vector<std::string> files;
  if (!listRemoteFiles(files)) {
    pendingScan_ = true;
    return false;
  }

  bool hasUnstableFile = false;
  const std::string& resourceId = temBoard->board_info_->resource_id;
  std::unordered_map<std::string, RemoteComtradeRecord> recordMap;
  for (auto& file : files) {
    std::string remotePath = makeRemotePath(file);
    std::string filename = BaseName(remotePath);
    std::string suffix = FileSuffix(filename);
    if (suffix != "cfg" && suffix != "dat") {
      continue;
    }
    int64_t timestamp = getTimestampOfFile(filename);
    if (timestamp <= 0) {
      continue;
    }
    std::string key = ComtradeKey(resourceId, filename);
    if (key.empty()) {
      continue;
    }
    if (this->maxTimestamp >= timestamp && comtradePool.find(key) == comtradePool.end()) {
      continue;
    }
    auto& record = recordMap[key];
    record.key = key;
    record.timestamp = std::max(record.timestamp, timestamp);
    record.files[suffix] = remotePath;
  }

  std::vector<RemoteComtradeRecord> completeRecords;
  completeRecords.reserve(recordMap.size());
  for (auto& iter : recordMap) {
    auto& record = iter.second;
    if (record.files.find("cfg") != record.files.end() &&
        record.files.find("dat") != record.files.end()) {
      completeRecords.push_back(record);
    }
  }
  std::sort(completeRecords.begin(), completeRecords.end(),
            [](const auto& left, const auto& right) { return left.timestamp > right.timestamp; });

  if (capInitialPendingByRemoteCount_) {
    size_t cappedRecordCount = std::min(pendingRecordCount_, completeRecords.size());
    if (cappedRecordCount != pendingRecordCount_) {
      Info("initial ftp pending records capped by remote complete records, pending {} remote {} capped {}",
           pendingRecordCount_, completeRecords.size(), cappedRecordCount);
      pendingRecordCount_ = cappedRecordCount;
    }
    capInitialPendingByRemoteCount_ = false;
  }

  size_t recordsToCollect = std::min(pendingRecordCount_, completeRecords.size());
  for (size_t i = 0; i < recordsToCollect; ++i) {
    auto& record = completeRecords[i];
    bool cfgStable = isFileStable(record.files["cfg"]);
    bool datStable = isFileStable(record.files["dat"]);
    if (!cfgStable || !datStable) {
      hasUnstableFile = true;
      continue;
    }

    auto& comtrade = comtradePool[record.key];
    for (auto& file : record.files) {
      if (comtrade.key_path.find(file.first) == comtrade.key_path.end()) {
        comtrade.key_path[file.first] = file.second;
        comtrade.count++;
      }
    }
  }

  size_t poolCountBeforePush = comtradePool.size();
  processComtradePool(
      [this](const std::string& remotePath, std::vector<uint8_t>& buffer) {
        return downloadFile(remotePath, buffer);
      },
      [this](const std::string& remotePath) { removeLocalFile(remotePath); });
  size_t pushedCount = poolCountBeforePush > comtradePool.size() ? poolCountBeforePush - comtradePool.size() : 0;
  if (pushedCount >= pendingRecordCount_) {
    pendingRecordCount_ = 0;
  } else {
    pendingRecordCount_ -= pushedCount;
  }

  pendingScan_ = pendingRecordCount_ > 0 || hasUnstableFile || !comtradePool.empty();
  return true;
}

bool FTPFileControllor::hasNewComtradeByModbus() {
  if (modbusIp_.empty()) {
    Error("ftp file controllor modbus ip is empty");
    return pendingScan_;
  }

  std::vector<uint16_t> soeValues;
  std::vector<uint16_t> pqValues;
  ModbusTcpClient client(modbusIp_, modbusPort_, modbusAddr_);
  if (!client.ReadHoldingRegisters(modbusSoeReg_, 1, soeValues) ||
      !client.ReadHoldingRegisters(modbusPqReg_, 1, pqValues) || soeValues.empty() ||
      pqValues.empty()) {
    Error("read modbus comtrade counters failed, ip {} port {} addr {} soe_reg {} pq_reg {}",
          modbusIp_, modbusPort_, modbusAddr_, modbusSoeReg_, modbusPqReg_);
    return pendingScan_;
  }

  uint16_t soeCount = soeValues[0];
  uint16_t pqCount = pqValues[0];

  if (!modbusInitialized_) {
    lastSoeCount_ = soeCount;
    lastPqCount_ = pqCount;
    modbusInitialized_ = true;
    size_t initialRecords = static_cast<size_t>(soeCount) + static_cast<size_t>(pqCount);
    if (initialRecords > 0) {
      pendingRecordCount_ += initialRecords;
      capInitialPendingByRemoteCount_ = true;
    }
    pendingScan_ = pendingRecordCount_ > 0 || !comtradePool.empty();
    Info("modbus comtrade counters initialized, soe {} pq {}, initial pending records {}",
         soeCount, pqCount, pendingRecordCount_);
    return pendingScan_;
  }

  uint16_t soeDelta = CounterDelta(lastSoeCount_, soeCount);
  uint16_t pqDelta = CounterDelta(lastPqCount_, pqCount);
  if (soeDelta > 0 || pqDelta > 0) {
    size_t newRecords = static_cast<size_t>(soeDelta) + static_cast<size_t>(pqDelta);
    pendingRecordCount_ += newRecords;
    Info("modbus comtrade counters changed, soe {} -> {} delta {}, pq {} -> {} delta {}, pending records {}",
         lastSoeCount_, soeCount, soeDelta, lastPqCount_, pqCount, pqDelta, pendingRecordCount_);
    lastSoeCount_ = soeCount;
    lastPqCount_ = pqCount;
    pendingScan_ = true;
    return true;
  }
  if (soeCount != lastSoeCount_ || pqCount != lastPqCount_) {
    Info("modbus comtrade counters reset or decreased, soe {} -> {}, pq {} -> {}", lastSoeCount_,
         soeCount, lastPqCount_, pqCount);
    lastSoeCount_ = soeCount;
    lastPqCount_ = pqCount;
  }
  pendingScan_ = pendingRecordCount_ > 0 || !comtradePool.empty();
  return pendingScan_;
}

bool FTPFileControllor::listRemoteFiles(std::vector<std::string>& files) {
  files.clear();
  CURL* curl = curl_easy_init();
  if (curl == nullptr) return false;

  std::string listing;
  char errorBuffer[CURL_ERROR_SIZE] = {0};
  std::string url = buildFtpUrl(destiDirectoryPath);
  curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
  curl_easy_setopt(curl, CURLOPT_DIRLISTONLY, 1L);
  curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteStringCallback);
  curl_easy_setopt(curl, CURLOPT_WRITEDATA, &listing);
  SetCommonCurlOptions(curl, ftpUser_, ftpPass_, ftpPassive_, errorBuffer);

  CURLcode ret = curl_easy_perform(curl);
  curl_easy_cleanup(curl);
  if (ret != CURLE_OK) {
    Error("ftp nlst {} failed: {}", url, errorBuffer[0] ? errorBuffer : curl_easy_strerror(ret));
    return false;
  }

  std::vector<std::string> lines = absl::StrSplit(listing, '\n', absl::SkipEmpty());
  for (auto& rawLine : lines) {
    std::string line = rawLine;
    while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) {
      line.pop_back();
    }
    absl::StripAsciiWhitespace(&line);
    if (line.empty() || line == "." || line == "..") continue;
    files.push_back(line);
  }
  return true;
}

bool FTPFileControllor::downloadFile(const std::string& remotePath, std::vector<uint8_t>& buffer) {
  buffer.clear();
  ensureLocalDirectory();

  std::string localName = BaseName(remotePath);
  if (localName.empty()) return false;
  std::string finalPath = JoinPath(localDirectoryPath, localName);
  std::string tempPath = finalPath + ".download";
  curl_off_t remoteSize = getRemoteFileSize(remotePath);

  for (int retry = 0; retry < 3; retry++) {
    FILE* out = fopen(tempPath.c_str(), "wb");
    if (out == nullptr) {
      Error("open local temp file {} failed", tempPath);
      return false;
    }

    CURL* curl = curl_easy_init();
    if (curl == nullptr) {
      fclose(out);
      return false;
    }
    char errorBuffer[CURL_ERROR_SIZE] = {0};
    std::string url = buildFtpUrl(remotePath);
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteFileCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, out);
    SetCommonCurlOptions(curl, ftpUser_, ftpPass_, ftpPassive_, errorBuffer);

    CURLcode ret = curl_easy_perform(curl);
    curl_easy_cleanup(curl);
    fclose(out);

    struct stat st;
    bool statOk = stat(tempPath.c_str(), &st) == 0;
    bool sizeOk = remoteSize < 0 || (statOk && static_cast<curl_off_t>(st.st_size) == remoteSize);
    if (ret == CURLE_OK && sizeOk) {
      if (rename(tempPath.c_str(), finalPath.c_str()) != 0) {
        Error("rename {} to {} failed", tempPath, finalPath);
        unlink(tempPath.c_str());
        return false;
      }

      std::ifstream fin(finalPath, std::ios::binary);
      if (!fin) {
        Error("read local comtrade file {} failed", finalPath);
        return false;
      }
      fin.seekg(0, std::ios::end);
      auto size = fin.tellg();
      fin.seekg(0, std::ios::beg);
      if (size > 0) {
        buffer.resize(static_cast<size_t>(size));
        fin.read(reinterpret_cast<char*>(buffer.data()), static_cast<std::streamsize>(size));
      }
      return true;
    }

    Error("ftp download {} failed retry {}: {}", remotePath, retry + 1,
          errorBuffer[0] ? errorBuffer : curl_easy_strerror(ret));
    unlink(tempPath.c_str());
    std::this_thread::sleep_for(std::chrono::milliseconds(retryBackoffMs_ << retry));
  }
  return false;
}

void FTPFileControllor::removeLocalFile(const std::string& remotePath) {
  std::string localName = BaseName(remotePath);
  if (localName.empty()) {
    return;
  }

  std::string localPath = JoinPath(localDirectoryPath, localName);
  if (unlink(localPath.c_str()) == 0) {
    remoteSizeCache_.erase(remotePath);
    Info("removed local comtrade file after north upload: {}", localPath);
    return;
  }

  if (errno == ENOENT) {
    remoteSizeCache_.erase(remotePath);
    return;
  }

  Error("remove local comtrade file {} after north upload failed, errno {}",
        localPath, errno);
}

curl_off_t FTPFileControllor::getRemoteFileSize(const std::string& remotePath) {
  CURL* curl = curl_easy_init();
  if (curl == nullptr) return -1;
  char errorBuffer[CURL_ERROR_SIZE] = {0};
  std::string url = buildFtpUrl(remotePath);
  curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
  curl_easy_setopt(curl, CURLOPT_NOBODY, 1L);
  curl_easy_setopt(curl, CURLOPT_HEADER, 0L);
  SetCommonCurlOptions(curl, ftpUser_, ftpPass_, ftpPassive_, errorBuffer);

  CURLcode ret = curl_easy_perform(curl);
  curl_off_t size = -1;
  if (ret == CURLE_OK) {
    curl_easy_getinfo(curl, CURLINFO_CONTENT_LENGTH_DOWNLOAD_T, &size);
  } else {
    Debug("ftp size {} failed: {}", url, errorBuffer[0] ? errorBuffer : curl_easy_strerror(ret));
  }
  curl_easy_cleanup(curl);
  return size;
}

bool FTPFileControllor::isFileStable(const std::string& remotePath) {
  curl_off_t size = getRemoteFileSize(remotePath);
  if (size < 0) {
    return true;
  }
  auto iter = remoteSizeCache_.find(remotePath);
  if (iter == remoteSizeCache_.end()) {
    remoteSizeCache_[remotePath] = size;
    return false;
  }
  if (iter->second != size) {
    iter->second = size;
    return false;
  }
  return true;
}

std::string FTPFileControllor::buildFtpUrl(const std::string& remotePath) const {
  std::string path = remotePath.empty() ? "/" : remotePath;
  if (path.front() != '/') path = "/" + path;
  return "ftp://" + ftpIp_ + ":" + std::to_string(ftpPort_) + path;
}

std::string FTPFileControllor::makeRemotePath(const std::string& filename) const {
  if (filename.empty()) return filename;
  if (filename.front() == '/') return filename;
  std::string dir = destiDirectoryPath.empty() ? "/comtrade/" : destiDirectoryPath;
  if (dir.back() != '/') dir.push_back('/');
  return dir + filename;
}

void FTPFileControllor::ensureLocalDirectory() {
  if (localDirectoryPath.empty()) {
    localDirectoryPath = "/opt/data";
  }
  if (!MakeDirRecursive(localDirectoryPath)) {
    Error("create local comtrade directory {} failed", localDirectoryPath);
  }
}

std::pair<std::string, std::shared_ptr<iec61850::IBusiness>> FTPFileControllor::build(
    std::shared_ptr<IEC61850Board> iec61850Board) {
  auto filecontrollor = std::make_shared<FTPFileControllor>(iec61850Board->model);

  std::map<std::string_view, std::string_view> p_params =
      absl::StrSplit(iec61850Board->board_info_->protocol_param, absl::ByAnyChar(";="));
  std::map<std::string_view, std::string_view> t_params =
      absl::StrSplit(iec61850Board->board_info_->transfer_param, absl::ByAnyChar(";="));

  filecontrollor->localDirectoryPath = ParamValue(p_params, t_params, "localpath", "/opt/data");
  filecontrollor->destiDirectoryPath = ParamValue(p_params, t_params, "remotepath", "/comtrade/");
  int interval = ParamInt(p_params, t_params, "comtrade_interval", 5000);
  filecontrollor->limit_interval = interval > 0 ? interval : 5000;

  std::string blobFileNameRule =
      ParamValue(p_params, t_params, "blobFileNameRule", "%yyyy%mm%dd_%hh%MM%ss_%SSS");
  filecontrollor->originFileRules = absl::StrSplit(blobFileNameRule, absl::ByAnyChar("|"));

  std::string ip1 = ParamValue(p_params, t_params, "ip1");
  filecontrollor->ftpIp_ = ip1;
  filecontrollor->ftpPort_ = 21;
  filecontrollor->ftpUser_.clear();
  filecontrollor->ftpPass_.clear();
  filecontrollor->ftpPassive_ = true;

  filecontrollor->modbusIp_ = ip1;
  int modbusPort = ParamInt(p_params, t_params, "modbus_port", 502);
  int modbusAddr = ParamInt(p_params, t_params, "modbus_addr", 1);
  filecontrollor->modbusPort_ = modbusPort > 0 ? modbusPort : 502;
  filecontrollor->modbusAddr_ = modbusAddr > 0 ? modbusAddr : 1;
  filecontrollor->modbusSoeReg_ = 90;
  filecontrollor->modbusPqReg_ = 92;

  return std::pair<std::string, std::shared_ptr<iec61850::IBusiness>>("filecontrollor",
                                                                     filecontrollor);
}
