#include <vector>
#include <fstream>

#include "pkg/util/os/mount.h"
#include "pkg/util/strings/x_split.h"

bool getMountDir(const std::string &devPath, std::string &mountPath) {
	std::string readline;
	std::vector<std::string> splitStr;
	std::fstream fin("/proc/self/mounts");
	while (getline(fin, readline)) {
		splitStr.resize(0);
		xbrother::util::SplitString(readline, " ", splitStr);
		if (splitStr.size() > 1 && splitStr[0] == devPath) {
			mountPath = splitStr[1];
			return true;
		}
	}
	return false;
}
