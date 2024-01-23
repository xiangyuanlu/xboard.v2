#include "addr_convert.h"

#include <arpa/inet.h>
#include <netdb.h>
#include <stdio.h>
#include <stdlib.h>

#include <iostream>
#include <regex>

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

void replaceString(const std::string &url) {
  std::string strNats = url;
  auto urlkey = GetIpKey(url);
  std::vector<std::string> ips = {"192.168.1.1", "192.168.1.2", "192.168.1.3"};

  for (const auto &ip : ips) {
    std::string modifiedStrNats = strNats;
    size_t pos = modifiedStrNats.find(urlkey);

    // 如果找到了要替换的子字符串
    if (pos != std::string::npos) {
      modifiedStrNats.replace(pos, urlkey.size(), ip);
      std::cout << modifiedStrNats << std::endl;
    }
  }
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
