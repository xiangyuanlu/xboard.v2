#pragma once

#include <mutex>
#include <string>

namespace xbrother {
namespace xboard {
class BFileMgr {
 public:
  BFileMgr();
  ~BFileMgr();

  bool UpdateMapperFile();

 private:
  std::string m_filePath;
  std::mutex m_fileMtx;
};

}  // namespace xboard
}  // namespace xbrother