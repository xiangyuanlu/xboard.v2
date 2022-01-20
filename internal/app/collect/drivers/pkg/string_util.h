#include <map>
#include <string>
#include <vector>

void SplitString(const std::string &src, char delimiter, bool oneFlag,
                 std::vector<std::string> &v);

void SplitStringToMap(const std::string &src, char first, char second,
                      std::map<std::string, std::string> &kv);