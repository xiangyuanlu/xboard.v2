#include "addr_convert.h"

#include <arpa/inet.h>
#include <netdb.h>
#include <stdio.h>
#include <stdlib.h>

#include <iostream>

#include "pkg/util/log/log.h"

namespace xbrother {
namespace util {

bool IsIPv4(const std::string &str) {
  std::regex ipv4Pattern("^((25[0-5]|2[0-4][0-9]|[0-1]?[0-9][0-9]?)\\.){3}(25[0-5]|2[0-4][0-9]|[0-1]?[0-9][0-9]?)$");
  return std::regex_match(str, ipv4Pattern);
}

bool IsIPv6(const std::string &str) {
  std::regex ipv6Pattern(
      "^(([0-9a-fA-F]{1,4}:){7,7}[0-9a-fA-F]{1,4}|([0-9a-fA-F]{1,4}:){1,7}:|([0-9a-fA-F]{1,4}:){1,6}:[0-9a-fA-F]{1,4}|("
      "[0-9a-fA-F]{1,4}:){1,5}(:[0-9a-fA-F]{1,4}){1,2}|([0-9a-fA-F]{1,4}:){1,4}(:[0-9a-fA-F]{1,4}){1,3}|([0-9a-fA-F]{1,"
      "4}:){1,3}(:[0-9a-fA-F]{1,4}){1,4}|([0-9a-fA-F]{1,4}:){1,2}(:[0-9a-fA-F]{1,4}){1,5}|[0-9a-fA-F]{1,4}:((:[0-9a-fA-"
      "F]{1,4}){1,6})|:((:[0-9a-fA-F]{1,4}){1,7}|:)|fe80:(:[0-9a-fA-F]{0,4}){0,4}%[0-9a-zA-Z]{1,}|::(ffff(:0{1,4}){0,1}"
      ":){0,1}((25[0-5]|(2[0-4]|1{0,1}[0-9]){0,1}[0-9])\\.){3,3}(25[0-5]|(2[0-4]|1{0,1}[0-9]){0,1}[0-9])|([0-9a-fA-F]{"
      "1,4}:){1,4}:((25[0-5]|(2[0-4]|1{0,1}[0-9]){0,1}[0-9])\\.){3,3}(25[0-5]|(2[0-4]|1{0,1}[0-9]){0,1}[0-9]))$");
  return std::regex_match(str, ipv6Pattern);
}

std::string GetIpKey(const std::string &url) {
  std::string strUrl;
  // std::string inputStr = "nats://ke-02-xanole:6882";
  std::regex regexPattern("nats://(.*):6882");

  std::smatch match;
  if (std::regex_search(url, match, regexPattern) && match.size() > 1) {
    std::string extractedValue = match[1].str();
    strUrl = extractedValue;
    std::cout << "Extracted value: " << extractedValue << std::endl;
    Info("Extracted value:{}", extractedValue);
  } else {
    std::cout << "Pattern not matched." << std::endl;
    Error("Pattern not matched.");
  }
  return strUrl;
}

int CountOccurrences(const std::string &input, const std::string &target) {
  int count = 0;
  if (input.empty()) return count;

  size_t pos = 0;

  // 循环查找子串
  while ((pos = input.find(target, pos)) != std::string::npos) {
    // 找到一个子串，增加计数
    count++;
    // 从下一个位置开始查找
    pos += target.length();
  }

  return count;
}

bool IsIpAddress(const std::string &str) {
  std::regex ipRegex("^(\\d{1,3}\\.){3}\\d{1,3}$");
  return std::regex_match(str, ipRegex);
}

std::vector<std::string> ExtractSubstrings(const std::string &input, const std::regex &regexPattern) {
  std::vector<std::string> extractedStrings;

  std::sregex_iterator regexIt(input.begin(), input.end(), regexPattern);
  std::sregex_iterator regexEnd;

  for (; regexIt != regexEnd; ++regexIt) {
    extractedStrings.push_back(regexIt->str(1));
  }

  return extractedStrings;
}

std::string ReplaceSubstrings(const std::string &input, const std::vector<std::string> &targets,
                              const std::vector<std::string> &replacements) {
  std::string result = input;

  for (size_t i = 0; i < targets.size() && i < replacements.size(); ++i) {
    std::regex targetRegex(targets[i]);
    result = std::regex_replace(result, targetRegex, replacements[i]);
  }

  return result;
}

std::vector<std::string> GetIpFromHostbyname(const std::string &hostname) {
  std::vector<std::string> vecIps;
  // const char *hostname = "baidu.com";
  struct hostent *host;

  Info("-----GetIpFromDomainOther:{}", hostname);
  host = gethostbyname(hostname.c_str());
  if (host == NULL) {
    perror("gethostbyname");
    Error("gethostbyname error,errorno={}", errno);
    return vecIps;
  }

  for (int i = 0; host->h_addr_list[i] != NULL; i++) {
    struct in_addr *address = (struct in_addr *)host->h_addr_list[i];
    printf("IP Address: %s\n", inet_ntoa(*address));
    std::string strIp(inet_ntoa(*address));
    std::cout << "strIp=" << strIp << std::endl;
    Info("IP Address:{}", strIp);
    vecIps.push_back(strIp);
  }
  return vecIps;
}

std::vector<std::string> GetIpFromAddrinfo(const std::string &hostname) {
  std::cout << "url = " << hostname << std::endl;
  Info("-----GetIpFromDomain:{}", hostname);
  std::vector<std::string> vecIps;
  // const char *hostname = "baidu.com";
  struct addrinfo hints, *result, *rp;
  int status;

  // 设置 addrinfo 结构
  memset(&hints, 0, sizeof(struct addrinfo));
  hints.ai_family = AF_UNSPEC;      // IPv4 or IPv6
  hints.ai_socktype = SOCK_STREAM;  // Stream socket
  hints.ai_flags = 0;
  hints.ai_protocol = 0;

  // 执行域名解析
  status = getaddrinfo(hostname.c_str(), NULL, &hints, &result);
  if (status != 0) {
    perror("getaddrinfo:");
    fprintf(stderr, "getaddrinfo: %s\n", gai_strerror(status));
    Error("getaddrinfo error:{},errorno={}", gai_strerror(status), errno);
    return vecIps;
    // exit(EXIT_FAILURE);
  }

  std::cout << "getaddrinfo success." << std::endl;
  Info("getaddrinfo success", hostname);
  // 遍历结果并打印IP地址
  for (rp = result; rp != NULL; rp = rp->ai_next) {
    void *addr;
    char ip[INET6_ADDRSTRLEN];

    if (rp->ai_family == AF_INET) {
      struct sockaddr_in *ipv4 = (struct sockaddr_in *)rp->ai_addr;
      addr = &(ipv4->sin_addr);
    } else {
      struct sockaddr_in6 *ipv6 = (struct sockaddr_in6 *)rp->ai_addr;
      addr = &(ipv6->sin6_addr);
    }

    // 将二进制地址转换为字符串表示
    inet_ntop(rp->ai_family, addr, ip, sizeof(ip));
    printf("IP Address: %s\n", ip);
    Info("IP Address:{}", ip);
    vecIps.push_back(std::string(ip));
  }

  // 释放结果
  freeaddrinfo(result);
  return vecIps;
}

std::vector<std::string> GetIpFromNslookup(const std::string &url) {
  std::vector<std::string> vecIps;

  char command[1024];
  snprintf(command, sizeof(command), "nslookup %s | grep 'Address:'", url.c_str());
  // std::cout << "com = " << command << std::endl;
  Info("com={}", command);

  FILE *fp = popen(command, "r");
  if (fp == nullptr) {
    perror("Error executing command");
    Error("Error executing command");
    return vecIps;
  }

  char result[1024];
  while (fgets(result, sizeof(result), fp) != nullptr) {
    char *address_start = strstr(result, "Address:");
    if (address_start != nullptr) {
      // 找到 "Address:" 所在的行
      char *address = address_start + strlen("Address:");

      // 去掉字符串前面的空格
      while (*address == ' ') {
        ++address;
      }

      // 去掉换行符
      char *newline = strchr(address, '\n');
      if (newline != nullptr) {
        *newline = '\0';
      }
      //去掉不部副不符合的ip
      std::string strIp = std::string(address);
      if (strIp.find(':') == std::string::npos) {
        vecIps.push_back(std::string(address));
        Info("push ip={}", strIp);
      }
    }
  }

  if (pclose(fp) == -1) {
    perror("Error closing command");
    Error("Error closing command");
    return vecIps;
  }
  return vecIps;
}
}  // namespace util
}  // namespace xbrother
