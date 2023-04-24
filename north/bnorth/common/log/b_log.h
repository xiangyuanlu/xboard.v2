#pragma once

#include <memory>
#include <string>

#ifdef CAKE_INCLUDE_UTILS
#include <spdlog/spdlog.h>
#else
#include "third_party/spdlog/include/spdlog/spdlog.h"
#endif

//运行日志（默认），新的spdlog调用方式
#define BDebug(...)                                                                                       \
  do {                                                                                                    \
    SPDLOG_LOGGER_CALL(xbrother::log::getLog().getLogger4Run().get(), spdlog::level::debug, __VA_ARGS__); \
  } while (0)

#define BInfo(...)                                                                                       \
  do {                                                                                                   \
    SPDLOG_LOGGER_CALL(xbrother::log::getLog().getLogger4Run().get(), spdlog::level::info, __VA_ARGS__); \
  } while (0)

#define BWarn(...)                                                                                       \
  do {                                                                                                   \
    SPDLOG_LOGGER_CALL(xbrother::log::getLog().getLogger4Run().get(), spdlog::level::warn, __VA_ARGS__); \
  } while (0)

#define BError(...)                                                                                     \
  do {                                                                                                  \
    SPDLOG_LOGGER_CALL(xbrother::log::getLog().getLogger4Run().get(), spdlog::level::err, __VA_ARGS__); \
  } while (0)

#define BFatal(...)                                                                                          \
  do {                                                                                                       \
    SPDLOG_LOGGER_CALL(xbrother::log::getLog().getLogger4Run().get(), spdlog::level::critical, __VA_ARGS__); \
  } while (0)

#define MAX_LOG_RECORD_LEN 2048

namespace xbrother {
class BLog {
 public:
  BLog();
  ~BLog();
  BLog(const BLog &) = delete;
  BLog &operator=(const BLog &) = delete;

 public:
  //设置日志级别
  void SetLogLevel(const std::string &level);

  //初始化日志
  void InstallLog(const std::string &dir, const std::string &run, const std::string &debug, int count, int size, const std::string &unit,
                  const std::string &level, int flushInterval, const std::string &moduleName);

  //单例
  static BLog &GetLog();

  //打印日志
  void Logv(const std::string &type, const std::string &level, const char *file, int line, const char *fmt...);

  //返回日志器
  std::shared_ptr<spdlog::logger> getLogger4Run() { return m_logger4Run; }

 private:
  std::shared_ptr<spdlog::logger> m_logger4Run;  // spdlog运行日志
  char m_logBuf[MAX_LOG_RECORD_LEN];

  //返回日志大小单位，支持KB、MB、GB
  int GetUnit(const std::string &);
};

}  // namespace xbrother
