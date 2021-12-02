#include <unordered_map>
#include <string>
#include <signal.h>
#include <memory>

#include "third_party/cmdline/cmdline.h"

#include "pkg/util/log/log.h"
#include "internal/pkg/config/config.h"

#include "version.h"
#include "internal/appmgr/app_manager.h"

using namespace xbrother;
std::shared_ptr<xbrother::xboard::AppManager> kAppMgr;

void initLog(const xbrother::util::Config &cfg) {
	std::unordered_map<std::string, std::string> params;
	cfg.GetModule("logger", params);

	//日志初始化参数
	std::string log_path("/opt/log");
	std::string run_file("run.log");
	std::string debug_file("debug.log");
	int file_count = 3;
	int log_size = 5;
	std::string log_unit("MB");
	std::string level("info");

	//日志目录
	if (params.find("dir") != params.end()) {
		log_path = params.at("dir");
	}

	//日志文件
	if (params.find("file") != params.end()) {
		log_file = params.at("file");
	}

	//日志文件数量
	if (params.find("count") != params.end()) {
		file_count = atoi(params.at("count").c_str());
		if (file_count < 1)
			file_count = 2;
	}

	//日志文件大小
	if (params.find("size") != params.end()) {
		log_size = atoi(params.at("size").c_str());
		if (log_size <= 0)
			log_size = 1;
	}

	//日志文件大小的单位
	if (params.find("unit") != params.end()) {
		log_unit = params.at("unit");
	}

	//日志级别
	if (params.find("level") != params.end()) {
		level = params.at("level");
	}

	log::getLog().installLog(log_path, run_file, debug_file, file_count, log_size, log_unit, level, "xboard");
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

