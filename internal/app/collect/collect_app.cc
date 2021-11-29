//
// Created by zhangyongchang on 2019/8/13.
//

#include "collect_app.h"

#include <unordered_map>
#include <thread>
#include <time.h>

#include "Poco/JSON/Parser.h"
#include "Poco/Dynamic/Struct.h"

#include "lib/log/log.h"
#include "publisher/push_helper.h"
#include "parser/parser_func_manage.h"
#include "template/loadManage.h"
#include "protocol/protocol.h"
#include "resource/resource_helper.h"
#include "lib/http_client/http_client.h"
#include "actions/action.h"
#include "transfer/transfer.h"
#include "lib/version.h"
#include "lib/util/x_split.h"
#include "lib/types/error_code.h"

namespace xbrother {
	namespace xboard {

		CollectApp::CollectApp() :
			context_(nullptr),
			count_(0),
			v3_(false),
			max_debug_count_(2) {

			}

		CollectApp::~CollectApp() {
			Stop();
		}

		bool CollectApp::Init(const std::shared_ptr<IAppContext> &context) {
			std::unordered_map<std::string, std::string> params;
			std::string str;
			xbrother::util::Config cfg;

			context_ = context;
			//读取APP配置
			context->GetConfig("collect", params);
			if (params.find("conf") == params.end()) {
				Errorf("collect app config file path unknown");
				return false;
			}
			cfg.Init(params["conf"]);

			params.clear();
			cfg.GetModule("auth", params);
			while (!checkAuth(params)) {
				std::this_thread::sleep_for(std::chrono::seconds(10));
			}

			params.clear();
			cfg.GetModule("common", params);
			if (params.find("product") != params.end() && params.find("version") != params.end()) {
				v3_ = (params["version"] == "v3");
			}

			params.clear();
			cfg.GetModule("publisher", params);
			if (params["url"] != "callback") {
				xbrother::pub::pushHelper::getPushlish().initInstance(params);
				Infof("publisher init");
			}
			int interval = stoi(params.at("interval"));
			if (interval >= 0) {
				Globalconf::Inst()->SetInterval(interval);
			} else {
				Globalconf::Inst()->SetInterval(300); //defaults: 300s
			}

			params.clear();
			cfg.GetModule("virtual", params);
			string path = params.at("path");
			if (!path.empty()) {
				Errorf("Limits path: %s", path.c_str());
				Globalconf::Inst()->SetLimitspath(path);
			} else {
				Globalconf::Inst()->SetLimitspath("/tmp/limit/");
			}

			params.clear();
			cfg.GetModule("debug", params);
			if (!params.empty() && params.find("max_count") != params.end()) {
				max_debug_count_ = atoi(params["max_count"].c_str());
				if (max_debug_count_ < 1) {
					max_debug_count_ = 2;
				}
			}

			params.clear();
			cfg.GetModule("resource", params);
			if (!xbrother::resource::ResourceHelper::getHelper().Init(params)) {
				Fatalf("resource init failed");
				return false;
			}
			Infof("resource init");

			str = cfg.GetString("template", "path");
			Warnf("template path:%s", str.c_str());
			if (!xbrother::loadManage::setTemplateDir(str, 60)) {
				Fatalf("template init failed");
				return false;
			}
			//
			str = cfg.GetString("protocol", "path");
			Warnf("protocol path:%s", str.c_str());
			if (!xbrother::protocol::protocol::setTemplateDir(str)) {
				Fatalf("protocol init failed");
				return false;
			}
			//
			parser::parserManage::getParserManage().initMappingEncodeFunc();
			parser::parserManage::getParserManage().initMappingDecodeFunc();
			Infof("parser init");
			//
			if (!agent_mgr_.Init(cfg)) {
				Fatalf("agent init failed");
				return false;
			}
			Infof("agent init");

			registry_api();

			return true;
		}

		bool CollectApp::Start() {
			agent_mgr_.Start();
			Infof("agent started");
			return true;
		}

		bool CollectApp::Stop() {
			agent_mgr_.Stop();
			Infof("agent stopped");
			return true;
		}

		bool CollectApp::checkAuth(const std::unordered_map<std::string, std::string> &params) {
			std::string ip = "127.0.0.1";
			int port = 80;
			int timeout = 10000;
			if (params.find("ke") != params.end()) {
				return true;
			}
			std::string uri = "/api/v2/system/authorization";
			if (params.find("ip") != params.end()) {
				ip = params.at("ip");
			}
			if (params.find("uri") != params.end()) {
				uri = params.at("uri");
			}
			if (params.find("port") != params.end()) {
				port = atoi(params.at("port").c_str());
			}
			if (params.find("timeout") != params.end()) {
				timeout = atoi(params.at("timeout").c_str());
			}
			try {
				handy::HttpRequest req;
				xbrother::httpClient cmdbClient(ip, port, timeout);
				auto resq = cmdbClient.GET(uri, req);
				if (resq.status != 200) {
					Errorf("check auth failed return %d", resq.status);
					return false;
				}
				if (resq.body.empty()) {
					Errorf("check auth failed body is empty");
					return false;
				}
				Poco::JSON::Parser parser;
				parser.parse(resq.body);
				if (parser.result().type() != typeid(Poco::JSON::Object::Ptr)) {
					Errorf("check auth failed body is error: %s", resq.body.c_str());
					return false;
				}
				Poco::JSON::Object::Ptr obj = parser.result().extract<Poco::JSON::Object::Ptr>();
				if (obj->size() == 0) {
					Errorf("check auth failed body is error: %s", resq.body.c_str());
					return false;
				}
				Poco::JSON::Object::Ptr data_obj = obj->get("data").extract<Poco::JSON::Object::Ptr>();
				if (data_obj->get("status").isEmpty()) {
					Errorf("check auth failed body is error: %s", resq.body.c_str());
					return false;
				}
				if (data_obj->get("status") != 1) {
					Errorf("check auth failed body is error: %s", resq.body.c_str());
					return false;
				}
				Infof("check auth success : %s", resq.body.c_str());
				return true;
			} catch (...) {
				Errorf("check auth failed");
			}
			return false;
		}

