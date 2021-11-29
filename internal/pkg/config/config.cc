#include "config.h"

#include "Poco/FileStream.h"

namespace xbrother {
	namespace util {

		Config::Config() {

		}

		Config::~Config() {

		}

		bool Config::Init(const std::string &filePath) {
			try {
				Poco::FileInputStream f(filePath);
				parser_.parse(f);
				if (parser_.result().type() != typeid(Poco::JSON::Object::Ptr))
					return false;
				Poco::JSON::Object::Ptr obj = parser_.result().extract<Poco::JSON::Object::Ptr>();
				if (obj->size() == 0) {
					return false;
				}
			} catch (...) {
				return false;
			}
			return true;
		}

		std::string Config::GetString(const std::string &module, const std::string &key) const {
			std::string value;
			try {
				Poco::JSON::Object::Ptr obj = parser_.result().extract<Poco::JSON::Object::Ptr>();
				Poco::JSON::Object::Ptr groups = obj;
				if (!module.empty()) {
					if (obj->get(module).isEmpty()) {
						return value;
					}
					groups = obj->get(module).extract<Poco::JSON::Object::Ptr>();
				}
				if (groups->get(key).isEmpty()) {
					return value;
				}
				if (groups->get(key).isArray()) {
					auto arr = groups->getArray(key);
					if (arr->size() < 1) {
						return value;
					}
					value += arr->get(0).toString();
					for (int i = 1; i < arr->size(); ++i) {
						value += ";";
						value += arr->get(i).toString();
					}
					return value;
				}
				value = groups->get(key).toString();
			} catch (...) {
				return value;
			}
			return value;
		}

		void Config::GetModule(const std::string &module, std::unordered_map<std::string, std::string> &params) const {
			try {
				Poco::JSON::Object::Ptr obj = parser_.result().extract<Poco::JSON::Object::Ptr>();
				Poco::JSON::Object::Ptr groups = obj;
				if (!module.empty()) {
					if (obj->get(module).isEmpty()) {
						return;
					}
					groups = obj->get(module).extract<Poco::JSON::Object::Ptr>();
				}
				for (auto &g: groups->getNames()) {
					params[g] = groups->get(g).convert<std::string>();
				}
			} catch (...) {
				return;
			}
		}

		void Config::GetList(const std::string &module, const std::string &key, std::vector<std::string> &l) const {
			try {
				Poco::JSON::Object::Ptr obj = parser_.result().extract<Poco::JSON::Object::Ptr>();
				Poco::JSON::Object::Ptr groups = obj;
				if (!module.empty()) {
					if (obj->get(module).isEmpty()) {
						return;
					}
					groups = obj->get(module).extract<Poco::JSON::Object::Ptr>();
				}
				if (groups->get(key).isEmpty()) {
					return;
				}
				if (groups->get(key).isArray()) {
					auto arr = groups->getArray(key);
					if (arr->size() < 1) {
						return;
					}
					l.reserve(arr->size());
					for (int i = 0; i < arr->size(); ++i) {
						l.push_back(arr->get(i).toString());
					}
				}
			} catch (...) {
				return;
			}

		}

	} // namespace util
} // namespace xbrother
