
#include <iostream>
#include <thread>

#include "rapidjson/document.h"
#include "rapidjson/prettywriter.h"
#include "shared_resource/shared_resource_manager.h"
using namespace std;
using namespace xbrother::xboard;
class ObserverTest : public ResourceObserver {
 public:
  ObserverTest();
  void onUpdate(const std::string& str) override;
};
ObserverTest::ObserverTest() {}
void ObserverTest::onUpdate(const std::string& str) {
  cout << str << "lens:" << str.size() << endl;
  // resource格式/r/n{}/r/n{}
  std::size_t beg = 2;
  std::size_t end;
  while (true) {
    end = str.find_first_of("\r\n", beg);
    std::string token;
    if (end != std::string::npos) {
      token = str.substr(beg, end - beg);
      beg = end + 2;
    } else {
      //解析到最后一个resource，找不到下一个/r/n
      token = str.substr(beg);
    }
    //解析token，即一个resource的json
    try {
      rapidjson::Document tokenJson;
      tokenJson.Parse(token.c_str());
      auto rid = tokenJson["resource_id"].GetString();
      auto attr = tokenJson["attributes"].GetString();
      rapidjson::Document attJson;
      attJson.Parse(attr);
      string deviceType;
      if (attJson.HasMember("device_type")) {
        deviceType = attJson["device_type"].GetString();
      } else {
        deviceType = "spot";
      }

      cout << rid << deviceType << endl;
      // OID规则：根ID（1.3.6.1.4.1.59326）+设备类型编号+测点ID+设备编号（自定义）
    } catch (const std::exception& e) {
      cout << "parse error:" << e.what() << endl;
    }
    if (beg < end) break;
  }
}

int main() {
  SharedResourceManager::GetInstance().attach(std::make_shared<ObserverTest>());
  SharedResourceManager::GetInstance().UpdateResource();
  std::this_thread::sleep_for(std::chrono::seconds(300));
}