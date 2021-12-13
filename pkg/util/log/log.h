#pragma once

#include <string>
#include <memory>

#include "third_party/spdlog/include/spdlog/spdlog.h"

//运行日志（默认），兼容旧的调用方式
#define Debugf(...) xbrother::log::getLog().logv("run","debug",__FILE__, __LINE__, __VA_ARGS__)

#define Infof(...) xbrother::log::getLog().logv("run","info",__FILE__, __LINE__, __VA_ARGS__)

#define Warnf(...) xbrother::log::getLog().logv("run","warn",__FILE__, __LINE__, __VA_ARGS__)

#define Errorf(...) xbrother::log::getLog().logv("run","error",__FILE__, __LINE__, __VA_ARGS__)

#define Fatalf(...) xbrother::log::getLog().logv("run","fatal",__FILE__, __LINE__, __VA_ARGS__)

//调试日志，兼容旧的调用方式
#define OpDebugf(...) xbrother::log::getLog().logv("debug","debug",__FILE__, __LINE__, __VA_ARGS__)

#define OpInfof(...) xbrother::log::getLog().logv("debug","info",__FILE__, __LINE__, __VA_ARGS__)

#define OpWarnf(...) xbrother::log::getLog().logv("debug","warn",__FILE__, __LINE__, __VA_ARGS__)

#define OpErrorf(...) xbrother::log::getLog().logv("debug","error",__FILE__, __LINE__, __VA_ARGS__)

#define OpFatalf(...) xbrother::log::getLog().logv("debug","fatal",__FILE__, __LINE__, __VA_ARGS__)


//运行日志（默认），新的spdlog调用方式
#define Debug(...) SPDLOG_LOGGER_CALL(xbrother::log::getLog().getLogger4Run().get(), spdlog::level::debug, __VA_ARGS__)

#define Info(...) SPDLOG_LOGGER_CALL(xbrother::log::getLog().getLogger4Run().get(), spdlog::level::info, __VA_ARGS__)

#define Warn(...) SPDLOG_LOGGER_CALL(xbrother::log::getLog().getLogger4Run().get(), spdlog::level::warn, __VA_ARGS__)

#define Error(...) SPDLOG_LOGGER_CALL(xbrother::log::getLog().getLogger4Run().get(), spdlog::level::err, __VA_ARGS__)

#define Fatal(...) SPDLOG_LOGGER_CALL(xbrother::log::getLog().getLogger4Run().get(), spdlog::level::critical, __VA_ARGS__)

//调试日志，新的spdlog调用方式
#define OpDebug(...) SPDLOG_LOGGER_CALL(xbrother::log::getLog().getLogger4Debug().get(), spdlog::level::debug, __VA_ARGS__)

#define OpInfo(...) SPDLOG_LOGGER_CALL(xbrother::log::getLog().getLogger4Debug().get(), spdlog::level::info, __VA_ARGS__)

#define OpWarn(...) SPDLOG_LOGGER_CALL(xbrother::log::getLog().getLogger4Debug().get(), spdlog::level::warn, __VA_ARGS__)

#define OpError(...) SPDLOG_LOGGER_CALL(xbrother::log::getLog().getLogger4Debug().get(), spdlog::level::err, __VA_ARGS__)

#define OpFatal(...) SPDLOG_LOGGER_CALL(xbrother::log::getLog().getLogger4Debug().get(), spdlog::level::critical, __VA_ARGS__)


#define MAX_LOG_RECORD_LEN    2048

namespace xbrother
{
	class log
	{
		public:
			log() {}
			~log() {spdlog::drop_all();}
			log(const log &) = delete;
			log &operator=(const log &) = delete;

		public:
			//设置日志级别
			void setLogLevel(const char *level){ m_level = level;}

			//初始化日志
			void installLog(const std::string &dir, const std::string &run, const std::string &debug, int count, int size, const std::string &unit, const std::string &level, const std::string &moduleName);

			//单例
			static log& getLog();

			//打印日志
			void logv(const std::string &type, const std::string &level,const char *file, int line, const char *fmt...);

			//返回日志器
			std::shared_ptr<spdlog::logger> getLogger4Run() {return m_logger4Run;};
			std::shared_ptr<spdlog::logger> getLogger4Debug() {return m_logger4Debug;};

		private:
			std::string m_dir;								//日志目录
			std::string m_runFile;							//运行日志
			std::string m_debugFile;						//调试日志
			int m_count;									//日志个数
			int m_size;										//日志大小
			std::string m_level;							//日志级别,fatal/error/warn/debug/info
			std::string m_moduleName;						//模块名
			std::shared_ptr<spdlog::logger> m_logger4Run;	//spdlog运行日志
			std::shared_ptr<spdlog::logger> m_logger4Debug;	//spdlog调试日志
			char m_logBuf[MAX_LOG_RECORD_LEN];

			//返回日志大小单位，支持KB、MB、GB
			int getUnit(std::string);
	};

} // namespace xboard
