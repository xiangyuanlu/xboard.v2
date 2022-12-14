#include "x_instruction.h"

#include <iostream>

namespace xbrother {
namespace util {

bool GetSysAvailableMem(unsigned int& availableMem) {
#if defined(__x86_64)
  FILE* stream = popen("free -k |grep 内存", "r");
  if (stream != NULL) {
    char title[32] = {0};
    unsigned int totalMem, usedMem, idleMem, sharedMem, bufferMem;
    if (fscanf(stream, "%31s%u%u%u%u%u%u", &title, &totalMem, &usedMem,
               &idleMem, &sharedMem, &bufferMem, &availableMem) == 7) {
      pclose(stream);
      return true;
    }
  }
#else
  FILE* stream = popen("free -k |grep buffers/cache", "r");
  if (stream != NULL) {
    char title1[8] = {0};
    char title2[32] = {0};
    unsigned int usedMem;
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
