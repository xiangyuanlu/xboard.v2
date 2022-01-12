#include <string>
#include <signal.h>
#include <memory>
#include <unistd.h>

#include "version.h"

#include "internal/pkg/config/xboardconf.h"
#include "internal/appmgr/app_manager.h"

#include "pkg/util/log/log.h"

#include "third_party/cmdline/cmdline.h"

std::shared_ptr<xbrother::xboard::AppManager> kAppMgr;

int main(int argc, char *argv[]) {
	//命令行参数，支持配置文件和版本号
	cmdline::parser p;
	p.add<std::string>("cfg", 'f', "config file path", false, "xboard.json");
	p.add("version", 'v', "show version");
	p.parse_check(argc, argv);
	if (p.exist("version")) {
		std::cout << xbrother::xboard::kVersion << std::endl;
		return 0;
	}

	//检查服务配置文件是否存在
	std::string conffile = p.get<std::string>("cfg");
	if (access(conffile.c_str(), F_OK) != 0) {
		std::cout << conffile << " is not exist" << std::endl;
		return -1;
	}

	//解析服务配置文件
	auto cfg = std::make_shared<xbrother::XBoardConf>();
	xpack::json::decode_file(conffile, *cfg);

	//初始化日志
	xbrother::log::getLog().installLog(cfg->logger.dir, cfg->logger.run, cfg->logger.debug,
			cfg->logger.count, cfg->logger.size, cfg->logger.unit, cfg->logger.level, xbrother::xboard::kName);

	//守护进程
	//if (daemon(1, 0)) {
	//	Error("daemon failed:{}", strerror(errno));
	//	return -1;
	//}

	//App初始化
	kAppMgr = std::make_shared<xbrother::xboard::AppManager>();
	if (!kAppMgr->Init(cfg)) {
		Error("AppManager init failed");
		return -1;
	} else {
		Info("AppManager init success");
	}

	//注册信号，通过kill -15结束程序
	signal(SIGTERM, [](int sig) {
		Warn("receive SIGTERM to stop");
		if (!kAppMgr->Stop()) {
			Error("AppManager stop failed");
		}
		Warn("{} stopped", xbrother::xboard::kName);
	});

	//App启动
	Info("{} start", xbrother::xboard::kName);
	if (!kAppMgr->Start()) {
		Error("AppManager start failed");
		return -1;
	}

	Warn("{} end", xbrother::xboard::kName);

	return 0;
}

