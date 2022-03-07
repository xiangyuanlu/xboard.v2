#pragma once

#include <string>

#include "third_party/xpack/json.h"

#include "pkg/util/strings/x_replace.h"

namespace xbrother {

	//一个环境变量配置
	struct VarConf {
		std::string name;				//环境变量名
		std::string value;				//环境变量值

		XPACK(O(name,value));
	};

	//环境配置文件，对应env.json
	struct EnvConf {
		//按照环境变量替换字符串
		std::string ReplaceString(const std::string &str) {
			std::string res = str;
			for (auto & var : vars) {
				res = util::ReplaceAll(res, var.name, var.value);
			}
			return res;
		}

		std::vector<VarConf> vars;		//环境变量列表

		XPACK(O(vars));
	};

} // namespace xbrother
