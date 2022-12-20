#include <mntent.h>
#include <stdio.h>
#include <string.h>

#ifdef CAKE_INCLUDE_UTILS
#include "mount.h"
#else
#include "pkg/util/os/mount.h"
#endif

bool getMountDir(const std::string &devPath, std::string &mountPath) {
  FILE *aFile = setmntent("/proc/self/mounts", "r");
  if (aFile == NULL) return false;

  char buf[256] = {0};
  struct mntent ent;
  std::string mountOnMediaPath = "";
  bool isFound = false;
  while (NULL != getmntent_r(aFile, &ent, buf, 256)) {
    if (strcmp(ent.mnt_fsname, devPath.c_str()) == 0) {
      mountPath = ent.mnt_dir;
      isFound = true;
      break;
    }
    std::string dir(ent.mnt_dir);
    if (dir.find("/media/mmcblk") != std::string::npos) {
      mountOnMediaPath = dir;
    }
  }

  endmntent(aFile);
  if (!isFound) mountPath = mountOnMediaPath;

  return true;
}
