#include "x_instruction.h"

#include <iostream>

namespace xbrother {
namespace util {

bool GetSysAvailableMem(unsigned int& availableMem) {
  FILE* stream = popen(
      "cat /proc/meminfo |grep \"MemFree\\|Buffers\\|Cached\" |grep -v "
      "\"SwapCached\" |awk '{sum+=$2}END{print sum}'",
      "r");
  if (stream != NULL && (fscanf(stream, "%u", &availableMem) == 1)) {
    pclose(stream);
    return true;
  }
  pclose(stream);
  return false;
}
}  // namespace util
}  // namespace xbrother
