#pragma once

#include <iostream>
#include <string>

#include "third_party/xpack/xml.h"

struct LoginInfo {
  std::string UserName;
  std::string PassWord;
  std::string FSUID;
  std::string FSUIP;
  std::string FSUMAC;
  std::string FSUVER;
  std::string Code;
  void Print() {
    std::cout << "LoginInfo: " << std::endl
              << UserName << " " << PassWord << " " << FSUID << " " << FSUIP
              << " " << FSUMAC << " " << FSUVER << " " << Code << std::endl;
  }
  XPACK(X(F(ATTR), UserName, PassWord, FSUID, FSUIP, FSUMAC, FSUVER, Code));
};

struct CommonRespInfo {
  std::string FailureCode;
  std::string FailureCause;
  CommonRespInfo() : FailureCode("0"), FailureCause("success") {}
  XPACK(O(FailureCode, FailureCause));
};