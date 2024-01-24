#pragma once

#include <time.h>

#include <regex>
#include <string>
#include <vector>

namespace xbrother {
namespace util {
bool IsIPv4(const std::string &str);
bool IsIPv6(const std::string &str);
bool IsIpAddress(const std::string &str);
int CountOccurrences(const std::string &input, const std::string &target);
std::vector<std::string> ExtractSubstrings(const std::string &input, const std::regex &regexPattern);
std::string ReplaceSubstrings(const std::string &input, const std::vector<std::string> &targets,
                              const std::vector<std::string> &replacements);
std::string GetIpKey(const std::string &url);
std::vector<std::string> GetIpFromHostbyname(const std::string &url);
std::vector<std::string> GetIpFromAddrinfo(const std::string &hostname);
std::vector<std::string> GetIpFromNslookup(const std::string &url);

}  // namespace util
}  // namespace xbrother
