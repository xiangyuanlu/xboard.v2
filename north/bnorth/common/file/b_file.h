#pragma once
#include <string>

namespace xbrother {
namespace xboard {

class BaseData {
 public:
  std::string deviceId;
  std::string deviceName;
  std::string SPID;
  std::string spNiceName;
  std::string SUID;
  std::string resourceId;
};

class SPDataInfo : public BaseData {
 public:
  std::string time;
  std::string signalNum;
  std::string spDesc;
  std::string valType;
  std::string value;
};

class TelcomHistoryData : public BaseData {
 public:
  std::string maxVal;
  std::string maxTime;
  std::string minVal;
  std::string minTime;
  std::string momentVal;
  std::string periodStart;
  std::string periodEnd;
};

class TelcomHisData : public BaseData {
 public:
  std::string triggerVal;
  std::string meanings;
  std::string recordTime;
};

class IBFile {
 public:
  IBFile() = default;
  virtual ~IBFile() = default;

  virtual int Init(const std::string& path, const std::string& SUID = "") = 0;

  virtual int SaveHistory(const std::string& path, const BaseData& data) = 0;

  virtual int SaveHis(const std::string& path, const BaseData& data) = 0;

  virtual int Reset(const std::string& path) = 0;

  virtual int SetParam(const std::string& type, const std::string& param) = 0;
};
}  // namespace xboard
}  // namespace xbrother