		std::string CollectApp::GetName() {
			return "collect";
		}

		std::string CollectApp::GetVersion() {
			return "0.0.1";
		}

		int CollectApp::getTest(const std::map<std::string, std::string> &args, Poco::JSON::Object &resp_json,
				std::string &err_msg) {
			std::string resource_id;
			int ret = UNKNOW_ERROR;
			std::vector<std::shared_ptr<BoardTestResult>> test_res;
			try {
				if (args.find("resource_id") == args.end()) {
					return PARAMS_ERROR;
				}
				resource_id = args.at("resource_id");
				ret = agent_mgr_.Test(resource_id, test_res);
				if (ret != SUCCESS_X) {
					set_error(ret, err_msg);
					return ret;
				}
				std::vector<Poco::JSON::Object> test_json;
				if (!test_res.empty()) {
					Poco::JSON::Object temp;
					temp.set("operate", "打开端口");
					temp.set("err_code", test_res[0]->error_code);
					if (test_res[0]->error_code == 0) {
						temp.set("err_msg", "正常");
					} else {
						temp.set("err_msg", "操作失败");
					}
					test_json.push_back(temp);
				}
				if (test_res.size() > 1) {
					Poco::JSON::Object temp;
					temp.set("operate", "收发命令");
					temp.set("err_code", test_res[1]->error_code);
					if (test_res[1]->error_code == 0) {
						temp.set("err_msg", "正常");
					} else {
						temp.set("err_msg", "操作失败");
					}
					test_json.push_back(temp);
				}
				resp_json.set("data", test_json);
			} catch (...) {

			}
			return ret;
		}

		int CollectApp::getValue(const std::map<std::string, std::string> &args, Poco::JSON::Object &resp_json,
				std::string &err_msg) {
			std::string resource_id;
			int ret = UNKNOW_ERROR;
			std::vector<std::shared_ptr<xbrother::publisher::ISpotInfo>> read_spots;
			std::vector<std::shared_ptr<xbrother::publisher::ISpotInfo>> write_spots;
			try {
				if (args.find("resource_id") == args.end()) {
					return PARAMS_ERROR;
				}
				resource_id = args.at("resource_id");
				ret = agent_mgr_.GetSpots(resource_id, read_spots, write_spots);
				if (ret != SUCCESS_X) {
					set_error(ret, err_msg);
					return ret;
				}
				std::vector<Poco::JSON::Object> json_spots;
				for (auto &spot:read_spots) {
					Poco::JSON::Object tmp;
					tmp.set("resource_id", spot->GetResource());
					tmp.set("value", spot->GetValue());
					tmp.set("time", spot->GetTimestamp());
					tmp.set("status", spot->GetStatus());
					json_spots.push_back(tmp);
					for (auto i = write_spots.begin(); i != write_spots.end(); i++) {
						if ((*i)->GetResource() == spot->GetResource()) {
							write_spots.erase(i);
							break;
						}
					}
				}
				for (auto &spot:write_spots) {
					Poco::JSON::Object tmp;
					tmp.set("resource_id", spot->GetResource());
					tmp.set("value", spot->GetValue());
					tmp.set("time", spot->GetTimestamp());
					json_spots.push_back(tmp);
				}

				std::string str;
				if (args.find("debug_id") != args.end()) {
					str = args.at("debug_id");
				}
				if (str.empty()) {
					str = std::to_string(std::time(nullptr));
				}
				resp_json.set("resource_id", resource_id);
				resp_json.set("version", "2.0");
				resp_json.set("debug_id", str);
				resp_json.set("spots", json_spots);
			} catch (...) {

			}
			return ret;
		}

		int CollectApp::postValue(const Poco::JSON::Object &req_json, Poco::JSON::Object &resp_json, std::string &err_msg) {
			int ret = UNKNOW_ERROR;
			std::vector<std::shared_ptr<xbrother::publisher::ISpotInfo>> read_spots;
			std::vector<std::shared_ptr<xbrother::publisher::ISpotInfo>> write_spots;
			try {
				std::string resource_id;
				std::unordered_map<std::string, bool> resource_list;
				if (req_json.get("resource_id").isEmpty()) {
					return PARAMS_ERROR;
				}
				resource_id = req_json.get("resource_id").toString();
				if (!req_json.get("spots").isEmpty() && req_json.get("spots").isArray()) {
					Poco::DynamicStruct ds = req_json;
					for (int i = 0; i < ds["spots"].size(); i++) {
						if (!ds["spots"][i].toString().empty()) {
							resource_list[ds["spots"][i].toString()] = true;
						}
					}
				}
				ret = agent_mgr_.GetSpots(resource_id, read_spots, write_spots);
				if (ret != SUCCESS_X) {
					set_error(ret, err_msg);
					return ret;
				}

				std::vector<Poco::JSON::Object> json_spots;
				for (auto &spot:read_spots) {
					if (resource_list.empty()) {
						break;
					}
					if (resource_list.find(spot->GetResource()) == resource_list.end()) {
						continue;
					}
					resource_list.erase(spot->GetResource());
					Poco::JSON::Object tmp;
					tmp.set("resource_id", spot->GetResource());
					tmp.set("value", spot->GetValue());
					tmp.set("time", spot->GetTimestamp());
					tmp.set("status", spot->GetStatus());
					json_spots.push_back(tmp);
				}
				resp_json.set("resource_id", resource_id);
				resp_json.set("spots", json_spots);
			} catch (...) {

			}
			return ret;
		}

