#include "file_directory.h"

#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>

namespace xbrother {
namespace xboard {

FileDirectory::FileDirectory(const std::string& rootDir) {
  SetRootPath(rootDir);
  CreateDir("");
}

//迁移到新的目录
bool FileDirectory::MoveRootDir(const std::string& newRootDir) {
  std::string cmd = "mv " + m_rootDir + " " + newRootDir;
  if (system(cmd.c_str()) == 0) SetRootPath(newRootDir);
  return true;
}

bool FileDirectory::CreateDir(const std::string& dirPath) {
  std::string cmd = "mkdir -p " + m_rootDir + dirPath;
  return system(cmd.c_str()) == 0;
}

//相对安全地删除指定路径文件/目录
bool FileDirectory::DeletePath(const std::string& path) {
  std::string fullPath = m_rootDir + path;
  if (fullPath == "/" || fullPath == "/root" || fullPath == "/usr" || fullPath == "/bin" || fullPath == "/home")
    return false;
  //不允许包含退级路径
  if (path.find("..") != std::string::npos) return false;
  std::string cmd = "rm -rf " + fullPath;
  return system(cmd.c_str()) == 0;
}

bool FileDirectory::CreateFile(const std::string& filePath, const std::string& content) {
  std::string fullPath = m_rootDir + filePath;
  std::ofstream outputFile(fullPath);
  if (outputFile.is_open()) {
    outputFile << content;
    outputFile.close();
    return true;
  }
  return false;
}

void FileDirectory::SetRootPath(const std::string& rootDir) {
  m_rootDir = rootDir;
  if (m_rootDir.back() != '/') m_rootDir.push_back('/');
}

}  // namespace xboard
}  // namespace xbrother