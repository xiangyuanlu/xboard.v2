#pragma once

#include <curl/curl.h>

#include <cstddef>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "comtrade_blob_base.h"
#include "modbus_tcp_client.h"

class IEC61850Board;
class IEC61850Model;

class FTPFileControllor : public ComtradeBlobControllorBase {
 public:
  FTPFileControllor(std::shared_ptr<IEC61850Model> model);
  ~FTPFileControllor() override;

  bool collect() override;

  static std::pair<std::string, std::shared_ptr<iec61850::IBusiness>> build(
      std::shared_ptr<IEC61850Board> iec61850Board);

 private:
  bool hasNewComtradeByModbus();
  bool listRemoteFiles(std::vector<std::string>& files);
  bool downloadFile(const std::string& remotePath, std::vector<uint8_t>& buffer);
  void removeLocalFile(const std::string& remotePath);
  curl_off_t getRemoteFileSize(const std::string& remotePath);
  bool isFileStable(const std::string& remotePath);
  std::string buildFtpUrl(const std::string& remotePath) const;
  std::string makeRemotePath(const std::string& filename) const;
  void ensureLocalDirectory();

  std::string ftpIp_;
  int ftpPort_ = 21;
  std::string ftpUser_;
  std::string ftpPass_;
  bool ftpPassive_ = true;

  std::string modbusIp_;
  int modbusPort_ = 502;
  int modbusAddr_ = 1;
  uint16_t modbusSoeReg_ = 90;
  uint16_t modbusPqReg_ = 92;

  uint16_t lastSoeCount_ = 0;
  uint16_t lastPqCount_ = 0;
  bool modbusInitialized_ = false;
  bool capInitialPendingByRemoteCount_ = false;
  bool pendingScan_ = false;
  size_t pendingRecordCount_ = 0;

  std::unordered_map<std::string, curl_off_t> remoteSizeCache_;
  int retryBackoffMs_ = 1000;
};
