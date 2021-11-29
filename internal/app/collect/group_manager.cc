#include "group_manager.h"

#include "Poco/JSON/Parser.h"
#include "Poco/FileStream.h"

#include "lib/log/log.h"
#include "lib/util/x_split.h"

namespace xbrother {
	namespace xboard {

		GroupManager::GroupManager() {

		}

		GroupManager::~GroupManager() {

		}

		bool GroupManager::Init(const std::string &filePath) {
			Poco::JSON::Parser parser;
			try {
				Poco::FileInputStream f(filePath);
				parser.parse(f);
				if (parser.result().type() != typeid(Poco::JSON::Object::Ptr))
					return false;
				Poco::JSON::Object::Ptr obj = parser.result().extract<Poco::JSON::Object::Ptr>();
				if (obj->size() == 0) {
					return false;
				}
				Poco::JSON::Array::Ptr groups = obj->getArray("groups");
				Poco::JSON::Array::Ptr dialogs;
				for (auto i = groups->begin(); i != groups->end(); i++) {
					auto item = i->extract<Poco::JSON::Object::Ptr>();
					if (item->get("id").isEmpty() || item->get("id").toString().compare("transfer") != 0) {
						continue;
					}
					dialogs = item->getArray("dialogs");
					break;
				}
				if (dialogs->size() == 0) {
					return false;
				}
				for (auto i = dialogs->begin(); i != dialogs->end(); i++) {
					auto item = i->extract<Poco::JSON::Object::Ptr>();
					Poco::DynamicStruct dialog = *item;
					if (!dialog["params"].isArray()) {
						continue;
					}
					std::shared_ptr<RuleInfo> newRule = std::make_shared<RuleInfo>();
					newRule->mode = 1;
					for (size_t j = 0; j < dialog["params"].size(); j++) {
						if (dialog["params"][j]["key"] != "collect_mode") {
							continue;
						}
						if (dialog["params"][j]["value"] == "并行") {
							newRule->mode = 2;
						}
						break;
					}
					if (1 == newRule->mode) {
						if (dialog["group"].isEmpty()) {
							continue;
						}
						xbrother::util::SplitString(dialog["group"].toString(), ',', false, newRule->keys);
					}
					rules_[dialog["id"]] = newRule;
				}
			} catch (...) {
				return false;
			}
			return true;
		}

		//GetGroupID 获取分组编号
		//transferParam: 通信参数，格式"transfer=TcpTransfer;ip=127.0.0.1;port=21001;timeout=5"
		bool GroupManager::GetGroupID(const std::string &transferParam, const std::string &resourceID, std::string &groupID) {
			std::unordered_map<std::string, std::string> kv;
			xbrother::util::SplitStringToMap(transferParam, ';', '=', kv);

			if (kv.find("transfer") == kv.end()) {
				groupID = resourceID;
				return true;
			}
			auto curr_rule = this->rules_.find(kv["transfer"]);
			if (curr_rule == this->rules_.end()) {
				groupID = resourceID;
				return true;
			}
			if (curr_rule->second->mode == 2) {
				groupID = resourceID;
				return true;
			}

			for (auto i = curr_rule->second->keys.begin(); i != curr_rule->second->keys.end(); i++) {
				if (kv.find(*i) != kv.end()) {
					groupID.append(kv[*i]);
					groupID.append(":");
				}
			}

			if (groupID.empty()) {
				groupID = resourceID;
			}

			return true;
		}

	} // namespace xboard
} // namespace xbrothe
