//
// Created by chenjiachuan on 2019/8/16.
//
#include "supervise.h"

#include <fcntl.h>
#include <linux/input.h>
#include <linux/types.h>
#include <linux/watchdog.h>
#include <spdlog/sinks/rotating_file_sink.h>
#include <spdlog/spdlog.h>
#include <stdlib.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/sysinfo.h>
#include <sys/times.h>
#include <sys/types.h>
#include <unistd.h>

#include <chrono>
#include <cinatra.hpp>
#include <fstream>
#include <iostream>
#include <mutex>
#include <random>
#include <thread>

#include "INIReader.h"
#include "handy/daemon.h"
#include "handy/util.h"

using namespace std;
using namespace handy;

void supervise::usage() {
  cout << "Usage: option " << endl;
  cout << "-h    display this usage information" << endl;
  cout << "-p    set config path" << endl;
  cout << endl;
  exit(0);
}

void supervise::cUsage() {
  std::cout << "###########################################client "
               "-mode########################################"
            << endl;
  cout << "Usage:option: " << endl;
  cout << "stop     [all programName] " << endl;
  cout << "start    [all programName] " << endl;
  cout << "status   [all programName] " << endl;
  cout << "restart  [all programName]" << endl;
  cout << "setlevel [loglevel number]" << endl;
  cout << "reload   " << endl;
  cout << "example: stop xweb" << endl;
  cout << "####################################################################"
          "################################"
       << endl;
}

void supervise::parseCommandLine(int argc, char **args) {
  if (argc == 2 && strcmp(args[1], "-h") == 0) {
    usage();
  }
  if (argc == 3 && strcmp(args[1], "-p") == 0) {
    string path = args[2];
    SPDLOG_INFO("config path:{0}", path.c_str());
    processes::parseConfig(path);
  }
}

void supervise::unRegSignal() { ::signal(SIGCHLD, SIG_IGN); }

void supervise::regSignal() {
  handy::Signal::signal(SIGCHLD, [this] {
    msg.getBase().wakeup();
    msg.getBase().safeCall([this] { wait(); });
  });
}

int supervise::getRandom() {
  random_device r;
  default_random_engine e1(r());
  // 30秒到120秒的random机值
  std::uniform_int_distribution<int> uniform_dist(30, 120);
  return uniform_dist(e1);
}

void supervise::run(int argc, char **args) {
  //后台模式
  if (argc == 3 && (strcmp(args[1], "-p") == 0)) {
    msgPtr = &msg;
    //先结束配置的进程
    for (auto &cnf : processes::getConfigs()) {
      SPDLOG_INFO("kill process name:{0}", cnf.second.programName_.c_str());
      process::processKillName(cnf.second.programName_);
    }
    //获取各个小软件的版本信息
    //注册安健功能
    thread run([this] { recovery(); });
    run.detach();

    thread detectTh([this] { detectLoad(); });
    detectTh.detach();

    //定时上报syswatch上的机器信息
    // 1000 * 60 * 5); 定时喂狗
    msg.addTask(
        1000, [this] { sendWatchDog(); }, 500);
    //定期监控进程5分钟作一次
    msg.addTask(
        1000 * 60 * 6, [this] { loopWaitAll(); }, 1000 * 60 * 5);
    //注册wait处理
    msg.getBase().safeCall([this] { wait(); });
    //注册信息
    regSignal();
    //开启指定进程
    auto info = processes::start("all");
    SPDLOG_ERROR("start process info:{0}", info.c_str());
    //开启server模式
    msg.startServer();
  } else {  //命令行模式
    if (argc == 2) {
      //输出版本信息
      if (strcmp(args[1], "-v") == 0) {
        std::cout << "v1.0.0";
        exit(0);
      }
    }
    if (!msg.startClient()) {
      std::cout << "supervise service is not exist" << std::endl;
      exit(-1);
    }
    thread run([this] { msg.getBase().loop(); });
    run.detach();
    if (argc == 2) {
      if (strcmp(args[1], "-s") == 0) {
        msg.sendRequest("stop all");
        exit(0);
      }
    }
    //支持通过命令参数进行进程启停操作
    if (argc == 3) {
      if (strcmp(args[1], "restart") == 0 || strcmp(args[1], "stop") == 0 ||
          strcmp(args[1], "start") == 0) {
        std::string cmd = args[1] + std::string(" ") + args[2];
        msg.sendRequest(cmd.c_str());
        exit(0);
      }
    }

    cUsage();
    //解析用户输入
    while (true) {
      string command;
      char buf[50] = {'\0'};
      std::cin.getline(buf, sizeof(buf));
      command = buf;
      if (command.find("stop") != string::npos ||
          command.find("status") != string::npos ||
          command.find("restart") != string::npos ||
          command.find("reload") != string::npos ||
          command.find("start") != string::npos ||
          command.find("setlevel") != string::npos) {
        if (command.find("reload") == string::npos &&
            command.find(" ") == string::npos) {
          command += " ";
          command += " all";
        }
        msg.sendRequest(command);
        std::cout << command << " send success!" << std::endl;
      }
    }
  }
}

