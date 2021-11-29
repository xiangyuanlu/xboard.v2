#include <unordered_map>
#include <string>
#include <signal.h>
#include <memory>

#include "third_party/glog/logging.h"
#include "third_party/cmdline/cmdline.h"

#include "pkg/util/log/log.h"
#include "internal/pkg/config/config.h"

#include "version.h"
#include "internal/appmgr/app_manager.h"

using namespace xbrother;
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

	p.add<std::string>("cfg", 'f', "config file path", false, "board_manager.json");
	p.add("version", 'v', "show version");
	p.parse_check(argc, argv);
	if (p.exist("version")) {
		std::cout << xbrother::xboard::kVersion << std::endl;
		return 0;
	}
	auto cfg = std::make_shared<xbrother::util::Config>();
	cfg->Init(p.get<std::string>("cfg"));
	//初始化日志
	initLog(*cfg);
	google::InitGoogleLogging(argv[0]);

	Warnf("xboard start");
	//App 初始化
	kAppMgr = std::make_shared<xbrother::xboard::AppManager>();
	if (!kAppMgr->Init(cfg)) {
		return 0;
	}
	//注册 信号 ，通过kill -15 结束程序
	signal(SIGTERM, [](int sig) {
			Warnf("signal stopped");
			kAppMgr->Stop();
			Warnf("xboard stopped");
			});
	//App 启动
	kAppMgr->Start();

	Warnf("xboard end");

	return 0;
}