		int CollectApp::getValueKE(const std::map<std::string, std::string> &args, Poco::JSON::Object &resp_json,
				std::string &err_msg) {
			std::string resource_id;
			int ret = UNKNOW_ERROR;
			std::vector<std::shared_ptr<xbrother::publisher::ISpotInfo>> read_spots;
			std::vector<std::shared_ptr<xbrother::publisher::ISpotInfo>> write_spots;
			try {
				if (args.find("resource_id") == args.end()) {
					return PARAMS_ERROR;
				}
				resource_id = args.at("resource_id");
				ret = agent_mgr_.GetSpots(resource_id, read_spots, write_spots);
				if (ret != SUCCESS_X) {
					set_error(ret, err_msg);
					return ret;
				}
				std::vector<Poco::JSON::Object> json_spots;
				for (auto &spot:read_spots) {
					Poco::JSON::Object tmp;
					if (v3_) {
						tmp.set("resource_id", resource_id + "_" + std::to_string(spot->GetID()));
					} else {
						tmp.set("resource_id", spot->GetResource());
					}
					tmp.set("real_value", spot->GetValue());
					tmp.set("timestamp", spot->GetTimestamp());
					tmp.set("status", spot->GetStatus());
					json_spots.push_back(tmp);
					for (auto i = write_spots.begin(); i != write_spots.end(); i++) {
						if ((*i)->GetResource() == spot->GetResource()) {
							write_spots.erase(i);
							break;
						}
					}
				}
				for (auto &spot:write_spots) {
					Poco::JSON::Object tmp;
					tmp.set("resource_id", spot->GetResource());
					tmp.set("real_value", spot->GetValue());
					tmp.set("timestamp", spot->GetTimestamp());
					tmp.set("status", 1);
					json_spots.push_back(tmp);
				}

				std::string str;
				if (args.find("debug_id") != args.end()) {
					str = args.at("debug_id");
				}
				if (str.empty()) {
					str = std::to_string(std::time(nullptr));
				}
				resp_json.set("resource_id", resource_id);
				resp_json.set("version", "2.0");
				resp_json.set("debug_id", str);
				resp_json.set("spots", json_spots);
			} catch (...) {

			}
			return ret;
		}

		int CollectApp::postValueKE(const Poco::JSON::Object &req_json, Poco::JSON::Object &resp_json, std::string &err_msg) {
			int ret = UNKNOW_ERROR;
			std::vector<std::shared_ptr<xbrother::publisher::ISpotInfo>> read_spots;
			std::vector<std::shared_ptr<xbrother::publisher::ISpotInfo>> write_spots;
			try {
				std::string resource_id;
				std::unordered_map<std::string, bool> resource_list;
				if (req_json.get("resource_id").isEmpty()) {
					return PARAMS_ERROR;
				}
				resource_id = req_json.get("resource_id").toString();
				if (!req_json.get("spots").isEmpty() && req_json.get("spots").isArray()) {
					Poco::DynamicStruct ds = req_json;
					for (int i = 0; i < ds["spots"].size(); i++) {
						if (!ds["spots"][i].toString().empty()) {
							resource_list[ds["spots"][i].toString()] = true;
						}
					}
				}
				ret = agent_mgr_.GetSpots(resource_id, read_spots, write_spots);
				if (ret != SUCCESS_X) {
					set_error(ret, err_msg);
					return ret;
				}

				std::vector<Poco::JSON::Object> json_spots;
				for (auto &spot:read_spots) {
					if (resource_list.empty()) {
						break;
					}
					if (resource_list.find(spot->GetResource()) == resource_list.end()) {
						continue;
					}
					resource_list.erase(spot->GetResource());
					Poco::JSON::Object tmp;
					if (v3_) {
						tmp.set("resource_id", resource_id + "_" + std::to_string(spot->GetID()));
					} else {
						tmp.set("resource_id", spot->GetResource());
					}
					tmp.set("real_value", spot->GetValue());
					tmp.set("timestamp", spot->GetTimestamp());
					tmp.set("status", spot->GetStatus());
					json_spots.push_back(tmp);
				}
				resp_json.set("resource_id", resource_id);
				resp_json.set("spots", json_spots);
			} catch (...) {

			}
			return ret;
		}

