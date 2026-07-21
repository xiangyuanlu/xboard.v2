//
// Created by chenjiachuan on 2019/8/15.
//
#include "process.h"

#include <dirent.h>
#include <fcntl.h>
#include <spdlog/spdlog.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/types.h>
#include <sys/wait.h>

#include <cmrc/cmrc.hpp>
#include <iostream>
#include <sstream>

#include "INIReader.h"
#include "handy/file.h"
#include "message.h"

using namespace std;
using namespace handy;
CMRC_DECLARE(ini);

map<string, shared_ptr<process>> processes::procs;
configs processes::conf;
recursive_mutex processes::lock_;
std::mutex processes::confLock_;
string processes::path_;
map<std::string, int8_t> processes::stopProcess_;

namespace {

  const char kXnorthVolcanicClound[] = "xnorth_volcanic_clound";
  const char kXnorthVolcanicCloundPath[] =
      "/opt/data/xnorth_volcanic_clound/xnorth_volcanic_clound";
  
  bool checkRequiredPath(const configItem &item, string &reason) {
    if (item.requiredPath_.empty()) {
      return true;
    }
  
    auto separator = item.requiredPath_.find_last_of('/');
    if (separator != string::npos && separator > 0) {
      auto parentPath = item.requiredPath_.substr(0, separator);
      struct stat parentStat;
      if (stat(parentPath.c_str(), &parentStat) != 0) {
        reason = "parent directory does not exist: " + parentPath;
        return false;
      }
      if (!S_ISDIR(parentStat.st_mode)) {
        reason = "parent path is not a directory: " + parentPath;
        return false;
      }
    }
  
    struct stat pathStat;
    if (stat(item.requiredPath_.c_str(), &pathStat) != 0) {
      reason = "required executable does not exist";
      return false;
    }
    if (!S_ISREG(pathStat.st_mode)) {
      reason = "required path is not a regular file";
      return false;
    }
    if (access(item.requiredPath_.c_str(), X_OK) != 0) {
      reason = "required executable is not executable";
      return false;
    }
    return true;
  }
  
  }  // namespace
  

bool processes::isCanStartProcess(const string &name) {
  lock_guard<recursive_mutex> lock(lock_);
  if (stopProcess_.find(name) == stopProcess_.end()) {
    return true;
  }
  return false;
}

string processes::status(const std::string &param) {
  lock_guard<recursive_mutex> lock(lock_);
  stringstream msgBuf;
  if (param == "all") {
    for (auto &cnf : conf) {
      if (procs.find(cnf.second.programName_) != procs.end()) {
        auto pro = procs.at(cnf.second.programName_);
        msgBuf << pro->getProcessName() << "         " << pro->state()
               << "    pid:" << pro->pid() << ", uptime:" << pro->times()
               << std::endl;
      } else {
        msgBuf << cnf.second.programName_ << "         STOP" << std::endl;
      }
    }
    return msgBuf.str();
  }
  if (procs.find(param) != procs.end()) {
    auto pro = procs.at(param);
    msgBuf << pro->getProcessName() << "         " << pro->state()
           << "    pid:" << pro->pid() << ", uptime:" << pro->times()
           << std::endl;
  } else {
    msgBuf << param << "         STOP" << std::endl;
  }
  return msgBuf.str();
}

string processes::stopStore(const std::string &param) {
  lock_guard<recursive_mutex> lock(lock_);
  SPDLOG_INFO("stop store info param:{0}", param.c_str());
  //排除看门狗
  if (param.find("xwatchdog") != std::string::npos) {
    return status(param);
  }
  if (param == "all") {
    for (auto &p : procs) {
      //排除看门狗
      if (p.second->getProcessName().find("xwatchdog") != std::string::npos) {
        continue;
      }
      if (p.second->processKill()) {
        stopProcess_[p.second->getProcessName()] = 0;
      }
    }
  } else {
    for (auto &p : procs) {
      if (p.second->getProcessName() == param) {
        if (p.second->processKill()) {
          stopProcess_[p.second->getProcessName()] = 0;
        }
        break;
      }
    }
  }
  return status(param);
}

