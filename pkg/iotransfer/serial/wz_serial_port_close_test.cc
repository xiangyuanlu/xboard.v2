#include "WzSerialPort.h"

#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>

namespace {

int CountOpenDescriptors(const struct stat &target) {
  DIR *directory = opendir("/proc/self/fd");
  if (directory == nullptr) {
    return -1;
  }

  int count = 0;
  while (dirent *entry = readdir(directory)) {
    char *end = nullptr;
    const long fd = strtol(entry->d_name, &end, 10);
    if (end == entry->d_name || *end != '\0' || fd < 0 || fd == dirfd(directory)) {
      continue;
    }

    struct stat current {};
    if (fstat(static_cast<int>(fd), &current) == 0 &&
        current.st_dev == target.st_dev &&
        current.st_ino == target.st_ino) {
      ++count;
    }
  }

  closedir(directory);
  return count;
}

}  // namespace

int main() {
  char path[] = "/tmp/wz_serial_port_close_test.XXXXXX";
  const int initial_fd = mkstemp(path);
  if (initial_fd < 0) {
    perror("mkstemp");
    return 1;
  }

  struct stat target {};
  if (fstat(initial_fd, &target) != 0) {
    perror("fstat");
    close(initial_fd);
    unlink(path);
    return 1;
  }
  close(initial_fd);

  xbrother::transfer::WzSerialPort port(100, path, 9600, 0, "1", 8, 1, 0);
  if (port.openOnly() < 0) {
    fprintf(stderr, "openOnly failed\n");
    unlink(path);
    return 1;
  }
  if (CountOpenDescriptors(target) != 1) {
    fprintf(stderr, "expected one open device descriptor after openOnly\n");
    unlink(path);
    return 1;
  }

  port.close("regression test");
  const int open_count = CountOpenDescriptors(target);
  unlink(path);
  if (open_count != 0) {
    fprintf(stderr, "expected zero open device descriptors after close, got %d\n", open_count);
    return 1;
  }

  return 0;
}
