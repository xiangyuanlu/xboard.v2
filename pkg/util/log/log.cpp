#include <stdarg.h>

#include "log.h"
#include "third_party/spdlog/include/spdlog/sinks/rotating_file_sink.h"
#include "third_party/spdlog/include/spdlog/async.h"

using namespace std;

namespace xbrother{
	log& log::getLog(){
		static log glog;
		return glog;
	}

	void log::installLog(const std::string &dir, const std::string &file, int count, int size, const std::string &unit, const std::string &level, const std::string &moduleName) {
		m_dir = dir;
		m_file = file;
		m_count = count;
		m_size = size * getUnit(unit);
		m_level = level;
		m_moduleName = moduleName;

		//设置日志滚动
		m_logger = spdlog::create_async<spdlog::sinks::rotating_file_sink_mt>(m_moduleName, m_dir+"/"+m_file, m_size, m_count);

		//设置日志样式：时间、日志级别、线程ID、文件名和行号
		m_logger->set_pattern("[%Y%m%d %H:%M:%S.%f] [%L] [%t] [%@] %v");

		//设置日志级别
		if (m_level == "fatal") {
			m_logger->set_level(spdlog::level::critical);
			m_logger->flush_on(spdlog::level::critical);
		} else if (m_level == "error") {
			m_logger->set_level(spdlog::level::err);
			m_logger->flush_on(spdlog::level::err);
		} else if (m_level == "warn") {
			m_logger->set_level(spdlog::level::warn);
			m_logger->flush_on(spdlog::level::warn);
		} else {
			m_logger->set_level(spdlog::level::debug);
			m_logger->flush_on(spdlog::level::debug);
		}
	}

	void log::logv(const std::string &level,const char *file, int line, const char *fmt...){
		//组装字符串
		char *p = m_logBuf;
		char *limit = m_logBuf + MAX_LOG_RECORD_LEN;
		try {
			va_list args;
			va_start(args, fmt);
			p += vsnprintf(p, limit-p, fmt, args);
			va_end(args);
		} catch (...) {
			return;
		}
		p += snprintf(p, limit-p, " (%s:%d)",file, line);

		p = std::min(p, limit - 2);
		while (*--p == '\n') { }
		*++p = '\0';

		if (level == "fatal") {
			m_logger->critical("{}", m_logBuf);
		} else if (level == "error") {
			m_logger->error("{}", m_logBuf);
		} else if (level == "warn") {
			m_logger->warn("{}", m_logBuf);
		} else {
			m_logger->debug("{}", m_logBuf);
		}
	}

	int log::getUnit(std::string unit) {
		if (unit == "KB") {
			return 1 << (1*10);
		} else if (unit == "MB") {
			return 1 << (2*10);
		} else if (unit == "GB") {
			return 1 << (3*10);
		} else {
			return 0;
		}
	}
}