string processes::stop(const std::string &param) {
  lock_guard<recursive_mutex> lock(lock_);
  //排除看门狗
  if (param.find("xwatchdog") != std::string::npos) {
    return status(param);
  }
  if (param == "all") {
    for (auto &p : procs) {
      //排除看门狗
      if (p.second->getProcessName().find("xwatchdog") != std::string::npos) {
        continue;
      }
      p.second->processKill();
    }
  } else {
    for (auto &p : procs) {
      if (p.second->getProcessName() == param) {
        p.second->processKill();
        break;
      }
    }
  }
  return status(param);
}

#define BUF_SIZE 1024
pid_t process::getPidbyName(const std::string &processName) {
  DIR *dir;
  struct dirent *ptr;
  FILE *fp;
  char filepath[50];
  char cur_task_name[50];
  char buf[BUF_SIZE];
  pid_t pid = -1;
  dir = opendir("/proc");
  if (NULL != dir) {
    while ((ptr = readdir(dir)) != NULL)  //循环读取/proc下的每一个文件/文件夹
    {
      try {
        //如果读取到的是"."或者".."则跳过，读取到的不是文件夹名字也跳过
        if ((strcmp(ptr->d_name, ".") == 0) || (strcmp(ptr->d_name, "..") == 0))
          continue;
        if (DT_DIR != ptr->d_type) continue;

        sprintf(filepath, "/proc/%s/status",
                ptr->d_name);  //生成要读取的文件的路径
        fp = fopen(filepath, "r");
        if (NULL != fp) {
          if (fgets(buf, BUF_SIZE - 1, fp) == NULL) {
            fclose(fp);
            continue;
          }
          sscanf(buf, "%*s %s", cur_task_name);

          //如果文件内容满足要求则打印路径的名字（即进程的PID）
          if (!strcmp(processName.c_str(), cur_task_name)) {
            pid = atoi(ptr->d_name);
            fclose(fp);
            break;
          }
          fclose(fp);
        }
      } catch (...) {
        SPDLOG_ERROR("getPidbyName catch exception");
      }
    }
    closedir(dir);
  }
  return pid;
}

void process::processKillName(const std::string &proName) {
  try {
    int pid = getPidbyName(proName);
    if (pid <= 0) {
      SPDLOG_ERROR("{0} is not running, do not need to kill", proName.c_str());
      return;
    }
    int ret = kill(pid, SIGKILL);
    if (ret < 0) {
      SPDLOG_ERROR("kill {0} failed, error {1}", proName.c_str(),
                   strerror(errno));
    }
  } catch (...) {
    SPDLOG_ERROR("processKillName catch exception");
  }
}

void process::processRunComamnd(const std::string &command, const Args &args,
                                const Env &env, Pipe *in, Pipe *out,
                                Pipe *err) {
  vector<char> envChars = getEnvironmentVariablesBuffer(env);
  vector<char *> argv(args.size() + 2);
  int i = 0;
  argv[i++] = const_cast<char *>(command.c_str());
  for (Args::const_iterator it = args.begin(); it != args.end(); ++it) {
    argv[i++] = const_cast<char *>(it->c_str());
  }
  argv[i] = NULL;
  try {
    int pid = fork();
    if (pid < 0) {
      return;
    } else if (pid == 0) {
      char *p = &envChars[0];
      while (*p) {
        putenv(p);
        while (*p) ++p;
        ++p;
      }
      if (in) {
        dup2(in->readHandle(), STDIN_FILENO);
        in->close(Pipe::CLOSE_BOTH);
      }
      if (out) dup2(out->writeHandle(), STDOUT_FILENO);
      if (err) dup2(err->writeHandle(), STDERR_FILENO);
      if (out) out->close(Pipe::CLOSE_BOTH);
      if (err) err->close(Pipe::CLOSE_BOTH);
      for (int i = 3; i < sysconf(_SC_OPEN_MAX); ++i) {
        close(i);
      }
      execvp(argv[0], &argv[0]);
      SPDLOG_ERROR("execvp file{0} fail:{1}", command.c_str(),
                   ::strerror(errno));
      _exit(72);
    }
    if (in) in->close(Pipe::CLOSE_READ);
    if (out) out->close(Pipe::CLOSE_WRITE);
    if (err) err->close(Pipe::CLOSE_WRITE);
  } catch (...) {
    SPDLOG_ERROR("processRunComamnd catch exception");
  }
}