		int CollectApp::getDebug(const std::map<std::string, std::string> &args, Poco::JSON::Object &resp_json,
				std::string &err_msg) {
			std::string resource_id, debug_id;
			int ret = UNKNOW_ERROR;
			std::vector<std::shared_ptr<CommandLogInfo>> logs;
			try {
				if (args.find("resource_id") == args.end()) {
					return PARAMS_ERROR;
				}
				resource_id = args.at("resource_id");
				if (args.find("debug_id") != args.end()) {
					debug_id = args.at("debug_id");
				}
				if (debug_id.empty()) {
					debug_id = std::to_string(std::time(nullptr));
				}
				ret = agent_mgr_.Debug(resource_id, debug_id, logs);
				if (ret != SUCCESS_X) {
					set_error(ret, err_msg);
					return ret;
				}

				std::vector<Poco::JSON::Object> json_commands;
				for (auto &cmd:logs) {
					Poco::JSON::Object json_cmd;
					json_cmd.set("command_id", cmd->command_id);
					json_cmd.set("error_code", cmd->error_code);
					if (kErrorMessage.find(cmd->error_code) != kErrorMessage.end()) {
						json_cmd.set("error_msg", kErrorMessage.at(cmd->error_code));
					} else {
						json_cmd.set("error_msg", "unknown");
					}
					std::vector<Poco::JSON::Object> json_interact;
					for (auto &content:cmd->content) {
						Poco::JSON::Object tmp;
						tmp.set("packet", content);
						json_interact.push_back(tmp);
					}
					json_cmd.set("interact", json_interact);
					std::vector<Poco::JSON::Object> json_spots;
					for (auto &spot:cmd->spots) {
						if (spot->spot == nullptr) {
							continue;
						}
						Poco::JSON::Object tmp;
						if (v3_) {
							tmp.set("resource_id", resource_id + "_" + std::to_string(spot->spot->GetID()));
						} else {
							tmp.set("resource_id", spot->spot->GetResource());
						}
						tmp.set("name", spot->spot->GetName());
						tmp.set("value", spot->value);
						tmp.set("status", spot->spot->GetStatus());
						json_spots.push_back(tmp);
					}
					json_cmd.set("spots", json_spots);
					json_commands.push_back(json_cmd);
				}
				resp_json.set("resource_id", resource_id);
				resp_json.set("version", "2.0");
				resp_json.set("debug_id", debug_id);
				resp_json.set("commands", json_commands);
			} catch (...) {

			}
			return ret;
		}

		int CollectApp::getSpot(const std::map<std::string, std::string> &args, Poco::JSON::Object &resp_json,
				std::string &err_msg) {
			std::string resource_id;
			int ret = UNKNOW_ERROR;
			std::vector<std::shared_ptr<xbrother::publisher::ISpotInfo>> read_spots;
			std::vector<std::shared_ptr<xbrother::publisher::ISpotInfo>> write_spots;
			try {
				if (args.find("resource_id") == args.end()) {
					return PARAMS_ERROR;
				}
				resource_id = args.at("resource_id");
				ret = agent_mgr_.GetSpots(resource_id, read_spots, write_spots);
				if (ret != SUCCESS_X) {
					set_error(ret, err_msg);
					return ret;
				}

				std::vector<Poco::JSON::Object> json_spots;
				for (auto &spot:read_spots) {
					Poco::JSON::Object tmp;
					if (v3_) {
						tmp.set("resource_id", resource_id + "_" + std::to_string(spot->GetID()));
					} else {
						tmp.set("resource_id", spot->GetResource());
					}
					tmp.set("name", spot->GetName());
					tmp.set("access", "r");
					for (auto i = write_spots.begin(); i != write_spots.end(); i++) {
						if ((*i)->GetResource() == spot->GetResource()) {
							tmp.set("access", "rw");
							write_spots.erase(i);
							break;
						}
					}
					json_spots.push_back(tmp);
				}
				for (auto &spot:write_spots) {
					Poco::JSON::Object tmp;
					tmp.set("resource_id", spot->GetResource());
					tmp.set("name", spot->GetName());
					tmp.set("access", "w");
					json_spots.push_back(tmp);
				}
				resp_json.set("resource_id", resource_id);
				resp_json.set("spots", json_spots);
			} catch (...) {

			}
			return ret;
		}

		int CollectApp::getStatus(const std::map<std::string, std::string> &args, Poco::JSON::Object &resp_json,
				std::string &err_msg) {
			std::vector<std::string> resource_list;
			int ret = UNKNOW_ERROR;
			std::vector<Poco::JSON::Object> json_data;
			try {
				if (args.find("resource_id") == args.end()) {
					return PARAMS_ERROR;
				}
				auto params = args.at("resource_id");
				xbrother::util::SplitString(params, ',', false, resource_list);
				for (auto &resource_id:resource_list) {
					std::shared_ptr<BoardStatus> info = std::make_shared<BoardStatus>();
					agent_mgr_.GetStatus(resource_id, info);
					Poco::JSON::Object board_info;
					board_info.set("resource_id", info->resource_id);
					board_info.set("name", info->name);
					board_info.set("is_collect", info->is_collect);
					if (info->error_code != SUCCESS_X) {
						board_info.set("status", 31);
					} else if (!info->is_collect) {
						board_info.set("status", 30);
					} else {
						board_info.set("status", info->status);
					}
					board_info.set("error_code", info->error_code);
					json_data.push_back(board_info);
				}
				ret = SUCCESS_X;
				resp_json.set("data", json_data);
			} catch (...) {

			}
			return ret;
		}

		int CollectApp::postStatus(const Poco::JSON::Object &req_json, Poco::JSON::Object &resp_json, std::string &err_msg) {
			int ret = UNKNOW_ERROR;
			try {
				std::vector<std::string> resource_list;
				bool is_collect = false;

				Poco::DynamicStruct ds = req_json;
				if (!ds.empty() && ds["resource_id"].isArray()) {
					for (int i = 0; i < ds["resource_id"].size(); i++) {
						resource_list.push_back(ds["resource_id"][i]);
					}
				} else {
					if (!req_json.get("resource_id").isEmpty()) {
						resource_list.push_back(req_json.get("resource_id").toString());
					}
				}
				if (!req_json.get("is_collect").isEmpty()) {
					is_collect = atoi(req_json.get("is_collect").toString().c_str()) != 0;
				}
				for (auto &id:resource_list) {
					agent_mgr_.ChangeCollectStatus(id, is_collect);
				}
				ret = SUCCESS_X;
			} catch (...) {

			}
			return ret;
		}

