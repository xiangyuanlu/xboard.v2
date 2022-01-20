#pragma once

#include <memory>
#include <string>

#ifdef CAKE_INCLUDE_BOARD_INFO
#include "spdlog/spdlog.h"
#else
#include "third_party/spdlog/include/spdlog/spdlog.h"
#endif

//运行日志（默认），兼容旧的调用方式
#define Debugf(...)                                                                    \
	do                                                                                 \
	{                                                                                  \
		xbrother::log::getLog().logv("run", "debug", __FILE__, __LINE__, __VA_ARGS__); \
	} while (0)

#define Infof(...)                                                                    \
	do                                                                                \
	{                                                                                 \
		xbrother::log::getLog().logv("run", "info", __FILE__, __LINE__, __VA_ARGS__); \
	} while (0)

#define Warnf(...)                                                                    \
	do                                                                                \
	{                                                                                 \
		xbrother::log::getLog().logv("run", "warn", __FILE__, __LINE__, __VA_ARGS__); \
	} while (0)

#define Errorf(...)                                                                    \
	do                                                                                 \
	{                                                                                  \
		xbrother::log::getLog().logv("run", "error", __FILE__, __LINE__, __VA_ARGS__); \
	} while (0)

#define Fatalf(...)                                                                    \
	do                                                                                 \
	{                                                                                  \
		xbrother::log::getLog().logv("run", "fatal", __FILE__, __LINE__, __VA_ARGS__); \
	} while (0)

//调试日志，兼容旧的调用方式
#define OpDebugf(...)                                                                    \
	do                                                                                   \
	{                                                                                    \
		xbrother::log::getLog().logv("debug", "debug", __FILE__, __LINE__, __VA_ARGS__); \
	} while (0)

#define OpInfof(...)                                                                    \
	do                                                                                  \
	{                                                                                   \
		xbrother::log::getLog().logv("debug", "info", __FILE__, __LINE__, __VA_ARGS__); \
	} while (0)

#define OpWarnf(...)                                                                    \
	do                                                                                  \
	{                                                                                   \
		xbrother::log::getLog().logv("debug", "warn", __FILE__, __LINE__, __VA_ARGS__); \
	} while (0)

#define OpErrorf(...)                                                                    \
	do                                                                                   \
	{                                                                                    \
		xbrother::log::getLog().logv("debug", "error", __FILE__, __LINE__, __VA_ARGS__); \
	} while (0)

#define OpFatalf(...)                                                                    \
	do                                                                                   \
	{                                                                                    \
		xbrother::log::getLog().logv("debug", "fatal", __FILE__, __LINE__, __VA_ARGS__); \
	} while (0)

//运行日志（默认），新的spdlog调用方式
#define Debug(...)                                                                                            \
	do                                                                                                        \
	{                                                                                                         \
		SPDLOG_LOGGER_CALL(xbrother::log::getLog().getLogger4Run().get(), spdlog::level::debug, __VA_ARGS__); \
	} while (0)

#define Info(...)                                                                                            \
	do                                                                                                       \
	{                                                                                                        \
		SPDLOG_LOGGER_CALL(xbrother::log::getLog().getLogger4Run().get(), spdlog::level::info, __VA_ARGS__); \
	} while (0)

#define Warn(...)                                                                                            \
	do                                                                                                       \
	{                                                                                                        \
		SPDLOG_LOGGER_CALL(xbrother::log::getLog().getLogger4Run().get(), spdlog::level::warn, __VA_ARGS__); \
	} while (0)

#define Error(...)                                                                                          \
	do                                                                                                      \
	{                                                                                                       \
		SPDLOG_LOGGER_CALL(xbrother::log::getLog().getLogger4Run().get(), spdlog::level::err, __VA_ARGS__); \
	} while (0)

#define Fatal(...)                                                                                               \
	do                                                                                                           \
	{                                                                                                            \
		SPDLOG_LOGGER_CALL(xbrother::log::getLog().getLogger4Run().get(), spdlog::level::critical, __VA_ARGS__); \
	} while (0)

//调试日志，新的spdlog调用方式
#define OpDebug(...)                                                                                            \
	do                                                                                                          \
	{                                                                                                           \
		SPDLOG_LOGGER_CALL(xbrother::log::getLog().getLogger4Debug().get(), spdlog::level::debug, __VA_ARGS__); \
	} while (0)

#define OpInfo(...)                                                                                            \
	do                                                                                                         \
	{                                                                                                          \
		SPDLOG_LOGGER_CALL(xbrother::log::getLog().getLogger4Debug().get(), spdlog::level::info, __VA_ARGS__); \
	} while (0)

#define OpWarn(...)                                                                                            \
	do                                                                                                         \
	{                                                                                                          \
		SPDLOG_LOGGER_CALL(xbrother::log::getLog().getLogger4Debug().get(), spdlog::level::warn, __VA_ARGS__); \
	} while (0)

#define OpError(...)                                                                                          \
	do                                                                                                        \
	{                                                                                                         \
		SPDLOG_LOGGER_CALL(xbrother::log::getLog().getLogger4Debug().get(), spdlog::level::err, __VA_ARGS__); \
	} while (0)

#define OpFatal(...)                                                                                               \
	do                                                                                                             \
	{                                                                                                              \
		SPDLOG_LOGGER_CALL(xbrother::log::getLog().getLogger4Debug().get(), spdlog::level::critical, __VA_ARGS__); \
	} while (0)

#define MAX_LOG_RECORD_LEN 2048

namespace xbrother
{
	class log
	{
	public:
		log();
		~log();
		log(const log &) = delete;
		log &operator=(const log &) = delete;

	public:
		//设置日志级别
		void setLogLevel(const std::string &level);

		//初始化日志
		void installLog(const std::string &dir, const std::string &run, const std::string &debug, int count, int size, const std::string &unit, const std::string &level, int flushInterval, const std::string &moduleName);

		//单例
		static log &getLog();

		//打印日志
		void logv(const std::string &type, const std::string &level, const char *file, int line, const char *fmt...);

		//返回日志器
		std::shared_ptr<spdlog::logger> getLogger4Run() { return m_logger4Run; }
		std::shared_ptr<spdlog::logger> getLogger4Debug() { return m_logger4Debug; }

	private:
		std::shared_ptr<spdlog::logger> m_logger4Run;	// spdlog运行日志
		std::shared_ptr<spdlog::logger> m_logger4Debug; // spdlog调试日志
		char m_logBuf[MAX_LOG_RECORD_LEN];

		//返回日志大小单位，支持KB、MB、GB
		int getUnit(const std::string &);
	};

} // namespace xbrother
