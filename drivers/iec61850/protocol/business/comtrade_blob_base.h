#pragma once

#include <cstdint>
#include <fstream>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "../tarball.h"
#include "iec61850basebusiness.h"

class IEC61850Agent;
class IEC61850Model;

struct ComtradeBlobFileGroup {
  std::unordered_map<std::string, std::string> key_path;
  int count = 0;
};

class ComtradeBlobControllorBase : public IEC61850baseBusiness {
 public:
  std::string localDirectoryPath;
  std::string destiDirectoryPath;
  uint32_t limit_interval = 5000;
  long long lastTime = 0;
  long long maxTimestamp = 0;
  std::unordered_map<std::string, ComtradeBlobFileGroup> comtradePool;
  bool run = false;

  explicit ComtradeBlobControllorBase(std::shared_ptr<IEC61850Model> model);
  ~ComtradeBlobControllorBase() override = default;

  bool start() override;
  bool exit() override;
  bool restart() override;

  long long GetLastBlobTime(std::string& board_id);
  void SetLastBlobTime(const std::string& board_id, long long t);
  int64_t getMillisecondTimeNow();
  void preprocess();
  int64_t getTimestampOfFile(const std::string& fileName);
  int64_t getTimestampFromName(const std::string& fileName, const std::string& nameRule,
                               std::vector<std::pair<std::string_view, size_t>>& timeOrder);
  std::pair<std::string, std::vector<std::pair<std::string_view, size_t>>> preprocessFileNameRule(
      const std::string& nameRule);

  using FileDownloadFunc =
      std::function<bool(const std::string& remotePath, std::vector<uint8_t>& buffer)>;
  using FileCleanupFunc = std::function<void(const std::string& remotePath)>;
  bool pushBlob(const std::string& key, const ComtradeBlobFileGroup& comtrade,
                FileDownloadFunc downloader, FileCleanupFunc cleanup);
  bool processComtradePool(FileDownloadFunc downloader, FileCleanupFunc cleanup);
  bool isComtradeComplete(const ComtradeBlobFileGroup& comtrade) const;
  void addFileToPool(const std::string& resourceId, const std::string& filename,
                     int64_t& roundMaxtimestamp);

 protected:
  bool shouldCollectNow();
  bool isBoardReadyForBlob();

  std::mutex blobtimeFileLock;
  std::vector<std::string> originFileRules;
  std::vector<std::pair<std::string, std::vector<std::pair<std::string_view, size_t>>>> fileRulesAndOrders;

  static bool writeTarEntry(IEC61850Agent* agent, const std::string& path, const uint8_t* buffer,
                            uint32_t bytesRead);
};