		int CollectApp::postControl(const Poco::JSON::Object &req_json, Poco::JSON::Object &resp_json, std::string &err_msg) {
			int ret = UNKNOW_ERROR;
			try {
				std::string resource_id, spot_id, value;
				if (req_json.get("resource_id").isEmpty() || req_json.get("value").isEmpty()) {
					return PARAMS_ERROR;
				}
				spot_id = req_json.get("resource_id").toString();
				std::vector<std::string> str_list;
				xbrother::util::SplitString(spot_id, '_', false, str_list);
				if (str_list.size() > 1) {
					resource_id += str_list[0] + "_" + str_list[1];
				}
				value = req_json.get("value").toString();

				ret = agent_mgr_.Control(resource_id, spot_id, value);
				if (ret != SUCCESS_X) {
					set_error(ret, err_msg);
					return ret;
				}
			} catch (...) {

			}
			return ret;
		}

		int CollectApp::postDevice(const Poco::JSON::Object &req_json, Poco::JSON::Object &resp_json, std::string &err_msg) {
			int ret = UNKNOW_ERROR;
			try {
				std::vector<std::string> resource_list;
				Poco::DynamicStruct ds = req_json;
				if (!ds.empty() && ds["resource_id"].isArray()) {
					for (int i = 0; i < ds["resource_id"].size(); i++) {
						resource_list.push_back(ds["resource_id"][i]);
					}
				} else {
					if (!req_json.get("resource_id").isEmpty()) {
						resource_list.push_back(req_json.get("resource_id").toString());
					}
				}

				for (auto &resource_id:resource_list) {
					agent_mgr_.Update(resource_id);
				}
				ret = SUCCESS_X;
			} catch (...) {

			}
			return ret;
		}

		int CollectApp::deleteDevice(const std::map<std::string, std::string> &args, Poco::JSON::Object &resp_json,
				std::string &err_msg) {
			std::string resource_id;
			int ret = UNKNOW_ERROR;
			try {
				if (args.find("resource_id") == args.end()) {
					return PARAMS_ERROR;
				}
				resource_id = args.at("resource_id");
				std::vector<string> v;
				xbrother::util::SplitString(resource_id, ',', false, v);
				for (auto d : v) {
					Infof("%s resource_id: %s", __FUNCTION__, d.c_str());
					agent_mgr_.Delete(d);
				}
				ret = SUCCESS_X;
			} catch (...) {

			}
			return ret;
		}

		int CollectApp::getTask(const std::map<std::string, std::string> &args, Poco::JSON::Object &resp_json,
				std::string &err_msg) {
			std::string resource_id;
			std::string res;
			int ret = UNKNOW_ERROR;
			try {
				if (args.find("resource_id") == args.end()) {
					return PARAMS_ERROR;
				}
				resource_id = args.at("resource_id");
				ret = agent_mgr_.PrivateOperate(resource_id, false, "PacketCapture", "", res);
				if (res.empty()) {
					ret = UNKNOW_ERROR;
				}
				if (ret != SUCCESS_X) {
					set_error(ret, err_msg);
					return 99;
				}

				std::unordered_map<std::string, std::string> kv;
				xbrother::util::SplitStringToMap(res, ';', '=', kv);

				resp_json.set("resource_id", resource_id);
				if (kv.find("ip") != kv.end()) {
					resp_json.set("ip", kv["ip"]);
					if (kv.find("port") != kv.end()) {
						resp_json.set("port", atoi(kv["port"].c_str()));
					}
					if (kv.find("duration") != kv.end()) {
						resp_json.set("duration", atoi(kv["duration"].c_str()));
					}
					if (kv.find("status") != kv.end()) {
						resp_json.set("status", atoi(kv["status"].c_str()));
					}
					resp_json.set("commands", kv["commands"]);
				} else {
					if (kv.find("file_size") != kv.end()) {
						resp_json.set("file_size", atoi(kv["file_size"].c_str()));
					} else {
						resp_json.set("file_size", 10);
					}
					if (kv.find("commands") != kv.end()) {
						resp_json.set("command_id", kv["commands"]);
					} else {
						resp_json.set("command_id", "");
					}
					if (kv.find("status") != kv.end()) {
						resp_json.set("status", atoi(kv["status"].c_str()));
					} else {
						resp_json.set("status", 0);
					}
				}
			} catch (...) {

			}
			return ret;
		}

		int CollectApp::getTaskExport(const map<string, string> &args, Poco::JSON::Object &resp_json, string &err_msg) {
			string resource_id;
			string res;
			int ret = UNKNOW_ERROR;
			try {
				if (args.find("resource_id") == args.end()) {
					return PARAMS_ERROR;
				}
				resource_id = args.at("resource_id");

				if (args.find("path") == args.end()) {
					return PARAMS_ERROR;
				}
				string downloadDir = args.at("path");

				string path = getDebugLogDir();
				if (path == "") {
					return PARAMS_ERROR;
				}
				string pcFile = path + resource_id;
				if (access(pcFile.c_str(), F_OK) == 0) {
					string cmd = "cd " + path + " && tar -czf " + resource_id + ".tgz " + resourceid;
					system(cmd.c_str());
					pcFile += ".tgz";
					if (access(downloadDir.c_str(), F_OK) != 0) {
						cmd = "mkdir -p " + downloadDir;
						system(cmd.c_str());
					}
					cmd = "mv -f " + pcFile + " " + downloadDir;
					system(cmd.c_str());
					resp_json.set("filename", string(resource_id + ".tgz"));
				} else {
					return PARAMS_ERROR;
				}
				return SUCCESS_X;
			} catch (...) {

			}
			return ret;
		}

