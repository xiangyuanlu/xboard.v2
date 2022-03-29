#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <errno.h>
#include <stdlib.h>
#include <dirent.h>

#ifdef CAKE_INCLUDE_UTILS
#include "os/dir.h"
#else
#include "pkg/util/os/dir.h"
#endif

int createDir(const char *new_path, int perms)
{
	char *saved_path, *cp;
	int saved_ch;
	struct stat st;
	int rc;

	cp = saved_path = strdup(new_path);
	while (*cp && *cp == '/') ++cp;

	while (1) {
		while (*cp && *cp != '/') ++cp;
		if ((saved_ch = *cp) != 0)
			*cp = 0;

		if ((rc = stat(saved_path, &st)) >= 0) {
			if (!S_ISDIR(st.st_mode)) {
				errno = ENOTDIR;
				rc = -1;
				break;
			}
		} else {
			if (errno != ENOENT) {
				break;
			}

			if ((rc = mkdir(saved_path, perms)) < 0) {
				if (errno != EEXIST)
					break;

				if ((rc = stat(saved_path, &st)) < 0)
					break;

				if (!S_ISDIR(st.st_mode)) {
					errno = ENOTDIR;
					rc = -1;
					break;
				}                
			}
		}

		if (saved_ch != 0)
			*cp = saved_ch;

		while (*cp && *cp == '/') ++cp;
		if (*cp == 0)
			break;
	}

	free(saved_path);
	return rc;
}

int deleteDir(const char *dirName) {
	DIR * dir = opendir(dirName);
	if (dir == NULL) return -1;

	int ret = 0;
	struct dirent * ptr = NULL;
	char childPath[PATH_MAX+1] = {0};

	while ((ptr = readdir(dir)) != NULL) {
		if (strcmp(ptr->d_name, ".") == 0 || strcmp(ptr->d_name, "..") == 0) {
			continue;
		}

		strcpy(childPath, dirName);
		strcat(childPath, "/");
		strcat(childPath, ptr->d_name);

		if (ptr->d_type == DT_DIR) {
			if (deleteDir(childPath) != 0) ret = -1;
			continue;
		}

		if (unlink(childPath) != 0) ret = -1;
	}

	closedir(dir);
	if (rmdir(dirName) != 0) ret = -1;
	return ret;
}
