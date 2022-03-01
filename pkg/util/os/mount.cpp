#include <stdio.h>
#include <mntent.h>
#include <string.h>

#include "pkg/util/os/mount.h"

bool getMountDir(const std::string &devPath, std::string &mountPath) {
	FILE * aFile = setmntent("/proc/self/mounts", "r");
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

