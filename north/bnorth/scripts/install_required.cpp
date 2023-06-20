// 在安装之前的步骤和检查
// 1更新apps.json文件，启用告警模块

#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

bool EnableEvent(const std::string& filePath) {
  nlohmann::json appsJson;
  std::ifstream fileStream(filePath);
  if (!fileStream) {
    return false;
  }
  fileStream >> appsJson;
  fileStream.close();
  try {
    auto& apps = appsJson["apps"];
    if (!apps.is_array()) return false;
    for (decltype(apps.size()) i = 0, n = apps.size(); i < n; ++i) {
      auto& appCfg = apps[i];
      if ("event" == appCfg["name"]) {
        appCfg["enable"] = true;
        appCfg["updated_at"] = time(nullptr);
        std::ofstream file(filePath);
        if (!file.is_open()) return false;
        file << appsJson.dump(4);
        file.close();
        return true;
      }
    }

  } catch (const std::exception& e) {
    return false;
  };
  return false;
}

int main(int argc, char* argv[]) {
  std::string filePath = "/xbrother/app/xboard.v2/config/apps.json";
  if (argc > 1) {
    filePath = argv[1];
  }
  if (EnableEvent(filePath))
    std::cout << 1;
  else
    std::cout << 0;
  return 0;
}