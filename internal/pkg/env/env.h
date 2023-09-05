#pragma once

#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>
#include <fstream>
#include <streambuf>
#include <memory>

#include "internal/pkg/config/envconf.h"

namespace xbrother {

	class EnvVar {
		public:
			EnvVar() {}

			~EnvVar() {}

			static EnvVar * GetInstance() { return g_pEnvVar; }

			void Init(const std::string &envFile);

			std::shared_ptr<EnvConf> GetEnvCfg() { return envCfg; }

			//获取环境变量替换字符串
			std::string GetEnvString(const std::string &str) {
				for (auto & var : GetEnvCfg()->vars) {
					if( var.name == str)
						return var.value;
				}
				return "";
			}

			template<typename T> void CombineConf(
					const std::string &conffile,
					const std::string &defaultConf,
					std::shared_ptr<T> &cfg) {
				cfg = std::make_shared<T>();

				//检查服务配置文件是否存在
				struct stat statBuf;
				if (stat(conffile.c_str(), &statBuf) != 0
						|| statBuf.st_size == 0) {
					//服务配置文件不存在或莫名为空，则采用默认配置，同时回写文件
					xpack::json::decode(envCfg->ReplaceString(defaultConf), *cfg);
					std::ofstream out(conffile.c_str());
					out << defaultConf;
					out.close();
				} else {
					//服务配置文件存在且不为空，则解析之
					std::ifstream in(conffile.c_str());
					std::string str((std::istreambuf_iterator<char>(in)),
							std::istreambuf_iterator<char>());
					xpack::json::decode(envCfg->ReplaceString(str), *cfg);
				}
			}

		private:
			static EnvVar * g_pEnvVar;			//单例
			std::shared_ptr<EnvConf> envCfg;	//环境配置
	};

} // namespace xbrother

