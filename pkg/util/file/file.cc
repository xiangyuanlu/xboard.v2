#include "file.h"

#include <sys/stat.h>
#include <unistd.h>

namespace xbrother {
namespace util {

bool FileExist(const std::string &file) {
  return access(file.c_str(), F_OK) != -1;
}

bool MakePath(const std::string &path) {
  //不存在则创建
  if (access(path.c_str(), F_OK) == -1) {
    mkdir(path.c_str(), S_IRWXU | S_IRWXG | S_IROTH | S_IXOTH);
  }
  return true;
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

bool GetSysAvailableMem(uint32_t &availableMem) {
#if defined(__x86_64)
  FILE *stream = popen("free -k |grep 内存", "r");
  if (stream != NULL) {
    char title[32] = {0};
    uint32_t totalMem, usedMem, idleMem, sharedMem, bufferMem;
    if (fscanf(stream, "%31s%u%u%u%u%u%u", &title, &totalMem, &usedMem,
               &idleMem, &sharedMem, &bufferMem, &availableMem) == 7) {
      pclose(stream);
      return true;
    }
  }
#else
  FILE *stream = popen("free -k |grep buffers/cache", "r");
  if (stream != NULL) {
    char title1[8] = {0};
    char title2[32] = {0};
    uint32_t usedMem;
    if (fscanf(stream, "%7s%31s%u%u", title1, title2, &usedMem,
               &availableMem) == 4) {
      pclose(stream);
      return true;
    }
  }
#endif
  pclose(stream);
  return false;
}
}  // namespace util
}  // namespace xbrother
