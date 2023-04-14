#pragma once
#include <string>

namespace xbrother {
namespace xboard {

struct SPDataInfo {
  std::string time;
  std::string deviceID;
  std::string spID;
  std::string signalNum;
  std::string spDesc;
  std::string valType;
  std::string value;
};

class IBFile {
 public:
  IBFile() = default;
  virtual ~IBFile() = default;

  virtual int Init() = 0;

  virtual int CreateFile(const std::string& path) = 0;

  virtual int Save(const std::string& path, const SPDataInfo& data) = 0;

  virtual int Save(const std::string& path, const std::string& data) = 0;
};
}  // namespace xboard
}  // namespace xbrother