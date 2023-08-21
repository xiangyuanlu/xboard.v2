#include "file.h"

#include <sys/stat.h>
#include <unistd.h>

namespace xbrother {
namespace util {

bool FileExist(const std::string &file) { return access(file.c_str(), F_OK) != -1; }

bool MakePath(const std::string &path) {
  //不存在则创建
  int ret = 0;
  if (access(path.c_str(), F_OK) == -1) {
    // ret = mkdir(path.c_str(), S_IRWXU | S_IRWXG | S_IROTH | S_IXOTH);
    std::string strCmd = "mkdir -p " + path;
    ret = system(strCmd.c_str());
  }
  return ret != -1;
}

bool RemovePath(const std::string &path) {
  //目录或者文件存在则删除
  struct stat buf;
  if (stat(path.c_str(), &buf) != 0) return false;
  if (S_ISDIR(buf.st_mode)) {
    std::string stdCmd = "rm -rf " + path;
    system(stdCmd.c_str());
  } else if (S_ISREG(buf.st_mode)) {
    std::string stdCmd = "rm -f " + path;
    system(stdCmd.c_str());
  }
  return true;
}

int GetFileSize(const std::string &filePath) {
  struct stat fileInfo;
  if (stat(filePath.c_str(), &fileInfo) != 0) return 0;
  return fileInfo.st_size;
}

}  // namespace util
}  // namespace xbrother
