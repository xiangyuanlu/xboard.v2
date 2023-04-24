#include <stdarg.h>

#ifdef CAKE_INCLUDE_UTILS
#include "b_log.h"
#include "spdlog/sinks/rotating_file_sink.h"
#else
#include "b_log.h"
#include "third_party/spdlog/include/spdlog/sinks/rotating_file_sink.h"
#endif

namespace xbrother {

BLog::BLog() {
  m_logger4Run = std::make_shared<spdlog::logger>("LoggerRun");
  m_logBuf[0] = 0;
}

BLog::~BLog() {
  if (m_logger4Run) m_logger4Run->flush();
}

BLog &BLog::GetLog() {
  static BLog glog;
  return glog;
}

void BLog::SetLogLevel(const std::string &level) {
  if (level == "fatal") {
    m_logger4Run->set_level(spdlog::level::critical);
  } else if (level == "error") {
    m_logger4Run->set_level(spdlog::level::err);
  } else if (level == "warn") {
    m_logger4Run->set_level(spdlog::level::warn);
  } else if (level == "info") {
    m_logger4Run->set_level(spdlog::level::info);
  } else if (level == "debug") {
    m_logger4Run->set_level(spdlog::level::debug);
  } else {
    m_logger4Run->set_level(spdlog::level::trace);
  }
}

void BLog::InstallLog(const std::string &dir, const std::string &run, const std::string &debug, int count, int size, const std::string &unit,
                      const std::string &level, int flushInterval, const std::string &moduleName) {
  //设置日志滚动
  m_logger4Run = spdlog::rotating_logger_mt(moduleName + "Run", dir + "/" + run, size * GetUnit(unit), count);

  //设置日志样式：时间、日志级别、线程ID、文件名和行号
  m_logger4Run->set_pattern("[%Y%m%d %H:%M:%S.%f] [%L] [%t] [%s:%#] %v");

  //设置日志级别
  SetLogLevel(level);

  //设置flush策略
  spdlog::flush_every(std::chrono::seconds(flushInterval));
}

void BLog::Logv(const std::string &type, const std::string &level, const char *file, int line, const char *fmt...) {
  //组装字符串
  char *p = m_logBuf;
  char *limit = m_logBuf + MAX_LOG_RECORD_LEN;
  try {
    va_list args;
    va_start(args, fmt);
    p += vsnprintf(p, limit - p, fmt, args);
    va_end(args);
  } catch (...) {
    return;
  }
  p += snprintf(p, limit - p, " (%s:%d)", file, line);

  p = std::min(p, limit - 2);
  while (*--p == '\n') {
  }
  *++p = '\0';

  //根据type区分运行和调试日志
  if (type == "run") {
    if (level == "fatal") {
      m_logger4Run->critical("{}", m_logBuf);
    } else if (level == "error") {
      m_logger4Run->error("{}", m_logBuf);
    } else if (level == "warn") {
      m_logger4Run->warn("{}", m_logBuf);
    } else if (level == "debug") {
      m_logger4Run->debug("{}", m_logBuf);
    } else {
      m_logger4Run->info("{}", m_logBuf);
    }
  }
}

int BLog::GetUnit(const std::string &unit) {
  if (unit == "KB") {
    return 1 << (1 * 10);
  } else if (unit == "MB") {
    return 1 << (2 * 10);
  } else if (unit == "GB") {
    return 1 << (3 * 10);
  } else {
    return 0;
  }
}

}  // namespace xbrother
