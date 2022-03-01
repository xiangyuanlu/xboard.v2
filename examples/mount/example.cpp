#include <stdio.h>
#include <stdlib.h>
#include <mntent.h>
#include <string.h>

int main(void)
{
	FILE * aFile = setmntent("/proc/self/mounts", "r");
	if (aFile == NULL) {
		perror("setmntent");
		exit(1);
	}

	char buf[256] = {0};
	struct mntent ent;

	while (NULL != getmntent_r(aFile, &ent, buf, 256)) {
		if (strcmp(ent.mnt_fsname, "/dev/sda1") == 0) {
			printf("%s %s\n", ent.mnt_fsname, ent.mnt_dir);
			break;
		}
	}

	endmntent(aFile);

	return 0;
}