bool process::processKill() {
  if (state_ == "RUNING") {
    try {
      int ret = kill(pid_, SIGKILL);
      if (ret < 0) {
        SPDLOG_ERROR("kill {0} failed, error {1}", this->processName_.c_str(),
                     strerror(errno));
        return false;
      }
      setStoping();
      SPDLOG_INFO("pricessName:{0} kill", this->processName_.c_str());
      setStoped();
    } catch (...) {
      SPDLOG_ERROR("processKill catch exception");
    }
    return true;
  }
  return false;
}

string processes::reload() {
  lock_guard<recursive_mutex> lock(lock_);
  parseConfig(path_);
  for (auto &cnf : conf) {
    //排除看门狗
    if (cnf.second.programName_.find("xwatchdog") != std::string::npos) {
      continue;
    }
    if (isCanStartProcess(cnf.second.programName_)) {
      stop(cnf.second.programName_);
    }
  }
  for (auto &pro : procs) {
    if (pro.second->getProcessName().find("xwatchdog") != std::string::npos) {
      continue;
    }
    bool isNotExist = true;
    for (auto &cnf : conf) {
      if (pro.second->getProcessName() == cnf.second.programName_) {
        isNotExist = false;
      }
    }
    if (isNotExist) {
      stop(pro.second->getProcessName());
    }
  }
  return status("all");
}

string processes::start(const std::string &param, bool isInit) {
  lock_guard<recursive_mutex> lock(lock_);
  stringstream msgBuf;
  for (auto &cnf : conf) {
    if ((!isInit) &&
        (cnf.second.programName_.find("xwatchdog") != std::string::npos)) {
      continue;
    }
    if (param != "all" && cnf.second.programName_ != param) {
      continue;
    }
    if (cnf.second.programName_.find("xnorth_volcanic_clound") != std::string::npos) {
      if (access("/opt/data/xnorth_volcanic_clound/xnorth_volcanic_clound", F_OK) != 0) {
        continue;
      }
    }
    auto it = procs.find(cnf.second.programName_);
    if (it != procs.end()) {
      if (stopProcess_.find(cnf.second.programName_) != stopProcess_.end()) {
        stopProcess_.erase(cnf.second.programName_);
      }
      processes::restart(cnf.second.programName_);
      continue;
    }
    if (stopProcess_.find(cnf.second.programName_) != stopProcess_.end()) {
      stopProcess_.erase(cnf.second.programName_);
    }
    string reason;
    if (!checkRequiredPath(cnf.second, reason)) {
      SPDLOG_WARN("skip process {0}, required path {1} is unavailable: {2}",
                  cnf.second.programName_.c_str(),
                  cnf.second.requiredPath_.c_str(), reason.c_str());
      if (param != "all") {
        break;
      }
      continue;
    }
    auto pro = process::launch(cnf.second.programName_, cnf.second.commandLine_,
                               cnf.second.args_, cnf.second.env_);
    if (pro) {
      SPDLOG_ERROR("create process commandLine:{0} pid:{1} ",
                   cnf.second.commandLine_.c_str(), pro->pid());
      pro->setRun();
      processes::add(pro);
      pro->setCmdLine(cnf.second.commandLine_);
      if (stopProcess_.find(cnf.second.programName_) != stopProcess_.end()) {
        stopProcess_.erase(cnf.second.programName_);
      }
    } else {
      SPDLOG_ERROR("fail to create process commandLine:{0}",
                   cnf.second.commandLine_.c_str());
    }
    if (param != "all") {
      break;
    }
  }
  return status(param);
}