		int CollectApp::postTask(const Poco::JSON::Object &req_json, Poco::JSON::Object &resp_json, std::string &err_msg) {
			int ret = UNKNOW_ERROR;
			try {
				std::string resource_id, params, res;
				if (req_json.get("resource_id").isEmpty()) {
					return PARAMS_ERROR;
				}
				resource_id = req_json.get("resource_id").toString();
				if (req_json.get("ip").isEmpty()) {
					for (auto &item: {"file_size", "commands", "status"}) {
						if (!req_json.get(item).isEmpty()) {
							params += item;
							params += "=" + req_json.get(item).toString() + ";";
						}
					}

					string path = getDebugLogDir();
					if (path == "") {
						return PARAMS_ERROR;
					}
					if (access(path.c_str(), F_OK) != 0) {
						string cmd = "mkdir -p " + path;
						system(cmd.c_str());
					}
					params += "file_path=" + path + resource_id;
				} else {
					for (auto &item: {"ip", "port", "duration", "commands", "status"}) {
						if (!req_json.get(item).isEmpty()) {
							params += item;
							params += "=" + req_json.get(item).toString() + ";";
						}
					}
				}

				ret = agent_mgr_.PrivateOperate(resource_id, false, "PacketCapture", params, res);
				if (ret != SUCCESS_X) {
					set_error(ret, err_msg);
				}
			} catch (...) {

			}
			return ret;
		}

		int CollectApp::getTaskCommand(const std::map<std::string, std::string> &args, Poco::JSON::Object &resp_json,
				std::string &err_msg) {
			int ret = UNKNOW_ERROR;
			std::vector<std::shared_ptr<xbrother::publisher::ISpotInfo>> read_spots;
			std::vector<std::shared_ptr<xbrother::publisher::ISpotInfo>> write_spots;
			try {
				if (args.find("resource_id") == args.end()) {
					return PARAMS_ERROR;
				}
				auto resource_id = args.at("resource_id");
				ret = agent_mgr_.GetSpots(resource_id, read_spots, write_spots);
				if (ret != SUCCESS_X) {
					set_error(ret, err_msg);
					return ret;
				}

				read_spots.sort([](const shared_ptr<xbrother::publisher::ISpotInfo> &a,
							const shared_ptr<xbrother::publisher::ISpotInfo> &b) {
						return a->GetCommandID() < b->GetCommandID();
						});
				std::vector<Poco::JSON::Object> json_spots;
				std::vector<std::string> spot_name_list;
				int current_command_id = read_spots.empty() ? -1 : read_spots[0]->GetCommandID();
				for (auto &spot:read_spots) {
					if (current_command_id == spot->GetCommandID()) {
						spot_name_list.push_back(spot->GetName());
						continue;
					}
					Poco::JSON::Object tmp;
					tmp.set("id", current_command_id);
					tmp.set("access", "read");
					tmp.set("desc", "读命令" + std::to_string(current_command_id));
					tmp.set("spots", spot_name_list);
					json_spots.push_back(tmp);

					current_command_id = spot->GetCommandID();
					spot_name_list.clear();
					spot_name_list.push_back(spot->GetName());
				}
				if (current_command_id != -1) {
					Poco::JSON::Object tmp;
					tmp.set("id", current_command_id);
					tmp.set("access", "read");
					tmp.set("desc", "读命令" + std::to_string(current_command_id));
					tmp.set("spots", spot_name_list);
					json_spots.push_back(tmp);
				}

				for (auto &spot:write_spots) {
					spot_name_list.clear();
					current_command_id = spot->GetCommandID();
					spot_name_list.push_back(spot->GetName());

					Poco::JSON::Object tmp;
					tmp.set("id", current_command_id);
					tmp.set("access", "write");
					tmp.set("desc", "写命令" + std::to_string(current_command_id));
					tmp.set("spots", spot_name_list);
					json_spots.push_back(tmp);
				}

				resp_json.set("commands", json_spots);
			} catch (...) {

			}
			return ret;
		}

		void CollectApp::set_error(int ret, std::string &err_msg) {
			if (kErrorMessage.find(ret) != kErrorMessage.end()) {
				err_msg = kErrorMessage.at(ret);
			} else {
				err_msg = "unknown";
			}
		}

