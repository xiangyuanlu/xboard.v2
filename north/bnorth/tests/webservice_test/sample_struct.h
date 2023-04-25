#pragma once

#include <iostream>
#include <string>

#include "third_party/xpack/xml.h"

//必须定义XML序列化方式!必须定义XML序列化方式!必须定义XML序列化方式!
//放在XML Text中的例子：
// XPACK(O(UserName, PassWord, FSUID, FSUIP, FSUMAC, FSUVER, Code));
//放在XML Attribute中的例子：
// XPACK(X(F(ATTR), UserName, PassWord, FSUID, FSUIP, FSUMAC, FSUVER, Code));
//更多用法，请看xboard.v2/third_party/xpack/README.md

struct LoginInfo {
  std::string UserName;
  std::string PassWord;
  std::string SUID;
  std::string SUIP;
  std::string SUPort;
  std::string Description;
  void Print() {
    std::cout << "LoginInfo: " << std::endl
              << UserName << PassWord << SUID << SUIP << SUPort << Description
              << std::endl;
  }
  XPACK(O(UserName, PassWord, SUID, SUIP, SUPort, Description));
};

struct CommonRespInfo {
  std::string FailureCode;
  std::string FailureCause;
  CommonRespInfo() : FailureCode("0"), FailureCause("success") {}
  XPACK(O(FailureCode, FailureCause));
};

/*
"Login": {
        "Description": "FSU 注册信息",
        "PKTYPE": "LOGIN",
        "UserName": "chinatelecom",
        "Password": "chinatelecom",
        "SUID": "services/FSUService",
        "SUIP": "192.168.33.207",
        "SUPort": 8080
    },
*/