string processes::restart(const std::string &param) {
  lock_guard<recursive_mutex> lock(lock_);
  stop(param);
  return status(param);
}

string process::times() {
  struct rusage usage;
  if (state_ == "RUNING") {
    auto curTime = std::chrono::steady_clock::now();
    auto dataDuration = std::chrono::duration_cast<std::chrono::seconds>(curTime - runTime_).count();
    int h = dataDuration / 3600;
    int m = (dataDuration / 60) % 60;
    int s = dataDuration % 60;
    string tStr = to_string(h) + ":" + to_string(m) + ":" + to_string(s);
    return tStr;
  }
  return "";
}

vector<char> process::getEnvironmentVariablesBuffer(const Env &env) {
  std::vector<char> envbuf;
  std::size_t pos = 0;
  try {
    for (Env::const_iterator it = env.begin(); it != env.end(); ++it) {
      std::size_t envlen = it->first.length() + it->second.length() + 1;
      envbuf.resize(pos + envlen + 1);
      std::copy(it->first.begin(), it->first.end(), &envbuf[pos]);
      pos += it->first.length();
      envbuf[pos] = '=';
      ++pos;
      std::copy(it->second.begin(), it->second.end(), &envbuf[pos]);
      pos += it->second.length();
      envbuf[pos] = '\0';
      ++pos;
    }
    envbuf.resize(pos + 1);
    envbuf[pos] = '\0';
  } catch (...) {
    SPDLOG_ERROR("getEnvironmentVariablesBuffer catch exception");
  }
  return envbuf;
}

shared_ptr<process> process::launch(const string &processName,
                                    const string &command, const Args &args,
                                    const Env &env) {
  if (!file::fileExists(command)) {
    SPDLOG_ERROR("command file is not eixt :{0}", command.c_str());
    return nullptr;
  }
  vector<char> envChars = getEnvironmentVariablesBuffer(env);
  vector<char *> argv(args.size() + 2);
  int i = 0;
  argv[i++] = const_cast<char *>(command.c_str());
  for (Args::const_iterator it = args.begin(); it != args.end(); ++it) {
    argv[i++] = const_cast<char *>(it->c_str());
  }
  argv[i] = NULL;
  int pid;
  try {
    pid = fork();
    if (pid < 0) {
      return nullptr;
    } else if (pid == 0) {
      char *p = &envChars[0];
      while (*p) {
        putenv(p);
        while (*p) ++p;
        ++p;
      }
      int fd = open("/dev/null", 0);
      if (fd >= 0) {
        close(0);
        dup2(fd, 0);
        dup2(fd, 1);
        dup2(fd, 2);
        close(fd);
      }
      for (int i = 3; i < sysconf(_SC_OPEN_MAX); ++i) {
        close(i);
      }
      SPDLOG_INFO("going to execvp {0}", command.c_str());
      execvp(argv[0], &argv[0]);
      SPDLOG_ERROR("execvp file{0} fail:{1}", command.c_str(),
                   ::strerror(errno));
      _exit(72);
    }
  } catch (...) {
    SPDLOG_ERROR("launch catch exception");
  }
  return make_shared<process>(process(pid, processName));
}