		void CollectApp::registry_api() {
			context_->RegisterApi("/test", std::bind(&CollectApp::getTest, this, std::placeholders::_1, std::placeholders::_2,
						std::placeholders::_3));
			context_->RegisterApi("/value", std::bind(&CollectApp::getValue, this, std::placeholders::_1, std::placeholders::_2,
						std::placeholders::_3));
			context_->RegisterApi("/collect/value", std::bind(&CollectApp::getValueKE, this, std::placeholders::_1, std::placeholders::_2,
						std::placeholders::_3));
			context_->RegisterApi("/debug", std::bind(&CollectApp::getDebug, this, std::placeholders::_1, std::placeholders::_2,
						std::placeholders::_3));
			context_->RegisterApi("/info", std::bind(&CollectApp::getSpot, this, std::placeholders::_1, std::placeholders::_2,
						std::placeholders::_3));
			context_->RegisterApi("/status", std::bind(&CollectApp::getStatus, this, std::placeholders::_1, std::placeholders::_2,
						std::placeholders::_3));
			context_->RegisterApi("/delete",
					std::bind(&CollectApp::deleteDevice, this, std::placeholders::_1, std::placeholders::_2,
						std::placeholders::_3));
			context_->RegisterApi("/task", std::bind(&CollectApp::getTask, this, std::placeholders::_1, std::placeholders::_2,
						std::placeholders::_3));
			context_->RegisterApi("/task/export", std::bind(&CollectApp::getTaskExport, this, std::placeholders::_1, std::placeholders::_2,
						std::placeholders::_3));
			context_->RegisterApi("/task/command",
					std::bind(&CollectApp::getTaskCommand, this, std::placeholders::_1, std::placeholders::_2,
						std::placeholders::_3));

			context_->RegisterApi("/value", std::bind(&CollectApp::postValue, this, std::placeholders::_1, std::placeholders::_2,
						std::placeholders::_3));
			context_->RegisterApi("/collect/value", std::bind(&CollectApp::postValueKE, this, std::placeholders::_1, std::placeholders::_2,
						std::placeholders::_3));
			context_->RegisterApi("/status",
					std::bind(&CollectApp::postStatus, this, std::placeholders::_1, std::placeholders::_2,
						std::placeholders::_3));
			context_->RegisterApi("/control",
					std::bind(&CollectApp::postControl, this, std::placeholders::_1, std::placeholders::_2,
						std::placeholders::_3));
			context_->RegisterApi("/update",
					std::bind(&CollectApp::postDevice, this, std::placeholders::_1, std::placeholders::_2,
						std::placeholders::_3));
			context_->RegisterApi("/task", std::bind(&CollectApp::postTask, this, std::placeholders::_1, std::placeholders::_2,
						std::placeholders::_3));
			context_->RegisterApi("/driver/setting",
					std::bind(&CollectApp::postDriverSetting, this, std::placeholders::_1, std::placeholders::_2,
						std::placeholders::_3));
			context_->RegisterApi("/driver/debug",
					std::bind(&CollectApp::postDriverDebug, this, std::placeholders::_1, std::placeholders::_2,
						std::placeholders::_3));
			context_->RegisterApi("/driver/debug",
					std::bind(&CollectApp::getDriverDebug, this, std::placeholders::_1, std::placeholders::_2,
						std::placeholders::_3));
			context_->RegisterApi("/device/private", std::bind(&CollectApp::postDevicePrivate, this, std::placeholders::_1, std::placeholders::_2,
						std::placeholders::_3));
		}

		int
			CollectApp::postDriverSetting(const Poco::JSON::Object &req_json, Poco::JSON::Object &resp_json, std::string &err_msg) {
				int ret = UNKNOW_ERROR;
				try {
					std::unordered_map<std::string, std::string> info;
					for (auto &item: {"board_type", "transfer", "protocol"}) {
						if (req_json.get(item).isEmpty()) {
							return PARAMS_ERROR;
						}
						info[item] = req_json.get(item).toString();
					}
					if (req_json.get("limit_interval").isEmpty()) {
						info["limit_interval"] = "1000";
					} else {
						Infof("%s limit: %s", __FUNCTION__, req_json.get("limit_interval").toString().c_str());
						info["limit_interval"] = req_json.get("limit_interval").toString();
					}
					info["is_collect"] = "0";
					{
						std::lock_guard<std::mutex> lock(lock_);
						++count_;
						info["resource_id"] = "d_" + std::to_string(count_);
					}
					xbrother::resource::ResourceHelper::getHelper().getResource()->AddBoard(info);
					if (!agent_mgr_.SyncUpdate(info["resource_id"])) {
						return PARAMS_ERROR;
					}
					//
					std::vector<std::shared_ptr<xbrother::publisher::ISpotInfo>> read_spots;
					std::vector<std::shared_ptr<xbrother::publisher::ISpotInfo>> write_spots;
					ret = agent_mgr_.GetSpots(info["resource_id"], read_spots, write_spots);
					if (ret != SUCCESS_X) {
						set_error(ret, err_msg);
						return ret;
					}
					read_spots.sort([](const std::shared_ptr<xbrother::publisher::ISpotInfo> &a,
								const std::shared_ptr<xbrother::publisher::ISpotInfo> &b) {
							return a->GetCommandID() < b->GetCommandID();
							});
					std::vector<Poco::JSON::Object> json_spots;
					std::vector<std::string> spot_name_list;
					int current_command_id = read_spots.empty() ? -1 : read_spots[0]->GetCommandID();
					for (auto &spot:read_spots) {
						if (current_command_id == spot->GetCommandID()) {
							spot_name_list.push_back(spot->GetName());
							continue;
						}
						Poco::JSON::Object tmp;
						tmp.set("id", current_command_id);
						tmp.set("desc", "读命令" + std::to_string(current_command_id));
						tmp.set("spots", spot_name_list);
						json_spots.push_back(tmp);

						current_command_id = spot->GetCommandID();
						spot_name_list.clear();
						spot_name_list.push_back(spot->GetName());
					}
					if (current_command_id != -1) {
						Poco::JSON::Object tmp;
						tmp.set("id", current_command_id);
						tmp.set("desc", "读命令" + std::to_string(current_command_id));
						tmp.set("spots", spot_name_list);
						json_spots.push_back(tmp);
					}
					resp_json.set("commands", json_spots);
					resp_json.set("debug_id", info["resource_id"]);
					resp_json.set("board_type", info["board_type"]);
				} catch (...) {

				}

				return ret;
			}

