#include <thread>
#include <chrono>
#include <unordered_map>
#include <string>
#include <signal.h>
#include <functional>
#include <ostream>
#include <memory>

#include "glog/logging.h"
#include "cmdline/cmdline.h"

#include "lib/log/log.h"
#include "lib/util/config.h"

#include "version.h"
#include "xboard/app/app_manager.h"

using namespace xbrother;

const string AppName = "collect";
std::shared_ptr<xbrother::xboard::AppManager> kAppMgr;

void initLog(const xbrother::util::Config &cfg) {
	std::unordered_map<std::string, std::string> params;
	std::string log_path("/tmp");
	xbrother::log::logLevel level = xbrother::log::logLevel::WARNING;
	bool b_console = false;
	int log_size = 2;
	int file_count = 5;
	int flush_ttl = 10;

	cfg.GetModule("logger", params);

	if (params.find("dir") != params.end()) {
		log_path = params.at("dir");
	}
	if (params.find("level") != params.end()) {
		int i = atoi(params.at("level").c_str());
		if (i >= 0 && i <= 4)
			level = (xbrother::log::logLevel) i;
	}
	if (params.find("stderr") != params.end()) {
		if (params.at("stderr") == "true")
			b_console = true;
	}
	if (params.find("size") != params.end()) {
		log_size = atoi(params.at("size").c_str());
		if (log_size <= 0)
			log_size = 1;
	}
	if (params.find("count") != params.end()) {
		file_count = atoi(params.at("count").c_str());
		if (file_count < 1)
			file_count = 2;
	}
	if (params.find("ttl") != params.end()) {
		flush_ttl = atoi(params.at("ttl").c_str());
		if (flush_ttl < 1)
			flush_ttl = 5;
	}

	log::getLog().installLog(log_path, level, b_console, log_size, file_count, flush_ttl);
	Infof("log init");
}

int main(int argc, char *argv[]) {
	cmdline::parser p;

	p.add<std::string>("cfg", 'f', "config file path", false, AppName+".json");
	p.parse_check(argc, argv);

	auto cfg = std::make_shared<xbrother::util::Config>();
	cfg->Init(p.get<std::string>("cfg"));

	//初始化日志
	initLog(*cfg);
	google::InitGoogleLogging(argv[0]);

	//App初始化
	Warnf(AppName+" start");
	kApp = std::make_shared<xbrother::xboard::CollectApp>();
	if (!kApp->Init(cfg, kAppMgr)) {
		return 0;
	}

	//注册信号，通过kill -15结束程序
	signal(SIGTERM, [](int sig) {
			Warnf("signal stopped");
			kAppMgr->Stop();
			Warnf(AppName+" stopped");
			});

	//App启动
	kApp->Start();
	Warnf(AppName+" end");

	return 0;
}

