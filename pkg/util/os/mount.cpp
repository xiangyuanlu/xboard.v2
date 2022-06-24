#include <mntent.h>
#include <stdio.h>
#include <string.h>
#ifdef CAKE_INCLUDE_UTILS
#include "os/mount.h"
#else
#include "pkg/util/os/mount.h"
#endif

bool getMountDir(const std::string &devPath, std::string &mountPath) {
  FILE *aFile = setmntent("/proc/self/mounts", "r");
  if (aFile == NULL) return false;

  char buf[256] = {0};
  struct mntent ent;

  while (NULL != getmntent_r(aFile, &ent, buf, 256)) {
    if (strcmp(ent.mnt_fsname, devPath.c_str()) == 0) {
      mountPath = ent.mnt_dir;
      break;
    }
  }

  endmntent(aFile);
  return true;
}