message *msgPtr = nullptr;

void supervise::wait() {
  //处理外后在次注册信息程序
  vector<string> names;
  regSignal();
  processes::waitAll(names);
  //重新启动
  for (auto &name : names) {
    if (processes::isCanStartProcess(name)) {
      SPDLOG_ERROR("restart name:{0}", name.c_str());
      processes::start(name);
    }
  }
}

void supervise::sendWatchDog() {
  static std::once_flag onceDo;
  call_once(onceDo, [this] {
    int retry = 3;
    do {
      process::processKillName("watchdog");
      std::this_thread::sleep_for(std::chrono::milliseconds(1000));
      watchDog = open("/dev/watchdog", O_RDWR);
      if (watchDog == -1) {
        SPDLOG_ERROR("open watchdog fail, errno {0}", strerror(errno));
      }
      --retry;
    } while (watchDog == -1 && retry > 0);

    int timeout = 10;
    int ret = ioctl(watchDog, WDIOC_SETTIMEOUT, &timeout);
    if (ret < 0) {
      SPDLOG_ERROR("watchdog set timeout {0} failed, error {1}", timeout,
                   strerror(errno));
      do {
        timeout = 8;
        ret = ioctl(watchDog, WDIOC_SETTIMEOUT, &timeout);
        if (ret < 0) {
          SPDLOG_ERROR("watchdog set timeout {0} failed, error {1}", timeout,
                       strerror(errno));
        } else {
          SPDLOG_ERROR("watchdog set timeout {0} ok", timeout);
          break;
        }
        timeout = 5;
        ret = ioctl(watchDog, WDIOC_SETTIMEOUT, &timeout);
        if (ret < 0) {
          SPDLOG_ERROR("watchdog set timeout {0} failed, error {1}", timeout,
                       strerror(errno));
        } else {
          SPDLOG_ERROR("watchdog set timeout {0} ok", timeout);
          break;
        }
      } while (false);
    } else {
      SPDLOG_ERROR("watchdog set timeout {0} ok", timeout);
    }
  });
  if (watchDog != -1) {
    int ret = ioctl(watchDog, WDIOC_KEEPALIVE, 0);
    if (ret < 0) {
      SPDLOG_ERROR("watchdog run failed, errno {0}", strerror(errno));
    } else {
      SPDLOG_INFO("watchdog run");
    }
  }
}
void supervise::keepAlive() {
  std::this_thread::sleep_for(std::chrono::milliseconds(60000));
  while (true) {
    std::this_thread::sleep_for(std::chrono::milliseconds(60000));
    auto conf = processes::getConfigs();
    for (const auto &cf : conf) {
      if (cf.second.keep_alive_url != "") {
        auto cli = cinatra::client_factory::instance().new_client();
        auto resp = cli->get(cf.second.keep_alive_url, 10);
        if ((resp.status != 200) &&
            (processes::getProcessState(cf.second.programName_) == "RUNING")) {
          processes::restart(cf.second.programName_);
          SPDLOG_ERROR(
              "program:{0} keep-alive detect falied ,rc:{1} ,restart this "
              "program",
              cf.second.programName_, resp.status);
        }
        cli->close();
      }
    }
  }
}
void supervise::stateLed() {
  SPDLOG_DEBUG("set stateLed start");
  static std::once_flag onceDo;
  call_once(onceDo, [this] {
    ledFD = open("/sys/class/xbrother/gpio/state-led/value", O_RDWR);
    if (eventFD == -1) {
      SPDLOG_ERROR("open state led fd fail message:%s", strerror(errno));
    }
  });
  if (processes::isRun("xboard")) {
    char buf[1] = {'0'};
    write(ledFD, buf, sizeof(buf));
  } else {
    char buf[1] = {'1'};
    write(ledFD, buf, sizeof(buf));
  }
}

