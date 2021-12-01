#pragma once

#include <string>
#include <memory>

#include "third_party/spdlog/include/spdlog/spdlog.h"

//兼容旧的调用方式
#define Debugf(...)                            \
	do                                         \
{                                          \
	xbrother::log::getLog().logv("debug",__FILE__, __LINE__, __VA_ARGS__); \
} while (0)

#define Infof(...)                             \
	do                                         \
{                                          \
	xbrother::log::getLog().logv("info",__FILE__, __LINE__, __VA_ARGS__); \
} while (0)

#define Warnf(...)                             \
	do                                         \
{                                          \
	xbrother::log::getLog().logv("warn",__FILE__, __LINE__, __VA_ARGS__); \
} while (0)

#define Errorf(...)                            \
	do                                         \
{                                          \
	xbrother::log::getLog().logv("error",__FILE__, __LINE__, __VA_ARGS__); \
} while (0)

#define Fatalf(...)                            \
	do                                         \
{                                          \
	xbrother::log::getLog().logv("fatal",__FILE__, __LINE__, __VA_ARGS__); \
} while (0)



//新的spdlog调用方式
#define Debug(...)                            \
	do                                         \
{                                          \
	SPDLOG_LOGGER_CALL(xbrother::log::getLog().getLogger().get(), spdlog::level::debug, __VA_ARGS__); \
} while (0)

#define Info(...)                             \
	do                                         \
{                                          \
	SPDLOG_LOGGER_CALL(xbrother::log::getLog().getLogger().get(), spdlog::level::info, __VA_ARGS__); \
} while (0)

#define Warn(...)                             \
	do                                         \
{                                          \
	SPDLOG_LOGGER_CALL(xbrother::log::getLog().getLogger().get(), spdlog::level::warn, __VA_ARGS__); \
} while (0)

#define Error(...)                            \
	do                                         \
{                                          \
	SPDLOG_LOGGER_CALL(xbrother::log::getLog().getLogger().get(), spdlog::level::err, __VA_ARGS__); \
} while (0)

#define Fatal(...)                            \
	do                                         \
{                                          \
	SPDLOG_LOGGER_CALL(xbrother::log::getLog().getLogger().get(), spdlog::level::critical, __VA_ARGS__); \
} while (0)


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
			void installLog(const std::string &dir, const std::string &file, int count, int size, const std::string &unit, const std::string &level, const std::string &moduleName);

			//单例
			static log& getLog();

			//打印日志
			void logv(const std::string &level,const char *file, int line, const char *fmt...);

			std::shared_ptr<spdlog::logger> getLogger() {return m_logger;};

		private:
			std::string m_dir;							//日志目录
			std::string m_file;							//日志文件
			int m_count;								//日志个数
			int m_size;									//日志大小
			std::string m_level;						//日志级别,fatal/error/warn/debug/info
			std::string m_moduleName;					//模块名
			std::shared_ptr<spdlog::logger> m_logger;	//spdlog日志
			char m_logBuf[MAX_LOG_RECORD_LEN];

			//返回日志大小单位，支持KB、MB、GB
			int getUnit(std::string);
	};

} // namespace xboard
