#pragma once

#include <string>

#include "third_party/xpack/json.h"

namespace xbrother {

	//日志配置
	struct LoggerConf {
		std::string dir;				//日志目录
		std::string run;				//运行日志
		std::string debug;				//调试日志
                std::string error;
                int count;         //日志文件数量
                int size;          //日志文件大小
                std::string unit;  //日志文件大小单位
                std::string level;				//日志级别
		int flushInterval;				//日志刷新间隔

                XPACK(O(dir, run, debug, error, count, size, unit, level,
                        flushInterval));
        };

        // APP管理器配置
        struct AppMgrConf {
		std::string apps;				//APP插件配置文件
		std::string plugin_path;		//APP插件路径

		XPACK(O(apps,plugin_path));
	};

	//xboard配置文件，对应xboard.json
	struct XBoardConf {
		LoggerConf logger;				//日志配置
		AppMgrConf app_manager;			//APP管理器配置

		XPACK(O(logger,app_manager));
	};
        struct XWebConf {
          LoggerConf logger;       //日志配置
          AppMgrConf app_manager;  // APP管理器配置

          XPACK(O(logger, app_manager));
        };
} // namespace xbrother
