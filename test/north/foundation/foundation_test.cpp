
#include <OpenXLSX.hpp>
#include <iostream>
#include <thread>

#include "shared_resource/shared_resource_manager.h"
using namespace std;
using namespace xbrother::xboard;
class ObserverTest : public IResourceObserver {
 public:
  ObserverTest();
  void OnUpdate(const nlohmann::json& resource, const std::string& flag) final;
};
ObserverTest::ObserverTest() {}
void ObserverTest::OnUpdate(const nlohmann::json& resJson,
                            const std::string& flag) {
  OpenXLSX::XLDocument doc;
  doc.create("/home/xbrother/public/test.xlsx");
  auto sheet = doc.workbook().worksheet(doc.workbook().worksheetNames()[0]);
  int rowIndex = 1;

  // 0         1       3       4       5       6       9       10
  // A         B       D       E       F       G       J       K
  //设备名称  设备编码  信号点OID 值类型  测点SID 读写权限  设备类型  通信参数

  //导出资源表时,所有资源一定已经被加载并记录了映射表,如果没有就忽略
  for (std::size_t i = 0, groupSize = resJson.size(); i < groupSize; i++) {
    //如果有该设备类型,至少有一组测点和一个设备
    auto& resourceGroup = resJson[i];

    std::string deviceType = resourceGroup[0]["device_type"];

    for (std::size_t j = 1, count = resourceGroup.size(); j < count; j++) {
      //解析oid
      auto& deviceBaseInfo = resourceGroup[j];
      std::string device_id = deviceBaseInfo["device_id"];

      auto& deviceAttrInfo = deviceBaseInfo["attributes"];
      std::string rid = deviceBaseInfo["resource_id"];
      std::string deviceName = deviceAttrInfo["name"];

      std::string transfer = deviceAttrInfo["transfer"];

      {
        if (transfer[9] == 'C') {
          // transfer=ComTransfer;com=/dev/ttyS1时，替换为transfer=ComTransfer;com=com1
          std::string baseTrans = "transfer=ComTransfer;com=Com";
          transfer = transfer[35] == ';'
                         ? baseTrans + transfer[34]
                         : baseTrans + transfer[34] + transfer[35];

        } else {
          //提取需要的transfer参数(至多查找三次';')
          size_t pEnd, pLen;
          int pTagTime = 0;
          for (pEnd = 18, pLen = transfer.size(); pEnd < pLen; ++pEnd) {
            if (transfer[pEnd] == ';') {
              pTagTime++;
              if (pTagTime > 2) break;
            }
          }
          transfer = transfer.substr(0, pEnd);
        }
      }

      {
        rowIndex++;
        sheet.row(rowIndex).values() = {device_id, rid, deviceName, transfer};
      }

      //解析该设备的一组测点
      auto& spotArrayJson = resourceGroup[0]["data"];
      for (std::size_t si = 0, sn = spotArrayJson.size(); si < sn; si++) {
        //基本信息与设备相同
        auto& spotInfo = spotArrayJson[si];
        std::string mapID = spotInfo["map_ids"];

        std::string spotName = spotInfo["name"];
        //只有int系列类型被视为INTEGER，其余为DisplayString
        std::string value_type = spotInfo["value_type"];
        std::string access = spotInfo["access"];
        std::string _unit = spotInfo["unit"];
        std::string valueEnum = spotInfo["mapper"];

        {
          rowIndex++;
          sheet.row(rowIndex).values() = {mapID,  spotName, value_type,
                                          access, _unit,    valueEnum};
        }
      }
    }
  }

  doc.save();
  doc.close();
  cout << flag << "success" << endl;
}

int main() {
  SharedResourceManager::GetInstance().Attach(std::make_shared<ObserverTest>());
  std::string _time;
  // std::thread loopthread;
  while (true) {
    cin >> _time;
    cout << "saving" << std::to_string(std::time(nullptr)) << endl;
    // SharedResourceManager::GetInstance().UpdateResource("test", false);
    auto fn = []() {
      SharedResourceManager::GetInstance().UpdateResource("test", false);
    };
    // if (loopthread.joinable()) loopthread.join();
    std::thread update_thread(fn);
    update_thread.join();
  }
}