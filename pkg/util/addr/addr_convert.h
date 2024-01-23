#pragma once

#include <time.h>

#include <string>
#include <vector>

namespace xbrother {
namespace util {
bool IsIPv4(const std::string &str);
bool IsIPv6(const std::string &str);
std::string GetIpKey(const std::string &url);
void replaceString(const std::string &url);
std::vector<std::string> GetIpFromHostbyname(const std::string &url);
std::vector<std::string> GetIpFromAddrinfo(const std::string &hostname);
std::vector<std::string> GetIpFromNslookup(const std::string &url);

}  // namespace util
}  // namespace xbrother
