#include <cinatra.hpp>
#include <iostream>
#include <nlohmann/json.hpp>
#include <string>
using namespace std;

//创建设备接口，需要在xweb注释掉身份认证
void createDevice(int batch, int& index, string newDeviceApi) {
  nlohmann::json deviceList = nlohmann::json::array();
  for (int i = 1; i < 6; i++) {
    nlohmann::json device;
    device["device_type"] = "2.5.14.1.1.1.3";
    device["name"] = to_string(index) + "号设备";
    device["protocol"] = "protocol=modbusRTU;addr=" + to_string(i);
    device["transfer"] = "transfer=TcpTransfer;ip=192.168.33.207;port=2100" +
                         to_string(batch) + ";timeout=5000";
    device["limit_interval"] = 1000;
    device["device_id"] = to_string(index) + "号设备";
    device["status_rule"] = "status_rule=1;param=5";
    deviceList.push_back(device);
    index++;
  }
  nlohmann::json newDeviceRequest;
  newDeviceRequest["devices"] = deviceList;
  auto cli = cinatra::client_factory::instance().new_client();
  cinatra::response_data resp =
      cli->post(newDeviceApi, newDeviceRequest.dump());
  cout << resp.status << endl;
}

int main() {
  int batchSize = 0;
  int index = 1;
  string newDeviceApi = "http://192.168.55.242/api/v3/project/device/new";
  cout << "请输入设备起始编号" << endl;
  cin >> index;
  cout << "请输入端口数量(每个端口5个设备)" << endl;
  cin >> batchSize;
  for (int i = 0; i < batchSize; i++) {
    createDevice(i, index, newDeviceApi);
  }
}