		int CollectApp::postDriverDebug(const Poco::JSON::Object &req_json, Poco::JSON::Object &resp_json, std::string &err_msg) {
			int ret = UNKNOW_ERROR;
			try {
				std::string resource_id, params, res;
				if (req_json.get("debug_id").isEmpty()) {
					return PARAMS_ERROR;
				}
				resource_id = req_json.get("debug_id").toString();
				params = req_json.get("commands").toString();
				if (req_json.get("status").toString() == "1") {
					ret = agent_mgr_.PrivateOperate(resource_id, false, "SetDebug", params, res);
					if (ret != SUCCESS_X) {
						set_error(ret, err_msg);
					}
					ret = agent_mgr_.ChangeCollectStatus(resource_id, true);
				} else {
					agent_mgr_.ChangeCollectStatus(resource_id, false);
					ret = SUCCESS_X;
				}
			} catch (...) {

			}
			if (ret != SUCCESS_X) {
				err_msg = "驱动加载失败或端口被占用，请设置参数后重试。";
			}
			return ret;
		}

		int CollectApp::getDriverDebug(const std::map<std::string, std::string> &args, Poco::JSON::Object &resp_json,
				std::string &err_msg) {
			std::string resource_id, debug_id;
			int ret = UNKNOW_ERROR;
			std::vector<std::shared_ptr<CommandLogInfo>> logs;
			try {
				if (args.find("debug_id") == args.end()) {
					return PARAMS_ERROR;
				}
				resource_id = args.at("debug_id");
				if (debug_id.empty()) {
					debug_id = std::to_string(std::time(nullptr));
				}
				std::vector<Poco::JSON::Object> debug_infos;
				bool end_flag = true;
				ret = agent_mgr_.Debug(resource_id, debug_id, logs);
				if (ret != SUCCESS_X) {
					Poco::JSON::Object json_info;
					std::vector<std::string> tmp_list;
					tmp_list.emplace_back("驱动加载失败或端口被占用，请设置参数后重试。");
					json_info.set("content", tmp_list);
					json_info.set("is_tip", true);
					json_info.set("has_error", false);
					json_info.set("error_msg", "");
					debug_infos.push_back(json_info);
				} else {
					for (auto &cmd:logs) {
						Poco::JSON::Object json_info;
						json_info.set("content", cmd->content);
						json_info.set("is_tip", cmd->command_id < 0);
						json_info.set("has_error", cmd->error_code != SUCCESS_X);
						if (kErrorMessage.find(cmd->error_code) != kErrorMessage.end()) {
							json_info.set("error_msg", std::to_string(cmd->error_code) + "  " + kErrorMessage.at(cmd->error_code));
						} else {
							json_info.set("error_msg", std::to_string(cmd->error_code) + "(unknown)");
						}
						debug_infos.push_back(json_info);
					}
					std::shared_ptr<BoardStatus> board_status_info = std::make_shared<BoardStatus>();
					agent_mgr_.GetStatus(resource_id, board_status_info);
					end_flag = !board_status_info->is_collect;
				}
				resp_json.set("debug_id", resource_id);
				resp_json.set("debug_info", debug_infos);
				resp_json.set("end", end_flag);

			} catch (...) {

			}
			return SUCCESS_X;
		}

		int CollectApp::postDevicePrivate(const Poco::JSON::Object &req_json, Poco::JSON::Object &resp_json, std::string &err_msg) {
			using namespace Poco::JSON;
			using namespace Poco::Dynamic;
			using Poco::DynamicStruct;
			using Poco::DateTime;
			using Poco::DateTimeFormatter;
			int ret = XBOARD_AGENT_ERROR;
			string resource_id, operate_func, params, res;
			try {
				if (req_json.get("resource_id").isEmpty()) {
					set_error(ret, err_msg);
					return PARAMS_ERROR;
				}
				resource_id = req_json.get("resource_id").toString();
				operate_func = req_json.get("operate").toString();
				params = req_json.get("data").toString();
				ret = agent_mgr_.PrivateOperate(resource_id, false, operate_func, params, res);
			} catch (...) {
				Errorf("postDevicePrivate abnormal");
				return XBOARD_AGENT_ERROR;
			}

			if (ret != SUCCESS_X) {
				Errorf("PrivateOperate fail");
				return ret;
			}

			//如果res不为空，则将res转化为object后插入data字段
			if (res.size() > 0) {
				if (operate_func == "get_range") {
					Parser parser;
					Var result;
					result = parser.parse(res);
					Poco::JSON::Array::Ptr arr = result.extract<Poco::JSON::Array::Ptr>();
					resp_json.set("data", *arr);
				} else {
					Parser parser;
					parser.parse(res);
					Var result = parser.asVar();
					Object::Ptr object = result.extract<Object::Ptr>();
					resp_json.set("data", *object);
				}
			}
			return ret;
		}

		string CollectApp::getDebugLogDir() {
			char buffer[128] = {0};
			int rslt = readlink("/proc/self/exe", buffer, 128);
			if (rslt >= 0 && rslt < 128) {
				buffer[rslt] = '\0';
				for (int i = rslt; i >= 0; i--) {
					if (buffer[i] == '/') {
						buffer[i + 1] = '\0';
						break;
					}
				}
				return string(buffer) + "PacketCapture/";
			}

			return "";
		}
	} //namespace xboard
} //namespace xbrother
