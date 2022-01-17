#include <stdarg.h>

#include "pkg/util/log/log.h"
#include "third_party/spdlog/include/spdlog/sinks/rotating_file_sink.h"

namespace xbrother{

	log::log() : m_count(0), m_size(0) {
		m_logBuf[0] = 0;
	}

	log::~log() {
		if (m_logger4Run) m_logger4Run->flush();
		if (m_logger4Debug) m_logger4Debug->flush();
	}

	log& log::getLog(){
		static log glog;
		return glog;
	}

	void log::installLog(const std::string &dir, const std::string &run, const std::string &debug, int count, int size, const std::string &unit, const std::string &level, const std::string &moduleName) {
		m_dir = dir;
		m_runFile = run;
		m_debugFile = debug;
		m_count = count;
		m_size = size * getUnit(unit);
		m_level = level;
		m_moduleName = moduleName;

		//设置日志滚动
		m_logger4Run = spdlog::rotating_logger_mt(moduleName+"Run", m_dir+"/"+m_runFile, m_size, m_count);
		m_logger4Debug = spdlog::rotating_logger_mt(moduleName+"Debug", m_dir+"/"+m_debugFile, m_size, m_count);

		//设置日志样式：时间、日志级别、线程ID、文件名和行号
		m_logger4Run->set_pattern("[%Y%m%d %H:%M:%S.%f] [%L] [%t] [%@] %v");
		m_logger4Debug->set_pattern("[%Y%m%d %H:%M:%S.%f] [%L] [%t] [%@] %v");

		//设置日志级别
		if (m_level == "fatal") {
			m_logger4Run->set_level(spdlog::level::critical);
			m_logger4Debug->set_level(spdlog::level::critical);
		} else if (m_level == "error") {
			m_logger4Run->set_level(spdlog::level::err);
			m_logger4Debug->set_level(spdlog::level::err);
		} else if (m_level == "warn") {
			m_logger4Run->set_level(spdlog::level::warn);
			m_logger4Debug->set_level(spdlog::level::warn);
		} else if (m_level == "debug") {
			m_logger4Run->set_level(spdlog::level::debug);
			m_logger4Debug->set_level(spdlog::level::debug);
		} else {
			m_logger4Run->set_level(spdlog::level::info);
			m_logger4Debug->set_level(spdlog::level::info);
		}
	}

	void log::logv(const std::string &type, const std::string &level,const char *file, int line, const char *fmt...){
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
		} else { //debug
			if (level == "fatal") {
				m_logger4Debug->critical("{}", m_logBuf);
			} else if (level == "error") {
				m_logger4Debug->error("{}", m_logBuf);
			} else if (level == "warn") {
				m_logger4Debug->warn("{}", m_logBuf);
			} else if (level == "debug") {
				m_logger4Debug->debug("{}", m_logBuf);
			} else {
				m_logger4Debug->info("{}", m_logBuf);
			}
		}
	}

	int log::getUnit(const std::string &unit) {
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

} // namespace xbrother

