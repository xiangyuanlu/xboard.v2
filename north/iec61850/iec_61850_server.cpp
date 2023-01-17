

#include <algorithm>
#include <chrono>
#include <exception>
#include <iostream>
#include <thread>
#include <fstream>
#include <cstring>
#include <mutex>
#include "iec_61850_server.h"

namespace xbrother {
namespace xboard {
void msleep(int ms) {
  std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}

// new begin
IecServer::IecServer(){
  m_run = false;
  resourceManager = std::make_shared<IEC61850ResourceManager>();
  //   std::string configFile =
  // #if defined(__x86_64)
  //       "/home/xbrother/projects/au02/X86_DEBUG/xtemplate/norths/iec61850/"
  //       "north_iec61850.json";
  // #else
  //       "/xbrother/app/xtemplate/norths/iec61850/north_iec61850.json";
  // #endif
  //   if (Loadconfig(configFile)) {
  //     xlsx_path = cfg->xlsx_path;
  //     cfg_path = cfg->cfg_path;
  //     log_path = cfg->log_path;
  //     tcpPort = std::stoi(cfg->TCPport);
  //   }
  //   //初始化映射表
  //   ref_resource_map =
  //   std::vector<std::unordered_map<std::string,std::string>>();
  //   resource_ref_map =
  //   std::vector<std::map<std::string,std::vector<std::string>>>();
  //   ref_symbol_map = std::unordered_map<std::string,bool>();
  //   ref_link_map = std::unordered_map<std::string,std::string>();
  //   link_model_map=std::unordered_map<std::string,std::string>();
  Info("loading server config file success");
  std::cout<<"loading server config file success"<<std::endl;
}

IecServer::~IecServer() { Stop(); }

bool IecServer::Init() {
  //读取cfg文件
  imodel = ConfigFileParser_createModelFromConfigFileEx(
      resourceManager->cfg->cfg_path.c_str());
  if(imodel==NULL){
    Error("Error parsing config flie!");
    return false;
  }
   std::cout<<"create model"<<std::endl;
  //根据模型创建服务
  iserver=IedServer_create(imodel);
  std::cout<<"create server"<<std::endl;

  resourceManager->setServerName(imodel->name);
  //解析xlsx映射表
  if (!resourceManager->ParseXlsx(resourceManager->cfg->xlsx_path)) {
    Error("parse xlsx error");
  }

  //初始化遥控
  if (!resourceManager->ref_resource_map[2].empty()) {
    for (auto par : resourceManager->ref_resource_map[2]) {
      if ((DataAttribute*)IedModel_getModelNodeByObjectReference(
              imodel, par.first.c_str()) != NULL) {
        // Info("Init DataAtrribute {} success",par.first);
        DataObject* dataObject = (DataObject*)ModelNode_getParent(
            ModelNode_getParent(IedModel_getModelNodeByObjectReference(
                imodel, par.first.c_str())));
        IedServer_setControlHandler(
            iserver, dataObject, (ControlHandler)controlHandlerForBinaryOutput,
            dataObject);
      } else {
        Error("reference {} does not exsit", par.first);
      }
    }
  }
  //初始化遥调
  if (!resourceManager->ref_resource_map[3].empty()) {
    for (auto par : resourceManager->ref_resource_map[3]) {
      if ((DataAttribute*)IedModel_getModelNodeByObjectReference(
              imodel, par.first.c_str()) != NULL) {
        // Info("Init DataAtrribute {} success",par.first);
        DataObject* dataObject = (DataObject*)ModelNode_getParent(
            ModelNode_getParent(IedModel_getModelNodeByObjectReference(
                imodel, par.first.c_str())));
        DataAttribute* dataAttribute =
            (DataAttribute*)IedModel_getModelNodeByObjectReference(
                imodel, par.first.c_str());
        IedServer_handleWriteAccess(iserver, dataAttribute, writeAccessHandler,
                                    NULL);
      } else {
        Error("reference {} does not exsit", par.first);
      }
    }
  }
  //设置文件服务
  mms_server=IedServer_getMmsServer(iserver);
  IedServer_setFilestoreBasepath(iserver,
                                 resourceManager->cfg->log_path.c_str());
  MmsServer_installFileAccessHandler(mms_server,fileAccessHandler,NULL);
  IedServer_setConnectionIndicationHandler(
      iserver, (IedConnectionIndicationHandler)connectionHandler, NULL);
  return true;
}

int IecServer::Start() {
  if (m_run) {
    Info("iec61850 server is already running");
    return SUCCESS_X;
  } else {
    //初始化配置
    Init();
    std::lock_guard<std::mutex> lock(m_mutex);
    m_run = true;
    //运行
    IedServer_start(iserver, std::stoi(resourceManager->cfg->TCPport));
    if (!IedServer_isRunning(iserver)) {
      Error("Starting server failed!");
      return NORTH_START_ERROR;
    }
    Info("start server success");
    m_threadRun = std::thread(&IecServer::Run, this);
    m_threadRun.detach();
    return SUCCESS_X;
  }
}

void IecServer::Stop() {
  std::lock_guard<std::mutex> lock(m_mutex);
  if (m_run) {
    m_run = false;
    IedServer_stop(iserver);
    IedServer_destroy(iserver);
    IedModel_destroy(imodel);
    Info("iec61850 north server stop");
    std::cout << "iec61850 north server stop" << std::endl;
  } else {
    Info("iec61850 north server already stop");
  }
}

void IecServer::Run() {
  Info("start thread {}",m_run);
  while (m_run) {
	msleep(100);
    if(spotlist.size() > 0) {
		ProccessSpotValue();
    }
  }
}

void IecServer::PushValue(const std::list<SpotValue>& s_list) {
    if (iserver!=NULL) {
      std::lock_guard<std::mutex>lock(m_mutex);
	  for(SpotValue spotvalue:s_list){
		  spotlist.emplace_back(spotvalue);
	  }
    } else {
      Info("load value failed,server is null\n");
    }
}

void IecServer::ProccessSpotValue() {
    if (spotlist.size() > 10000) {
		spotlist.clear();
		return;
	}


    std::lock_guard<std::mutex>lock(m_mutex);

	for(SpotValue data:spotlist){
		std::string m_resource_id=data.resource_id;
		std::string m_value=data.value;


		//遥测map中查找
		std::vector<std::string> m_vec;
                auto ref =
                    resourceManager->resource_ref_map[0].find(m_resource_id);
                auto ref_1 =
                    resourceManager->resource_ref_map[1].find(m_resource_id);
                if (ref != resourceManager->resource_ref_map[0].end()) {
                  if (m_value != "-") {
                    m_vec = ref->second;
                    for (auto m_reference : m_vec) {
                      updataYC(m_reference, m_value);
                    }
                  }
                } else if (ref_1 !=
                           resourceManager->resource_ref_map[1].end()) {
                  //遥信map中查找
                  m_vec.clear();
                  bool val_bool;
                  if (m_value != "-") {
                    if (std::stoi(m_value) > 0) {
                      val_bool = true;
                    } else
                      val_bool = false;

                    m_vec = ref_1->second;

                    for (auto& m_reference : m_vec) {
                      auto val_symbol =
                          resourceManager->ref_symbol_map.find(m_reference);

                      if (val_symbol != resourceManager->ref_symbol_map.end()) {
                        bool tem_bool = val_bool;
                        if (val_symbol->second == true) {
                          tem_bool = !tem_bool;
                        }
                        updataYX(m_reference, tem_bool);

                        //更新关联量
                        auto linked_ref =
                            resourceManager->ref_link_map.find(m_reference);
                        auto linked_model =
                            resourceManager->link_model_map.find(m_reference);
                        if (linked_ref != resourceManager->ref_link_map.end() &&
                            linked_model !=
                                resourceManager->link_model_map.end() &&
                            linked_ref->second.empty() == false) {
                          if (linked_model->second == "11") {
                            updataYX(linked_ref->second, tem_bool);
                          } else if (linked_model->second == "01") {
                            if (tem_bool == true) {
                              updataYX(linked_ref->second, tem_bool);
                            }
                          } else if (linked_model->second == "10") {
                            if (tem_bool == false) {
                              updataYX(linked_ref->second, tem_bool);
                            }
                          }
                        }
                      }
                    }
                  }
                }
        }
	spotlist.clear();
}

bool IecServer::updataYC(const std::string& ref,const std::string& value){
	MmsValue *mms_value;
	if ((DataAttribute*)IedModel_getModelNodeByObjectReference(imodel, ref.c_str()) != NULL){
		ModelNode* modelNode =IedModel_getModelNodeByObjectReference(imodel, ref.c_str());
		DataAttribute* dataAttribute_t=(DataAttribute*)ModelNode_getChild(ModelNode_getParent(ModelNode_getParent(modelNode)),"t");

		if(ref.back()=='i'){
			int64_t val=std::strtoll(value.c_str(),NULL,10);
			mms_value=MmsValue_newIntegerFromInt64(val);
			IedServer_lockDataModel(iserver);
			IedServer_updateUTCTimeAttributeValue(iserver,dataAttribute_t,Hal_getTimeInMs());
			IedServer_updateAttributeValue(iserver, (DataAttribute*)modelNode, mms_value);
			IedServer_unlockDataModel(iserver);
			std::cout<<"ref:  "<<ref<<"   mms_value:   "<<MmsValue_toInt64(mms_value)<<std::endl;
		}else if(ref.back()=='f'){
			float val=std::stof(value);
			mms_value=MmsValue_newFloat(val);

			IedServer_lockDataModel(iserver);
			IedServer_updateUTCTimeAttributeValue(iserver,dataAttribute_t,Hal_getTimeInMs());
			IedServer_updateAttributeValue(iserver, (DataAttribute*)modelNode, mms_value);
			IedServer_unlockDataModel(iserver);

		}else if(ref.back()=='d'){
			mms_value=MmsValue_newVisibleString(value.c_str());

			IedServer_lockDataModel(iserver);
			IedServer_updateAttributeValue(iserver, (DataAttribute*)modelNode, mms_value);
			IedServer_unlockDataModel(iserver);
		}
		Info("updata : ref: {} value: {} successed",ref,value);
	}else{
		Info("do not find {} !",ref);
		return false;
	}
	return true;
}


bool IecServer::updataYX(const std::string& ref,bool val_bool){
	MmsValue *bool_value=MmsValue_newBoolean(val_bool);
	if ((DataAttribute*)IedModel_getModelNodeByObjectReference(imodel, ref.c_str()) != NULL){
		ModelNode* modelNode=IedModel_getModelNodeByObjectReference(imodel, ref.c_str());
		DataAttribute* dataAttribute_t=(DataAttribute*)ModelNode_getChild(ModelNode_getParent(modelNode),"t");
		IedServer_lockDataModel(iserver);
		IedServer_updateUTCTimeAttributeValue(iserver,dataAttribute_t,Hal_getTimeInMs());
		IedServer_updateAttributeValue(iserver, (DataAttribute*)modelNode, bool_value);
		IedServer_unlockDataModel(iserver);
	}else{
		Info("模型中没有{}",ref);
		return false;
	}
	return true;
}

bool IecServer::GetServerStatus() {
  std::lock_guard<std::mutex> lock(m_mutex);
  return m_run;
}

void IecServer::setPort(int port) { resourceManager->cfg->TCPport = std::to_string(port); }
void IecServer::setFileServicePath(const std::string fileLogPath) {
  resourceManager->cfg->log_path = fileLogPath;
}

std::string IecServer::getCfgFilePath() {
  return resourceManager->cfg->cfg_path;
}
std::string IecServer::getDataMapFilePath() {
  return resourceManager->cfg->xlsx_path;
}

// bool IecServer::Loadconfig(const std::string& config_file){
// 	cfg = std::make_shared<Iecconfig>();
// 	std::string file=config_file;
//         try {
//           xpack::json::decode_file(file, *cfg);
//         } catch (const std::exception e) {
//           Info("iec61850 north parse config file failed!");
//           return false;
//         }
//         return true;
// }
// bool IecServer::ParseXlsx(const std::string& filepath){
// 	try{
// 		OpenXLSX::XLDocument doc;
// 		std::unordered_map<std::string,std::string> reference =
// std::unordered_map<std::string,std::string>();
// 		std::map<std::string,std::vector<std::string>> u_reference =
// std::map<std::string,std::vector<std::string>>(); 		doc.open(filepath); 		if
// (doc.workbook().sheetExists("YC")) { 			auto sheet =
// doc.workbook().worksheet("YC");
// 			//读取遥测表
// 			if(readSheet(sheet)){
// 				Info("read sheet YC successed");
// 			}else{
// 				Info("read sheet YC failed");
// 			}
// 		}
// 		if (doc.workbook().sheetExists("YX")) {
// 			auto sheet = doc.workbook().worksheet("YX");
// 			if(readSheet(sheet)){
// 				Info("read sheet YX successed");
// 			}else{
// 				Info("read sheet YX failed");
// 			}

// 			for(auto iter =
// (++sheet.rows().begin());iter!=sheet.rows().end();iter++){ 				auto valList =
// std::vector<OpenXLSX::XLCellValue>(iter->values());
// 				ref_symbol_map.emplace(MakeString(valList[4]),valList[8]);
// //DA的引用和是否取反存入map
// 				ref_link_map.emplace(MakeString(valList[4]),MakeString(valList[9]));
// //DA的引用和关联引用存入map
// 				link_model_map.emplace(MakeString(valList[4]),valList[10]);
// //DA的引用和关联模式存入map
// 			}
// 		}
// 		if (doc.workbook().sheetExists("YK")) {
// 			auto sheet = doc.workbook().worksheet("YK");
// 			//读取遥信表
// 			if(readSheet(sheet)){
// 				Info("read sheet YK successed");
// 			}else{
// 				Info("read sheet YK failed");
// 			}
// 		}
// 		if (doc.workbook().sheetExists("YT")) {
// 			auto sheet = doc.workbook().worksheet("YT");
// 			if(readSheet(sheet)){
// 				Info("read sheet YT successed");
// 			}else{
// 				Info("read sheet YT failed");
// 			}
// 		}
// 		doc.close();
// 	}catch(const std::exception ex) {
// 		return false;
// 	}
// 	if(ref_resource_map.size()<1||resource_ref_map.size()<1){
// 		return false;
// 	}
// 	else{
// 		return true;
// 	}
// }

// bool IecServer::readSheet(OpenXLSX::XLWorksheet &sheet){
// 	std::unordered_map<std::string,std::string> ref_to_spot =
// std::unordered_map<std::string,std::string>();
// 	std::map<std::string,std::vector<std::string>> spot_to_ref =
// std::map<std::string,std::vector<std::string>>(); 	try{ 		for(auto iter =
// (++sheet.rows().begin());iter!=sheet.rows().end();iter++){ 			auto valList =
// std::vector<OpenXLSX::XLCellValue>(iter->values());
// 			ref_to_spot.emplace(MakeString(valList[4]),valList[6]);
// 			auto vec=spot_to_ref.find(valList[6]);
// 			if(vec!=spot_to_ref.end()){
// 				auto tem=vec->second;
// 				tem.emplace_back(MakeString(valList[4]));
// 				spot_to_ref[valList[6]]= tem;
// 			}
// 			else{
// 				std::vector<string> tem=std::vector<string>();
// 				tem.emplace_back(MakeString(valList[4]));
// 				spot_to_ref.emplace(valList[6],tem);
// 			}
// 		}

// 		ref_resource_map.emplace_back(ref_to_spot);
// 		resource_ref_map.emplace_back(spot_to_ref);
// 	}catch(const std::exception ex) {
// 		return false;
// 	}
// 	return true;
// }

// std::string IecServer::MakeString(const std::string& str) {
//   std::string line = str;
//   if (line.length() < 4) return line;
//   for (int i = 3; i < line.length(); i++) {
//     if (line[i] == '$' && line[i + 1] == 'M' && line[i + 2] == 'X' &&
//         line[i + 3] == '$') {
//       line.erase(i, 4);
//       line.insert(i, ".");
//       // line = "TEMPLATE" + line + ".mag.f";
//       replace(line.begin(), line.end(), '$', '.');
//       line = imodel->name + line;
//       return line;
//     } else if (line[i] == '$' && line[i + 1] == 'S' && line[i + 2] == 'T' &&
//                line[i + 3] == '$') {
//       line.erase(i, 4);
//       line.insert(i, ".");
//       line = imodel->name + line + ".stVal";
//       return line;
//     } else if (line[i] == '$' && line[i + 1] == 'C' && line[i + 2] == 'O' &&
//                line[i + 3] == '$') {
//       line.erase(i, 4);
//       line.insert(i, ".");
//       replace(line.begin(), line.end(), '$', '.');
//       line = imodel->name + line;
//       return line;
//     } else if (line[i] == '$' && line[i + 1] == 'S' && line[i + 2] == 'P' &&
//                line[i + 3] == '$') {
//       line.erase(i, 4);
//       line.insert(i, ".");
//       replace(line.begin(), line.end(), '$', '.');
//       line = imodel->name + line;
//       return line;
//     } else if (line[i] == '$' && line[i + 1] == 'D' && line[i + 2] == 'C' &&
//                line[i + 3] == '$') {
//       line.erase(i, 4);
//       line.insert(i, ".");
//       replace(line.begin(), line.end(), '$', '.');
//       line = imodel->name + line;
//       return line;
//     }
//   }
//   return line;
// }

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
        std::cout << val_str << std::endl;
      } else {
        val_str = "0";
      }
    } else if (MmsValue_getType(value) == MMS_INTEGER) {
      val_str = std::to_string(MmsValue_toInt32(value));
      std::cout << val_str << std::endl;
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

MmsDataAccessError IecServer::writeAccessHandler(DataAttribute* dataAttribute,MmsValue* value,ClientConnection connection,void* parameter){
	Info("write handler called");
	std::string val_str="";
	if(MmsValue_getType(value)==MMS_FLOAT){
		float val_f=MmsValue_toFloat(value);
		val_str=std::to_string(val_f);
	}else if(MmsValue_getType(value)==MMS_STRING||MmsValue_getType(value)==MMS_VISIBLE_STRING){
		 val_str=MmsValue_toString(value);
	}else if(MmsValue_getType(value)==MMS_INTEGER){
		int64_t val_i=MmsValue_toInt64(value);
		 val_str=std::to_string(val_i);
	}
	ModelNode* modelNode=(ModelNode*)dataAttribute;
	std::string ref_str=ModelNode_getObjectReference(modelNode,NULL);
	std::cout<<ref_str<<std::endl;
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

void IecServer::connectionHandler(IedServer self, ClientConnection connection, bool connected, void* parameter){
	if (connected)
		Info("Connection opened");
	else
		Info("Connection closed");
}

MmsError IecServer::fileAccessHandler(void* parameter, MmsServerConnection connection, MmsFileServiceType service,
	const char* localFilename, const char* otherFilename)
{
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