void supervise::recovery() {
  static std::once_flag onceDo;
  call_once(onceDo, [this] {
    int num = 3;
    do {
      eventFD = open("/dev/input/event0", O_RDONLY);
      if (eventFD == -1) {
        SPDLOG_ERROR("open event fd fail message:{0}", strerror(errno));
      }
      --num;
      std::this_thread::sleep_for(std::chrono::milliseconds(1000));
    } while (eventFD == -1 && num > 0);
  });
  struct input_event ev;
  int isReboot = false;
  while (true) {
    memset(&ev, 0, sizeof(struct input_event));
    int ret = read(eventFD, &ev, sizeof(struct input_event));
    if (ret != sizeof(struct input_event)) {
      SPDLOG_ERROR("read error, ret: {0}\n", ret);
      break;
    }

    if (ev.type == EV_KEY && ev.code == 57) {
      if (ev.value) {
        isReboot = true;
        auto rebootHandle = [&]() {
          int count = 0;
          while (isReboot) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            count += 10;
            if (count > 3000) {
              SPDLOG_ERROR("reboot system by recovery {0}", strerror(errno));
              spdlog::default_logger()->flush();
              std::this_thread::sleep_for(std::chrono::milliseconds(5000));
              system("reboot");
            }
          }
        };
        std::thread rbThread(rebootHandle);
        rbThread.detach();
      } else {
        isReboot = false;
      }
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(1000));
  }
}

//定期检查进程状态主要是为了防止信号丢失的可能的情况
void supervise::loopWaitAll() {
  SPDLOG_DEBUG(" loop wait all data");
  vector<string> procNames;
  processes::waitAll(procNames);
  for (auto &name : procNames) {
    if (processes::isCanStartProcess(name)) {
      processes::start(name);
    }
  }
}

void supervise::detectLoad() {
  std::this_thread::sleep_for(std::chrono::milliseconds(5 * 60000));
  while (true) {
    std::this_thread::sleep_for(std::chrono::milliseconds(30000));
    static std::once_flag onceGetCore;
    call_once(onceGetCore, [this] {
      int retry = 3;
      do {
        coreNums = sysconf(_SC_NPROCESSORS_ONLN);
        if (coreNums < 0) {
          SPDLOG_ERROR("get process online error, errno {0}", strerror(errno));
        }
        --retry;
        std::this_thread::sleep_for(std::chrono::milliseconds(1000));
      } while (coreNums < 0 && retry > 0);
      if (coreNums < 0) {
        loadThreshold = 0.9;
      } else {
        loadThreshold = 0.9 * coreNums;
      }
    });
    // 获取平均负载
    double loadavg[3];
    int ret = getloadavg(loadavg, 3);
    if (ret < 0) {
      SPDLOG_ERROR("get loadavg error, errno {0}", strerror(errno));
    } else {
      if ((loadavg[1] >= (2 * loadThreshold)) ||
          (loadavg[2] >= loadThreshold)) {
        SPDLOG_ERROR(
            "one of loadavg exceed {0}, 1 minute {1}, 5 minute {2}, 15 minute "
            "{3}",
            loadThreshold, loadavg[0], loadavg[1], loadavg[2]);
        // 重启xboard.v2  xweb
        auto resutMsg = processes::stopStore("all");
        vector<string> procNames;
        processes::waitAll(procNames);
        //延时启动，让负载下降，但是不能延时过大，这样可能会导致中断告警
        std::this_thread::sleep_for(std::chrono::milliseconds(3000));
        resutMsg = processes::start("all");
        SPDLOG_ERROR("load to high, restart xboard.v2 and xweb");
        continue;
      }
    }
    // 获取剩余内存
    struct sysinfo info;
    ret = sysinfo(&info);
    if (ret < 0) {
      SPDLOG_ERROR("get sysinfo error, errno {0}", strerror(errno));
    } else {
      long long totalMemory = info.totalram * info.mem_unit;
      long long freeMemory = info.freeram * info.mem_unit;
      double used = (totalMemory - freeMemory) / totalMemory;
      if (used >= 0.8) {
        SPDLOG_ERROR("memory used {0}", used);
        // 重启xboard.v2  xweb
        auto resutMsg = processes::stopStore("all");
        vector<string> procNames;
        processes::waitAll(procNames);
        //延时启动，让负载下降，但是不能延时过大，这样可能会导致中断告警
        std::this_thread::sleep_for(std::chrono::milliseconds(3000));
        resutMsg = processes::start("all");
        SPDLOG_ERROR("memory too high, restart xboard.v2 and xweb");
      }
    }
  }
}

void initLog() {
  auto logger = spdlog::rotating_logger_mt(
      "syswatch", "/xbrother/data/log/syswatch.log", 1048576, 3);

  spdlog::set_default_logger(logger);
  logger->set_pattern("[%m-%d %H:%M:%S][%t][%s:%#][%L] : %v");
  spdlog::set_level(static_cast<spdlog::level::level_enum>(3));
  spdlog::flush_on(static_cast<spdlog::level::level_enum>(3));
}

int main(int argc, char **argv) {
  supervise sup;

  if (argc == 3 && (strcmp(argv[1], "-p") == 0)) {
    this_thread::sleep_for(chrono::seconds(20 * 1));
    initLog();

    SPDLOG_ERROR("############service - mode############");
    sup.parseCommandLine(argc, argv);
  }
  sup.run(argc, argv);

  return 0;
}
