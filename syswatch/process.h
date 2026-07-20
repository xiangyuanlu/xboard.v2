//
// Created by chenjiachuan on 2019/8/15.
//

#ifndef XBOARD_UTIL_H
#define XBOARD_UTIL_H
#include <signal.h>
#include <stdio.h>
#include <unistd.h>

#include <chrono>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "errno.h"
#include "pipe/pipe.h"

typedef std::vector<std::string> Args;
typedef std::map<std::string, std::string> Env;

class process {
 public:
  pid_t pid() { return pid_; }

  process(pid_t pid, std::string name) : pid_(pid), processName_(name) {
    setRun();
  }
  std::string times();
  static std::shared_ptr<process> launch(const std::string &processName,
                                         const std::string &command,
                                         const Args &args, const Env &env);

  static void processKillName(const std::string &proName);

  static void processRunComamnd(const std::string &comamnd, const Args &args,
                                const Env &env, Pipe *in, Pipe *out, Pipe *err);

  bool processKill();
  std::string state() { return state_; }
  std::string getProcessName() { return processName_; }
  void setRun() {
    runTime_ = std::chrono::steady_clock::now();
    state_ = "RUNING";
  }
  void setStoped() { state_ = "STOPED"; }
  void setStoping() { state_ = "STOPING"; }
  void setCmdLine(std::string cmdline) { cmdline_ = cmdline; }
  std::string getCmdLine() { return cmdline_; }

 private:
  static pid_t getPidbyName(const std::string &processName);

 private:
  static std::vector<char> getEnvironmentVariablesBuffer(const Env &env);
  pid_t pid_;
  std::string state_;
  std::string processName_;
  std::string cmdline_;
  std::chrono::time_point<std::chrono::steady_clock> runTime_;
};

struct configItem {
  std::string programName_;
  Env env_;
  std::string commandLine_;
  Args args_;
  int limitMem_;  //配置的内存设置大小0为不限制
  std::string keep_alive_url;
  std::string requiredPath_;
};

typedef std::map<std::string, configItem> configs;

struct processes {
  static void add(std::shared_ptr<process> pro) {
    std::lock_guard<std::recursive_mutex> lock(lock_);
    procs[pro->getProcessName()] = pro;
  }
  static void del(std::string name) {
    std::lock_guard<std::recursive_mutex> lock(lock_);
    if (procs.find(name) != procs.end()) {
      procs.erase(name);
    }
  }
  static bool isRun(std::string name) {
    std::lock_guard<std::recursive_mutex> lock(lock_);
    if (procs.find(name) != procs.end()) {
      return true;
    }
    return false;
  }
  static std::map<std::string, std::shared_ptr<process>> &getProcess() {
    std::lock_guard<std::recursive_mutex> lock(lock_);
    return procs;
  }
  static std::string getProcessState(const std::string &processName) {
    std::lock_guard<std::recursive_mutex> lock(lock_);
    if (procs.find(processName) == procs.end()) {
      return "";
    }
    return procs[processName]->state();
  }
  static std::string status(const std::string &param = "all");
  static std::string stop(const std::string &param = "all");
  static std::string stopStore(const std::string &param = "all");
  static std::string restart(const std::string &param = "all");
  static std::string start(const std::string &param = "all",
                           bool isInit = false);
  static std::string reload();
  static std::string setLevel(const std::string &param);
  //等待所有的进程
  static void waitAll(std::vector<std::string> &processNames);
  static void parseConfig(std::string path);
  static std::vector<std::string> split(const std::string &str,
                                        const std::string &chr);
  //能不能死掉后自动重启一个进程
  static bool isCanStartProcess(const std::string &name);
  static configs getConfigs() {
    std::lock_guard<std::mutex> lock(confLock_);
    return conf;
  }

 private:
  static std::map<std::string, std::shared_ptr<process>> procs;
  //主动结束的进程不会在启动
  static std::map<std::string, int8_t> stopProcess_;
  static configs conf;
  static std::string path_;
  static std::recursive_mutex lock_;
  static std::mutex confLock_;
};

#endif  // XBOARD_UTIL_H
