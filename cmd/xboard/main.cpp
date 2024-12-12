#include <signal.h>
#include <sys/stat.h>
#include <unistd.h>

#include <memory>
#include <string>

#include "configs/config_json.h"
#include "internal/appmgr/app_manager.h"
#include "internal/pkg/config/xboardconf.h"
#include "internal/pkg/env/env.h"
#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"
#include "third_party/cmdline/cmdline.h"
#include "version.h"

//#include <gperftools/profiler.h>

std::string logLevel;
std::shared_ptr<xbrother::xboard::AppManager> kAppMgr;

bool writeSystemCmdWithResultOriginal(const std::string &cmd,
                                      std::string &result) {
  putenv("LD_LIBRARY_PATH=/lib");
  FILE *stream = NULL;
  stream = popen(cmd.c_str(), "r");  //以只读方式打开
  if (stream == NULL) {              //判断是否打开失败
    putenv("LD_LIBRARY_PATH=/xbrother/app/lib:/xbrother/app/usr/lib");
    return false;
  }

  char buffer[1024];
  memset(buffer, 0, sizeof(buffer));
  while (fgets(buffer, sizeof(buffer), stream) != NULL) {  //循环读取
    result += buffer;
    memset(buffer, 0, sizeof(buffer));
  }

  pclose(stream);
  putenv("LD_LIBRARY_PATH=/xbrother/app/lib:/xbrother/app/usr/lib");
  return true;
}

int main(int argc, char *argv[]) {
  //命令行参数，支持配置文件和版本号
  cmdline::parser p;
  p.add<std::string>("cfg", 'f', "config file path", false, "xboard.json");
  p.add<std::string>("env", 'e', "env file path", false, "env.json");
  p.add("version", 'v', "show version");
  p.add("gitinfo", 'g', "show gitinfo");
  p.parse_check(argc, argv);
  if (p.exist("version")) {
    std::cout << "version :" << xbrother::xboard::Version::kVersion << std::endl;
    return 0;
  } else if (p.exist("gitinfo")) {
    std::cout << "CommitHash    :" << xbrother::xboard::Version::KGitCommitHash << std::endl;
    std::cout << "GitDate       :" << xbrother::xboard::Version::kGitDate << std::endl;
    std::cout << "GitBranch     :" << xbrother::xboard::Version::kGitBranch << std::endl;
    std::cout << "CommitSubject :" << xbrother::xboard::Version::KGitCommitSubject << std::endl;
  }

  //初始化环境配置
  xbrother::EnvVar::GetInstance()->Init(p.get<std::string>("env"));

  //根据环境配置组合生成xboard配置
  std::shared_ptr<xbrother::XBoardConf> cfg;
  xbrother::EnvVar::GetInstance()->CombineConf<xbrother::XBoardConf>(p.get<std::string>("cfg"), xboard_json, cfg);

  // //守护进程
  // if (daemon(1, 0)) {
  //   Error("daemon failed:{}", strerror(errno));
  //   return -1;
  // }

  //初始化日志
  logLevel = cfg->logger.level;
  xbrother::log::getLog().installLog(cfg->logger.dir, cfg->logger.run, cfg->logger.debug, cfg->logger.count, cfg->logger.size, cfg->logger.unit,
                                     cfg->logger.level, cfg->logger.flushInterval, xbrother::xboard::Version::kName);

  Info("{} : begin", xbrother::xboard::Version::kName);

  if (access("/xbrother/app/io_ko/init.sh", F_OK) == 0) {
    if (chmod("/xbrother/app/io_ko/init.sh", S_IRUSR | S_IWUSR | S_IXUSR) !=
        0) {
      Error("fail to chmod +x /xbrother/app/io_ko/init.sh");
    } else {
      std::string result;
      if (writeSystemCmdWithResultOriginal("sh /xbrother/app/io_ko/init.sh",
                                           result)) {
        Info("success to install di/do ko driver");
        if (writeSystemCmdWithResultOriginal("find /dev -name \"ic*\" -type c "
                                             "-exec sh -c \'echo 1 > {}\' \\",
                                             result)) {
          Info("set di mode 1");
          if (writeSystemCmdWithResultOriginal(
                  "find /dev -name \"ic*\" -type c "
                  "-exec sh -c \'cat {}\' \\",
                  result)) {
            Info("di mode {}", result);
          }
        } else {
          Error("fail to set di mode 1");
        }
      } else {
        Error("fail to install di/do ko driver");
      }
    }
  } else {
    Error("there is no /xbrother/app/io_ko/init.sh");
  }

  // App初始化
  kAppMgr = std::make_shared<xbrother::xboard::AppManager>();
  int ret = kAppMgr->Init(cfg);
  if (ret != SUCCESS_X) {
    Error("{} : app manager init failed:{}", xbrother::xboard::Version::kName, getErrMsg(ret));
    return -1;
  }

  //注册信号，通过kill -TERM结束程序
  signal(SIGTERM, [](int sig) {
    Warn("{} : receive SIGTERM to stop", xbrother::xboard::Version::kName);
    int ret = kAppMgr->Stop();
    if (ret != SUCCESS_X) {
      Error("{} : app manager stop failed:{}", xbrother::xboard::Version::kName, getErrMsg(ret));
    }
  });

  //注册信号，通过kill -USR1调低日志等级，通过kill -USR2恢复日志等级
  signal(SIGUSR1, [](int sig) {
    Warn("{} : receive SIGUSR1 to reduce log level", xbrother::xboard::Version::kName);
    xbrother::log::getLog().setLogLevel("trace");
  });
  signal(SIGUSR2, [](int sig) {
    Warn("{} : receive SIGUSR2 to recover log level", xbrother::xboard::Version::kName);
    xbrother::log::getLog().setLogLevel(logLevel);
  });

  // ProfilerStart("xboard.prof");

  // App启动
  ret = kAppMgr->Start();
  if (ret != SUCCESS_X) {
    Error("{} : app manager start failed:{}", xbrother::xboard::Version::kName, getErrMsg(ret));
    return -1;
  }

  // ProfilerStop();

  Info("{} : end", xbrother::xboard::Version::kName);
  sleep(5);
  return 0;
}
