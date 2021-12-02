#include <string>
#include "third_party/cmdline/cmdline.h"
#include "pkg/util/log/log.h"

int main(int argc, char *argv[]) {
	//创建一个命令行解析器
	cmdline::parser p;

	//p.add()添加指定类型的输入参数
	//第一个参数：长名称
	//第二个参数：短名称（'\0'表示没有短名称）
	//第三个参数：参数描述
	//第四个参数：bool值，表示该参数是否必须存在（可选，默认值是false）
	//第五个参数：参数的默认值（可选，当第四个参数为false时该参数有效）
	//第六个参数：对参数添加额外的限制，比如cmdline::range(1, 65535)、cmdline::oneof<string>("tcp", "udp", "comm")
	p.add<std::string>("dir", 'd', "log file directory", false, "log");
	p.add<std::string>("runlog", 'r', "running log file name", false, "run.log");
	p.add<std::string>("debuglog", 'f', "debugging log file name", false, "debug.log");
	p.add<int>("count", 'c', "log file count", false, 3, cmdline::range(1,10));
	p.add<int>("size", 's', "log file size", false, 1, cmdline::range(1,1024));
	p.add<std::string>("unit", 'u', "log file size unit", false, "KB", cmdline::oneof<std::string>("KB","MB","GB","TB"));
	p.add<std::string>("level", 'l', "log level", false, "debug", cmdline::oneof<std::string>("info","debug","warn","error","fatal"));

	//运行解析器
	//只有当所有参数都有效时才会返回
	//如果有无效参数，解析器会输出错误信息，然后退出程序
	//如果有'--help'或'-h'帮助标识，解析器输出帮助信息，然后退出程序
	p.parse_check(argc, argv);

	//获取输入的参数值
	std::string dir = p.get<std::string>("dir");
	std::string runlog = p.get<std::string>("runlog");
	std::string debuglog = p.get<std::string>("debuglog");
	int count = p.get<int>("count");
	int size = p.get<int>("size");
	std::string unit = p.get<std::string>("unit");
	std::string level = p.get<std::string>("level");

	//注册启动日志
	xbrother::log::getLog().installLog(dir,runlog,debuglog,count,size,unit,level,"example");

	//写日志
	for(int i=0; i<10240; i++) {
		//运行日志
		Infof("info old %d", i);
		Debugf("debug old %d", i);
		Warnf("warn old %d", i);
		Errorf("error old %d", i);
		Fatalf("fatal old %d", i);

		Info("info new {}", i);
		Debug("debug new {:08d}", i);
		Warn("warn new {0:d} {0:x} {0:o} {0:b}", i);
		Error("error new {1} {0}", i, i+1);
		Fatal("fatal new {:<30}", i);

		//调试日志
		OpInfof("info old %d", i);
		OpDebugf("debug old %d", i);
		OpWarnf("warn old %d", i);
		OpErrorf("error old %d", i);
		OpFatalf("fatal old %d", i);

		OpInfo("info new {}", i);
		OpDebug("debug new {:08d}", i);
		OpWarn("warn new {0:d} {0:x} {0:o} {0:b}", i);
		OpError("error new {1} {0}", i, i+1);
		OpFatal("fatal new {:<30}", i);
	}

	return 0;
}

