//
// Created by chenjiachuan on 2019/8/15.
//

#ifndef XBOARD_UTIL_H
#define XBOARD_UTIL_H
#include <string>

class process {
 public:
  static void processKillName(const std::string &proName);

 private:
  static pid_t getPidbyName(const std::string &processName);
};

#endif  // XBOARD_UTIL_H
