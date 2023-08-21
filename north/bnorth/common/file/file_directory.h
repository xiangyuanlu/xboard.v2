
#pragma once

#include <string>

namespace xbrother {
namespace xboard {

//目录管理器，指定某个目录为根目录快速进行文件操作
//包含基本的安全检查
// PS:所有接口path皆为相对路径
class FileDirectory {
 public:
  FileDirectory() = default;
  virtual ~FileDirectory() = default;

  FileDirectory(const std::string& rootDir);

  const std::string& GetRootPath() { return m_rootDir; }

  bool MoveRootDir(const std::string& newRootDir);

  bool CreateDir(const std::string& dirPath);

  bool DeletePath(const std::string& path);

  std::string GetFullPath(const std::string& path) { return m_rootDir + path; }

  bool CreateFile(const std::string& filePath, const std::string& content);

 private:
  void SetRootPath(const std::string& rootDir);

 private:
  std::string m_rootDir;
};

}  // namespace xboard
}  // namespace xbrother