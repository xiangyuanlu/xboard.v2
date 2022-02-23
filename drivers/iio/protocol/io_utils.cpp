#include "io_utils.h"

#include <absl/strings/numbers.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

std::pair<int, int> IOUtils::GetIOValue(const std::string path) {
  int fd = ::open(path.c_str(), O_RDONLY);
  if (fd < 0) {
    return {-1, 0};
  }

  char buffer[64];

  int size = ::read(fd, buffer, 64);

  if (size <= 0) {
    return {-2, 0};
  }

  int value;
  if (absl::SimpleAtoi(std::string_view(buffer), &value)) {
    return {0, value};
  }
  return {-3, 0};
}