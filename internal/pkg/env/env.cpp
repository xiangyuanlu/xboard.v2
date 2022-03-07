#include "internal/pkg/env/env.h"

#include "configs/config_json.h"

namespace xbrother {

	EnvVar * EnvVar::g_pEnvVar = new EnvVar;

	void EnvVar::Init(const std::string &envFile) {
		envCfg = std::make_shared<EnvConf>();

		//检查环境配置文件是否存在
		struct stat statBuf;
		if (stat(envFile.c_str(), &statBuf) != 0
				|| statBuf.st_size == 0) {
			//环境配置文件不存在或莫名为空，则采用默认配置，同时回写文件
			xpack::json::decode(env_json, *envCfg);
			std::ofstream out(envFile.c_str());
			out << env_json;
			out.close();
		} else {
			//环境配置文件存在且不为空，则解析之
			xpack::json::decode_file(envFile, *envCfg);
		}

		//获取持久化队列文件名及其默认配置
		std::string queueFile, queueConf;
		for (auto & var : envCfg->vars) {
			if (var.name == "@QUEUEFILE@") {
				queueFile = var.value;
			}
			if (var.name == "@QUEUECONF@") {
				queueConf = var.value;
			}
		}

		//检查持久化队列配置文件是否存在
		memset(&statBuf, 0, sizeof(statBuf));
		if (stat(queueFile.c_str(), &statBuf) != 0
				|| statBuf.st_size == 0) {
			//持久化队列配置文件不存在或莫名为空，回写文件
			std::ofstream out(queueFile.c_str());
			out << queueConf;
			out.close();
		}
	}

} // namespace xbrother

