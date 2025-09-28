#include "system.h"

#include <stdlib.h>
#include <string.h>

#include <fstream>
#include <iostream>

#include "file_util.h"
#include "shell_util.h"

using namespace std;
// example: ��ȡ1024KB��"M"��λ�´�С float storage = FormatBlockSize(1024, "M");
float FormatBlockSize(const string &src, const string &unit) {
  float fSrc = atol(src.c_str());
  if (unit == "G") {
    return (fSrc / 1024 / 1024);
  } else if (unit == "M") {
    return (fSrc / 1024);
  } else if (unit == "K") {
    return (fSrc);
  } else {
    return -1.0;
  }
}

string System::GetMachineType() {
  std::string archResult;
  writeSystemCmdWithResultOriginal("uname -a", archResult);
  if (archResult.find("FAU-C3000-CN") != std::string::npos) {
    return "FAU-C3000-CN";
  }
  if (CanAccess("/dev/fb0")) {
    return "XBM";
  } else if (CanAccess("/dev/i2c-1") && !CanAccess("/dev/i2c-0")) {
    return "FSU-AGO1";
  } else if (CanAccess("/dev/i2c-5")) {
    return "RBC02-PRO";
  } else if (CanAccess("/dev/i2c-2")) {
    return "RBC02-PHX";
  } else if (CanAccess("/dev/i2c-0")) {
    return "RBC02";
  }
  return "RBA02";
}

void System::SetSystemFile() {
  if (GetMachineType() == "RBC02") {
    ExecCmdWithoutResult("cp /xbrother/app/xweb/config/menu/navmenu_C02.js /xbrother/app/xweb/config/menu/navmenu.js");
    ExecCmdWithoutResult("cp /xbrother/app/xweb/config/templates/config_sys_com_C02.json /xbrother/app/xtemplate/config_sys_com.json");
  } else if (GetMachineType() == "RBA02") {
    ExecCmdWithoutResult("cp /xbrother/app/xweb/config/menu/navmenu_A02.js /xbrother/app/xweb/config/menu/navmenu.js");
    ExecCmdWithoutResult("cp /xbrother/app/xweb/config/templates/config_sys_com_A02.json /xbrother/app/xtemplate/config_sys_com.json");
  } else {
    return;
  }
}

float System::AvailableStorage(const string &mount, const string &unit) {
  string result = "";
  writeSystemCmdWithResultOriginal("df -k | grep " + mount + " | awk '{print $4}'", result);
  if (!result.empty()) {
    return FormatBlockSize(result, unit);
  } else {
    return -1.0;
  }
}