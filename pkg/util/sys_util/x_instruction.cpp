#include "x_instruction.h"

#include <iostream>

namespace xbrother {
namespace util {

bool GetSysAvailableMem(unsigned int& availableMem) {
  putenv("LD_LIBRARY_PATH=/lib");
  FILE* stream = popen(
      "cat /proc/meminfo |grep \"MemFree\\|Buffers\\|Cached\" |grep -v "
      "\"SwapCached\" |awk '{sum+=$2}END{print sum}'",
      "r");
  if (stream != NULL && (fscanf(stream, "%u", &availableMem) == 1)) {
    pclose(stream);
    putenv("LD_LIBRARY_PATH=/xbrother/app/lib:/xbrother/app/usr/lib");
    return true;
  }
  pclose(stream);
  putenv("LD_LIBRARY_PATH=/xbrother/app/lib:/xbrother/app/usr/lib");
  return false;
}
}  // namespace util
}  // namespace xbrother
