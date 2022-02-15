#include <iostream>
#include <string.h>
#include <sys/vfs.h>

int main(int argc, char *argv[]) {
	struct statfs diskInfo;
	int ret = statfs("/", &diskInfo);
	if (ret == -1) {
		std::cout << strerror(errno) << std::endl;
		return -1;
	}

	uint64_t totalSpace = diskInfo.f_bsize * diskInfo.f_blocks;
	uint64_t freeSpace = diskInfo.f_bsize * diskInfo.f_bfree;

	std::cout << totalSpace << std::endl;
	std::cout << freeSpace << std::endl;

	return 0;
}

