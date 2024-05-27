

#include "iec_61850_server.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>
#include <absl/strings/strip.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <exception>
#include <fstream>
#include <iostream>
#include <mutex>
#include <nlohmann/json.hpp>
#include <thread>

// #include "libiec61850/iec61850_dynamic_model.h"
using defer = std::shared_ptr<void>;

namespace xbrother {
namespace xboard {
void msleep(int ms) {
  std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}

// new begin
IecServer::IecServer() {
  m_run = false;
  importFlag = false;
  lastdevices = "";
  // boardflag = true;
  resourceManager = std::make_shared<IEC61850ResourceManager>();
  Info("loading server config file success");
}

IecServer::~IecServer() { Stop(); }

int IecServer::Init() {
  //读取cfg文件
  imodel = ConfigFileParser_createModelFromConfigFileEx(resourceManager->cfg->cfgPath.c_str());
  if (imodel == NULL) {
    Error("Error parsing config file!");
    return CONFIG_ERROR;
  }

  std::cout << "create model" << std::endl;
  //根据模型创建服务
  {
    std::lock_guard<std::mutex> guard(m_mutexServer);
    iserver = IedServer_create(imodel);
  }
  std::cout << "create server" << std::endl;

  resourceManager->setServerName(imodel->name);
  //解析xlsx映射表
  if (!resourceManager->ParseXlsx(resourceManager->cfg->xlsxPath)) {
    Info("parse datamap error!");
    return CONFIG_ERROR;
  }

  //初始化遥控
  if (!resourceManager->ref_resource_map[2].empty()) {
    for (auto par : resourceManager->ref_resource_map[2]) {
      if ((DataAttribute*)IedModel_getModelNodeByObjectReference(imodel, par.first.c_str()) !=
          NULL) {
        // Info("Init DataAtrribute {} success",par.first);
        DataObject* dataObject = (DataObject*)ModelNode_getParent(
            ModelNode_getParent(IedModel_getModelNodeByObjectReference(imodel, par.first.c_str())));
        {
          std::lock_guard<std::mutex> guard(m_mutexServer);
          IedServer_setControlHandler(iserver, dataObject,
                                      (ControlHandler)controlHandlerForBinaryOutput, dataObject);
        }
      } else {
        Error("reference {} does not exsit", par.first);
      }
    }
  }
  //初始化遥调
  if (!resourceManager->ref_resource_map[3].empty()) {
    for (auto par : resourceManager->ref_resource_map[3]) {
      if ((DataAttribute*)IedModel_getModelNodeByObjectReference(imodel, par.first.c_str()) !=
          NULL) {
        // Info("Init DataAtrribute {} success",par.first);
        DataObject* dataObject = (DataObject*)ModelNode_getParent(
            ModelNode_getParent(IedModel_getModelNodeByObjectReference(imodel, par.first.c_str())));
        DataAttribute* dataAttribute =
            (DataAttribute*)IedModel_getModelNodeByObjectReference(imodel, par.first.c_str());
        {
          std::lock_guard<std::mutex> guard(m_mutexServer);
          IedServer_handleWriteAccess(iserver, dataAttribute, writeAccessHandler, NULL);
        }
      } else {
        Error("reference {} does not exsit", par.first);
      }
    }
  }

  //设置文件服务
  {
    std::lock_guard<std::mutex> guard(m_mutexServer);
    mms_server = IedServer_getMmsServer(iserver);
    IedServer_setFilestoreBasepath(iserver, resourceManager->cfg->logPath.c_str());
    MmsServer_installFileAccessHandler(mms_server, fileAccessHandler, NULL);
    IedServer_setConnectionIndicationHandler(
        iserver, (IedConnectionIndicationHandler)connectionHandler, NULL);
  }
  return SUCCESS_X;
}

int IecServer::Start() {
  if (m_run) {
    Info("iec61850 server is already running");
    return SUCCESS_X;
  } else {
    //重新初始化配置
    int ret = Init();
    if (ret != SUCCESS_X) {
      Error("iec61850 north init failed!");
      return ret;
    }
    m_run = true;
    //运行
    {
      std::lock_guard<std::mutex> guard(m_mutexServer);
      IedServer_start(iserver, std::stoi(resourceManager->cfg->TCPport));
      if (!IedServer_isRunning(iserver)) {
        Error("Starting server failed!");
        return NORTH_START_ERROR;
      }
    }
    Info("start server success");
    m_threadRun = std::thread(&IecServer::Run, this);
    m_threadMonit = std::thread(&IecServer::Moniter, this);
    //开启成功导入标志位置为false
    setImportFlag(false);
    return SUCCESS_X;
  }
}

void IecServer::Stop() {
  if (m_run) {
    m_run = false;
    if (m_threadRun.joinable()) m_threadRun.join();
    if (m_threadMonit.joinable())
      m_threadMonit.join();
    if (m_threadNotify.joinable())
      m_threadNotify.join();
    {
      std::lock_guard<std::mutex> guard(m_mutexServer);
      IedServer_stop(iserver);
      IedServer_destroy(iserver);
    }
    IedModel_destroy(imodel);

    resourceManager->cleanData();
    Info("iec61850 north server stop");
  } else {
    Info("iec61850 north server already stop");
  }
}

void IecServer::Run() {
  Info("start thread {}", m_run);
  while (m_run) {
    msleep(600);
    if (spotlist.size() > 0) {
      ProccessSpotValue();
    }
  }
  Info("thread stop");
}

void IecServer::Moniter() {
  Info("start monit boards");
  Info("   !!!!!!!!!!!!!!!!!!!!!!!!   ");
  long long int count = 0;
  while (m_run) {
    std::this_thread::sleep_for(500ms);
    count = (count + 1) % 1000;
    // int flag = 0;
    if (count % 40 == 0) {
      {
        std::lock_guard<std::mutex> guard(m_mutexServer);
        if (IedServer_getNumberOfOpenConnections(iserver) <= 0) {
          //设备在采则停止，已停止则跳过
          std::lock_guard<std::mutex> guard(monitDevicesMutex);
          if (!GetBoardStatus(monitDevices, false)) {
            ControlMonitBoards(monitDevices, false);
            // boardflag = false;
          }
        } else {
          std::lock_guard<std::mutex> guard(monitDevicesMutex);
          if (!GetBoardStatus(monitDevices, true)) {
            //设备停止则开启
            Info(" ****** ControlMonitBoards  true  ****** ");
            ControlMonitBoards(monitDevices, true);
            // boardflag = true;
          }
        }
      }
    }
  }
}

void IecServer::PushValue(std::shared_ptr<SpotValue> header,
                          std::shared_ptr<std::vector<SpotValue>> body) {
  if (GetServerStatus()) {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (header->status == XbrotherStatus::CommunicationError || header->status == XbrotherStatus::StopCollect) {
      //采集中断或停止时推0值
      for (uint i = 0; i < body->size(); i++) {
        body->at(i).value = "0";
      }
    } else {
      for (uint i = 0; i < body->size(); i++) spotlist.emplace_back(body->at(i));
    }

    spotlist.emplace_back(SpotValue(header->standard_id, header->id, header->resource_id,
                                    header->value, header->status, header->timestamp));
  }
}

void IecServer::ProccessSpotValue() {
  if (spotlist.size() > 10000) {
    spotlist.clear();
    return;
  }
  std::lock_guard<std::mutex> lock(m_mutex);
  for (SpotValue data : spotlist) {
    std::string m_resource_id = data.resource_id;
    std::string m_value = data.value;
    //遥测map中查找
    std::vector<std::string> m_vec;
    auto ref = resourceManager->resource_ref_map[0].find(m_resource_id);
    auto ref_1 = resourceManager->resource_ref_map[1].find(m_resource_id);
    if (ref != resourceManager->resource_ref_map[0].end()) {
      if (m_value != "-") {
        m_vec = ref->second;
        for (auto m_reference : m_vec) {
          updateYC(m_reference, m_value);
        }
      }
    } else if (ref_1 != resourceManager->resource_ref_map[1].end()) {
      //遥信map中查找
      m_vec.clear();
      bool val_bool;
      if (m_value != "-") {
        try {
          if (std::stoi(m_value) > 0) {
            val_bool = true;
          } else
            val_bool = false;
        } catch (const std::exception& e) {
          std::cerr << e.what() << '\n';
          Info("stoi error :{}, resourceID:{} value:{}", e.what(), m_resource_id, m_value);
          break;
        }

        m_vec = ref_1->second;

        for (auto& m_reference : m_vec) {
          auto val_symbol = resourceManager->ref_symbol_map.find(m_reference);

          if (val_symbol != resourceManager->ref_symbol_map.end()) {
            if ((DataAttribute*)IedModel_getModelNodeByObjectReference(imodel, m_reference.c_str()) != NULL) {
              ModelNode* modelNode = IedModel_getModelNodeByObjectReference(imodel, m_reference.c_str());
              {
                std::lock_guard<std::mutex> guard(m_mutexServer);
                MmsValue* mmsvalue = IedServer_getAttributeValue(iserver, (DataAttribute*)modelNode);

                if (MmsValue_getType(mmsvalue) != MmsType::MMS_BOOLEAN) {
                  //如果是int或float直接更新
                  updateYX(m_reference, m_value);
                  continue;
                }
              }
            }

            bool tem_bool = val_bool;
            if (val_symbol->second == true) {
              tem_bool = !tem_bool;
            }
            updateYX(m_reference, tem_bool);

            //更新关联量
            auto linked_ref = resourceManager->ref_link_map.find(m_reference);
            auto linked_model = resourceManager->link_model_map.find(m_reference);
            if (linked_ref != resourceManager->ref_link_map.end() &&
                linked_model != resourceManager->link_model_map.end() &&
                linked_ref->second.empty() == false) {
              if (linked_model->second == "11")
                updateYX(linked_ref->second, tem_bool);
              else if (linked_model->second == "01" && tem_bool == true)
                updateYX(linked_ref->second, tem_bool);
              else if (linked_model->second == "10" && tem_bool == false)
                updateYX(linked_ref->second, tem_bool);
            }
          }
        }
      }
    }
  }
  spotlist.clear();
}

bool IecServer::updateYC(const std::string& ref, const std::string& value) {
  MmsValue* mms_value = nullptr;
  defer _{nullptr, [&](...) {
            if (mms_value != nullptr) {
              MmsValue_delete(mms_value);
              mms_value = nullptr;
            }
          }};
  if ((DataAttribute*)IedModel_getModelNodeByObjectReference(imodel, ref.c_str()) != NULL) {
    ModelNode* modelNode = IedModel_getModelNodeByObjectReference(imodel, ref.c_str());
    DataAttribute* dataAttribute_t = (DataAttribute*)ModelNode_getChild(
        ModelNode_getParent(ModelNode_getParent(modelNode)), "t");
    if (dataAttribute_t == nullptr) {
      dataAttribute_t = (DataAttribute*)ModelNode_getChild(ModelNode_getParent(modelNode), "t");
    }
    defer _{nullptr, [&](...) {
              if (modelNode != nullptr)
                modelNode = nullptr;
              if (dataAttribute_t != nullptr)
                dataAttribute_t = nullptr;
            }};

    if (ref.back() == 'i' || ref.find("stVal") != std::string::npos) {
      int64_t val = std::strtoll(value.c_str(), NULL, 10);
      mms_value = MmsValue_newIntegerFromInt64(val);
      {
        std::lock_guard<std::mutex> guard(m_mutexServer);
        IedServer_lockDataModel(iserver);
        if (dataAttribute_t != nullptr)
          IedServer_updateUTCTimeAttributeValue(iserver, dataAttribute_t, Hal_getTimeInMs());
        IedServer_updateAttributeValue(iserver, (DataAttribute*)modelNode, mms_value);
        IedServer_unlockDataModel(iserver);
      }

    } else if (ref.back() == 'f') {
      float val = std::stof(value);
      {
        std::lock_guard<std::mutex> guard(m_mutexServer);
        IedServer_lockDataModel(iserver);
        mms_value = MmsValue_newFloat(val);
        IedServer_updateUTCTimeAttributeValue(iserver, dataAttribute_t, Hal_getTimeInMs());
        IedServer_updateAttributeValue(iserver, (DataAttribute*)modelNode, mms_value);
        IedServer_unlockDataModel(iserver);
      }
    } else if (ref.back() == 'd') {
      mms_value = MmsValue_newVisibleString(value.c_str());
      {
        std::lock_guard<std::mutex> guard(m_mutexServer);
        IedServer_lockDataModel(iserver);
        IedServer_updateAttributeValue(iserver, (DataAttribute*)modelNode, mms_value);
        IedServer_unlockDataModel(iserver);
      }
    } else {
      Debug("undefined format: {} ", ref);
      return false;
    }
    Debug("update : ref: {} value: {} successed", ref, value);
  } else {
    Debug("do not find {} !", ref);
    return false;
  }
  return true;
}

bool IecServer::updateYX(const std::string& ref, bool val_bool) {
  MmsValue* bool_value = MmsValue_newBoolean(val_bool);
  defer _{nullptr, [&](...) {
            if (bool_value != nullptr) {
              MmsValue_delete(bool_value);
              bool_value = nullptr;
            }
          }};
  if ((DataAttribute*)IedModel_getModelNodeByObjectReference(imodel, ref.c_str()) != NULL) {
    ModelNode* modelNode = IedModel_getModelNodeByObjectReference(imodel, ref.c_str());
    DataAttribute* dataAttribute_t =
        (DataAttribute*)ModelNode_getChild(ModelNode_getParent(modelNode), "t");
    defer _{nullptr, [&](...) {
              modelNode = nullptr;
              dataAttribute_t = nullptr;
            }};
    {
      std::lock_guard<std::mutex> guard(m_mutexServer);
      IedServer_lockDataModel(iserver);
      IedServer_updateUTCTimeAttributeValue(iserver, dataAttribute_t, Hal_getTimeInMs());

      IedServer_updateAttributeValue(iserver, (DataAttribute*)modelNode, bool_value);
      IedServer_unlockDataModel(iserver);
    }
  } else {
    Info("donot find {} in model", ref);
    return false;
  }
  return true;
}

bool IecServer::updateYX(const std::string& ref, const std::string& val) {
  MmsValue* update_value = nullptr;
  defer _{nullptr, [&](...) {
            if (update_value != nullptr) {
              MmsValue_delete(update_value);
              update_value = nullptr;
            }
          }};
  if ((DataAttribute*)IedModel_getModelNodeByObjectReference(imodel, ref.c_str()) != NULL) {
    ModelNode* modelNode = IedModel_getModelNodeByObjectReference(imodel, ref.c_str());

      std::lock_guard<std::mutex> guard(m_mutexServer);
      MmsValue* mmsvalue = IedServer_getAttributeValue(iserver, (DataAttribute*)modelNode);

    switch (MmsValue_getType(mmsvalue)) {
      case MmsType::MMS_INTEGER: {
        int32_t value = std::stoi(val);
        update_value = MmsValue_newIntegerFromInt32(value);
        {
          std::lock_guard<std::mutex> guard(m_mutexServer);
          IedServer_lockDataModel(iserver);
          IedServer_updateAttributeValue(iserver, (DataAttribute*)modelNode, update_value);
          IedServer_unlockDataModel(iserver);
        }
        break;
      }
      case MmsType::MMS_FLOAT: {
        int32_t value = std::stof(val);
        update_value = MmsValue_newFloat(value);
        {
          std::lock_guard<std::mutex> guard(m_mutexServer);
          IedServer_lockDataModel(iserver);
          IedServer_updateAttributeValue(iserver, (DataAttribute*)modelNode, update_value);
          IedServer_unlockDataModel(iserver);
        }
        break;
      }
      default:
        Info("{} error valuetype :{}", ref, std::string(MmsValue_getTypeString(mmsvalue)));
        return false;
        break;
    }

    DataAttribute* dataAttribute_t =
        (DataAttribute*)ModelNode_getChild(ModelNode_getParent(modelNode), "t");
    defer _{nullptr, [&](...) {
              modelNode = nullptr;
              dataAttribute_t = nullptr;
            }};
    {
      std::lock_guard<std::mutex> guard(m_mutexServer);
      IedServer_lockDataModel(iserver);
      IedServer_updateUTCTimeAttributeValue(iserver, dataAttribute_t, Hal_getTimeInMs());
      IedServer_unlockDataModel(iserver);
    }
  } else {
    Info("模型中没有{}", ref);
    return false;
  }
  Debug("update : ref: {} value: {} successed", ref, val);
  return true;
}

bool IecServer::GetServerStatus() { return m_run; }

void IecServer::setPort(int port) { resourceManager->cfg->TCPport = std::to_string(port); }
void IecServer::setFileServicePath(const std::string fileLogPath) {
  resourceManager->cfg->logPath = fileLogPath;
}

std::string IecServer::getCfgFilePath() { return resourceManager->cfg->cfgPath; }
// std::string IecServer::getCfgFileName() {
//   std::filesystem::path cfgPath(resourceManager->cfg->cfgPath);
//   std::string name = cfgPath.filename().string();
//   return name;
// }
std::string IecServer::getDataMapFilePath() { return resourceManager->cfg->xlsxPath; }
// std::string IecServer::getDataMapFileName() {
//   std::filesystem::path dataMapPath(resourceManager->cfg->xlsxPath);
//   std::string name = dataMapPath.filename().string();
//   return name;
// }
std::string IecServer::getTemCfgPath() { return resourceManager->cfg->temCfgPath; }
std::string IecServer::getTemDataMapPath() { return resourceManager->cfg->temXlsxPath; }

int IecServer::getPort() {
  return std::stoi(resourceManager->cfg->TCPport);
}

std::string IecServer::getFileServicePath() { return resourceManager->cfg->logPath; }
void IecServer::setImportFlag(bool flag) {
  importFlag = flag;
}
bool IecServer::getImportFlag() {
  return importFlag;
}
bool IecServer::checkDataMapImport(std::string& result) {
  if (IEC61850ResourceManager::checkDataMap(resourceManager->cfg->temXlsxPath)) {
    return true;
  } else {
    result += "映射文件格式错误";
    return false;
  }
}

bool IecServer::checkCfgModelImport(std::string& result) {
  bool ret = checkCfgModel(resourceManager->cfg->temCfgPath);
  if (!ret) {
    result += "模型文件解析错误";
    return false;
  }
  return true;
}

bool IecServer::checkCfgModel(const std::string& path) {
  IedModel* model = ConfigFileParser_createModelFromConfigFileEx(path.c_str());
  if (model == nullptr) {
    return false;
  } else {
    IedModel_destroy(model);
    model = nullptr;
    return true;
  }
}

void IecServer::moveTemCfgModel() {
  std::string command = "mv " + getTemCfgPath() + " " + getCfgFilePath();
  system(command.c_str());
}
void IecServer::moveTemDataMap() {
  std::string command = "mv " + getTemDataMapPath() + " " + getDataMapFilePath();
  system(command.c_str());
}
void IecServer::cleanTemFile() {
  unlink(getTemCfgPath().c_str());
  unlink(getTemDataMapPath().c_str());
}
bool IecServer::checkFileExists(const std::string& path) {
  FILE* file = fopen(path.c_str(), "r");
  if (file != NULL) {
    fclose(file);
    return true;
  } else
    return false;
}

void IecServer::SetMonitDevices(const std::string& devices) {
  if (lastdevices == devices) {
    return;
  } else {
    lastdevices = devices;
    std::vector<std::string> temDevices;
    {
      std::lock_guard<std::mutex> guard(monitDevicesMutex);
      temDevices = monitDevices;
      monitDevices.clear();
      monitDevices = absl::StrSplit(devices, absl::ByAnyChar(","));
      // boardflag = true;
    }
    //将之前监控的设备都开启
    ControlMonitBoards(temDevices, true);
  }
}

std::vector<std::string>& IecServer::GetMonitDevices() {
  return monitDevices;
}

void IecServer::ControlMonitBoards(const std::vector<std::string>& boards, int status) {
  if (boards.empty()) {
    return;
  }
  nlohmann::json request;
  nlohmann::json resource_id = nlohmann::json::array();
  for (auto& boardID : boards) {
    resource_id.push_back(boardID);
  }
  request["resource_id"] = resource_id;
  request["is_collect"] = status;
  std::string reqStr = request.dump();
  notifyToXboard(HTTP_METHOD::HTTP_POST, "/status", reqStr);

  Info("control boards: {} , status: {}", lastdevices, status);
}

bool IecServer::GetBoardStatus(const std::vector<std::string>& boards, bool expectStatus) {
  if (boards.empty()) {
    return false;
  }
  std::string url = "http://127.0.0.1:6100/status?resource_id=";
  for (auto& boardid : boards) {
    url = url + boardid + ",";
  }
  if (!boards.empty() && url.back() == ',') {
    url.erase(url.length() - 1);
  }
  bool res = true;
  auto cli = cinatra::client_factory::instance().new_client();
  auto response = cli->get(url);
  cli->close();
  if (response.status != 200) {
    Debug("get board status failed");
    return false;
  } else {
    nlohmann::json jsonResp = nlohmann::json::parse(response.resp_body);
    if (jsonResp.contains("data")) {
      nlohmann::json data = jsonResp["data"];
      for (size_t i = 0; i < data.size(); i++) {
        nlohmann::json boardJson = data[i];
        if (boardJson.contains("is_collect")) {
          bool sts = boardJson["is_collect"];
          if (sts != expectStatus) {
            res = false;
            break;
          }
        }
      }
    } else {
      res = false;
    }
    return res;
  }
}

void IecServer::notifyToXboard(HTTP_METHOD method, const string& uri, const string& data) {
  auto fn = [=]() {
    cinatra::http_method mtd = cinatra::http_method::GET;
    switch (method) {
      case HTTP_GET:
        mtd = cinatra::http_method::GET;
        break;
      case HTTP_POST:
        mtd = cinatra::http_method::POST;
        break;
      case HTTP_PUT:
        mtd = cinatra::http_method::PUT;
        break;
      case HTTP_DELETE:
        mtd = cinatra::http_method::DEL;
        break;
    }

    auto uri_new = "http://127.0.0.1:" + std::to_string(6100) + uri;
    auto cli = cinatra::client_factory::instance().new_client();
    auto res_data = cli->request(mtd, uri_new, cinatra::req_content_type::json, 15, data);
    if (res_data.status != 200) {
      Error("notifyToXboard control board status fail");
    }
    cli->close();
  };
  Info("   $$$$$$$$$$$$$$$$$$$$$$$$$$$   ");
  Info("   execute notifyToXboards func  ");

  thread t1(fn);
  if (m_threadNotify.joinable())
    m_threadNotify.join();
  m_threadNotify.swap(t1);
}

ControlHandlerResult IecServer::controlHandlerForBinaryOutput(
    ControlAction action, void* parameter, MmsValue* value, bool test) {
  Info("control handler called");
  Info("  ctlNum: {}", ControlAction_getCtlNum(action));

  ClientConnection clientCon = ControlAction_getClientConnection(action);

  if (clientCon) {
    Info("Control from client {}", ClientConnection_getPeerAddress(clientCon));
  } else {
    Info("clientCon == NULL!");
  }

  if (parameter != NULL) {
    std::string val_str = "";
    if (MmsValue_getType(value) == MMS_BOOLEAN) {
      if (MmsValue_getBoolean(value) == true) {
        val_str = "1";
      } else {
        val_str = "0";
      }
    } else if (MmsValue_getType(value) == MMS_INTEGER) {
      val_str = std::to_string(MmsValue_toInt32(value));
    }
    DataAttribute* dataAttribute =
        (DataAttribute*)ModelNode_getChild((ModelNode*)parameter, "stVal");
    ModelNode* modelNode = ModelNode_getChild(
        ModelNode_getChild((ModelNode*)parameter, "Oper"), "ctlVal");
    auto rid =
        IecServer::GetInstance().resourceManager->ref_resource_map[2].find(
            ModelNode_getObjectReference(modelNode, NULL));
    if (rid !=
        IecServer::GetInstance().resourceManager->ref_resource_map[2].end()) {
      int res = IecCenter::GetInstance().Control(rid->second, val_str);
      Info("Control {}  {}result {}", rid->second, val_str, res);
      if (res == 0) {
        return CONTROL_RESULT_OK;
      } else {
        Info("Control {} failed", rid->second);
        return CONTROL_RESULT_FAILED;
      }
      return CONTROL_RESULT_OK;
    }
  } else {
    return CONTROL_RESULT_FAILED;
  }

  return CONTROL_RESULT_OK;
}

MmsDataAccessError IecServer::writeAccessHandler(DataAttribute* dataAttribute, MmsValue* value, ClientConnection connection, void* parameter) {
  Info("write handler called");
  std::string val_str = "";
  if (MmsValue_getType(value) == MMS_FLOAT) {
    float val_f = MmsValue_toFloat(value);
    val_str = std::to_string(val_f);
  } else if (MmsValue_getType(value) == MMS_STRING || MmsValue_getType(value) == MMS_VISIBLE_STRING) {
    val_str = MmsValue_toString(value);
  } else if (MmsValue_getType(value) == MMS_INTEGER) {
    int64_t val_i = MmsValue_toInt64(value);
    val_str = std::to_string(val_i);
  }
  ModelNode* modelNode = (ModelNode*)dataAttribute;
  std::string ref_str = ModelNode_getObjectReference(modelNode, NULL);
  auto rid =
      IecServer::GetInstance().resourceManager->ref_resource_map[3].find(
          ref_str);
  if (rid != IecServer::GetInstance()
                 .resourceManager->ref_resource_map[3]
                 .end()) {
    int res = IecCenter::GetInstance().Control(rid->second, val_str);
    Info("Control {}  {}result {}", rid->second, val_str, res);
    if (res == 0) {
      return DATA_ACCESS_ERROR_SUCCESS;
    } else {
      Info("Control {} failed", rid->second);
      return DATA_ACCESS_ERROR_OBJECT_VALUE_INVALID;
    }
  } else {
    return DATA_ACCESS_ERROR_OBJECT_VALUE_INVALID;
  }
}

void IecServer::connectionHandler(IedServer self, ClientConnection connection, bool connected, void* parameter) {
  if (connected)
    Info("Connection opened");
  else
    Info("Connection closed");
}

MmsError IecServer::fileAccessHandler(void* parameter, MmsServerConnection connection, MmsFileServiceType service,
                                      const char* localFilename, const char* otherFilename) {
  Info("fileAccessHandler: service = {}, local-file: {} other-file: {}", service, localFilename, otherFilename);

  /* Don't allow client to rename files */
  if (service == MMS_FILE_ACCESS_TYPE_RENAME)
    return MMS_ERROR_FILE_FILE_ACCESS_DENIED;

  /* Don't allow client to delete file "IEDSERVER.BIN" */
  if (service == MMS_FILE_ACCESS_TYPE_DELETE) {
    if (strcmp(localFilename, "IEDSERVER.BIN") == 0)
      return MMS_ERROR_FILE_FILE_ACCESS_DENIED;
  }

  /* allow all other accesses */
  return MMS_ERROR_NONE;
}

}  // namespace xboard
}  // namespace xbrother