void processes::parseConfig(string path) {
  lock_guard<recursive_mutex> lock(lock_);
  path_ = path;

  bool fileOK = true;
  try {
    if (access(path_.c_str(), F_OK) != 0) {
      fileOK = false;
    } else {
      struct stat statbuf;
      stat(path_.c_str(), &statbuf);
      int size = statbuf.st_size;
      if (size <= 0) {
        fileOK = false;
      }
    }
  } catch (...) {
    SPDLOG_ERROR("parseConfig catch exception");
  }
  if (!fileOK) {
    auto fs = cmrc::ini::get_filesystem();
    auto cfgIni = fs.open("ini/config.ini");
    int fd = open(path_.c_str(), O_RDWR | O_CREAT, 0660);
    if (fd >= 0) {
      write(fd, cfgIni.cbegin(), cfgIni.size());
      close(fd);
      system("sync");
    }
  }

  INIReader reader(path);
  if (reader.ParseError() != 0) {
    SPDLOG_ERROR("parse config fail");
  }
  conf.clear();
  auto secs = reader.Sections();
  for (auto &sec : secs) {
    configItem item;
    // programName
    item.programName_ = sec;
    // syswtch特别处理
    if (sec == "syswatch") {
      continue;
    }
    // limit_mem default value 0 不限制
    item.limitMem_ = (int)reader.GetInteger(sec, "limitmem", 0);
    // command
    auto commandline = reader.Get(sec, "command", "");
    if (commandline != "") {
      auto args = split(commandline, " ");
      item.commandLine_ = args[0];
      // args
      item.args_.resize(args.size() - 1);
      std::copy(args.begin() + 1, args.end(), item.args_.begin());
    }
    // Evn
    auto env = reader.Get(sec, "environment", "");
    if (env != "") {
      auto envs = split(env, ",");
      for (auto &ev : envs) {
        auto val = split(ev, "=");
        item.env_[val[0]] = val[1];
      }
    }
    //keep_alive
    auto keep_alive_line = reader.Get(sec, "keep_alive_url", "");
    if (keep_alive_line != "") {
      item.keep_alive_url = keep_alive_line;
      SPDLOG_ERROR(" item.keep_alive_url:{0}", item.keep_alive_url);
    }
    item.requiredPath_ = reader.Get(sec, "required_path", "");
    if (item.requiredPath_.empty() && sec == kXnorthVolcanicClound) {
      item.requiredPath_ = kXnorthVolcanicCloundPath;
    }
    conf[item.programName_] = item;
  }
}

void processes::waitAll(std::vector<std::string> &processNames) {
  lock_guard<recursive_mutex> lock(lock_);
  std::vector<std::string> tobeDeleted;
  for (auto &pro : procs) {
    int rc;
    int stat;
    rc = waitpid(pro.second->pid(), &stat, WNOHANG);
    SPDLOG_DEBUG("wait all rc processName:{0} rc:{1} message:{2}",
                 pro.second->getProcessName().c_str(), rc, strerror(errno));
    if (rc > 0) {
      SPDLOG_DEBUG("wait sucess all rc processName:{0}",
                  pro.second->getProcessName().c_str());
      processNames.push_back(pro.second->getProcessName());
      SPDLOG_ERROR("wait all del prlcessName:{0}",
                   pro.second->getProcessName().c_str());
      tobeDeleted.push_back(pro.second->getProcessName());
    } else if (rc < 0) {
      SPDLOG_ERROR("wait pid error {0}", errno);
    }
  }
  for (auto &processName : tobeDeleted) {
    del(processName);
  }
}

std::string processes::setLevel(const std::string &param) {
  lock_guard<recursive_mutex> lock(lock_);
  spdlog::set_level(static_cast<spdlog::level::level_enum>(std::stoi(param)));
  return "set log level " + param;
}

template <class S>
S trim(const S &str) {
  int first = 0;
  int last = int(str.size()) - 1;
  while (first <= last && str[first] == ' ') ++first;
  while (last >= first && str[last] == ' ') --last;
  return S(str, first, last - first + 1);
}

vector<string> processes::split(const string &str, const string &chr) {
  string tmp = trim<string>(str);
  vector<string> strs;
  auto offset = tmp.find(chr);
  while (offset != string::npos) {
    strs.push_back(tmp.substr(0, offset));
    offset += 1;
    tmp = tmp.substr(offset, tmp.size() - offset);
    offset = tmp.find(chr);
  }
  if (tmp != chr) strs.push_back(tmp);
  return strs;
}
