#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#include <cerrno>
#include <cstdlib>

#ifdef CAKE_INCLUDE_UTILS
#include "os/dir.h"
#else
#include "pkg/util/os/dir.h"
#endif

int createDir(const char *new_path, int perms) {
  char *saved_path, *cp;
  int saved_ch;
  struct stat st;
  int rc;

  cp = saved_path = strdup(new_path);
  while (*cp && *cp == '/') ++cp;

  while (1) {
    while (*cp && *cp != '/') ++cp;
    if ((saved_ch = *cp) != 0) *cp = 0;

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
        if (errno != EEXIST) break;

        if ((rc = stat(saved_path, &st)) < 0) break;

        if (!S_ISDIR(st.st_mode)) {
          errno = ENOTDIR;
          rc = -1;
          break;
        }
      }
    }

    if (saved_ch != 0) *cp = saved_ch;

    while (*cp && *cp == '/') ++cp;
    if (*cp == 0) break;
  }

  free(saved_path);
  return rc;
}
