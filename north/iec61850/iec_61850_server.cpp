

#include <algorithm>
#include <chrono>
#include <exception>
#include <iostream>
#include <thread>
#include <fstream>
#include <cstring>
#include "iec_61850_server.h"


using namespace std;

namespace xbrother {
namespace xboard {
void msleep(int ms) {
  std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}

// new begin
IecServer::IecServer(){
  m_run = false;
  if(Loadconfig("/home/xbrother/app/xboard.v2/config/north_iec61850.json")){
	  xlsx_path=cfg->xlsx_path;
	  cfg_path=cfg->cfg_path;
	  log_path=cfg->log_path;
	  tcpPort=std::stoi(cfg->TCPport);
	}
  //m_pubCount = 0;
  ref_resource_map = std::vector<std::unordered_map<std::string,std::string>>();
  resource_ref_map = std::vector<std::unordered_map<std::string,std::string>>();
  Info("server设置成功");
  printf("server设置成功\n");
}

IecServer::~IecServer() { Stop(); }

bool IecServer::Init() {
  //解析xlsx映射表
  if(!ParseXlsx(xlsx_path)){
	  Error("parse xlsx error\n");
	  return false;
  }
  //读取cfg文件
  imodel=ConfigFileParser_createModelFromConfigFileEx(cfg_path.c_str());
  if(imodel==NULL){
    Error("Error parsing config flie!");
    return false;
  }
  //根据模型创建服务
  iserver=IedServer_create(imodel);
  //初始化遥控
  if (!ref_resource_map[2].empty()) {
	  for(auto par:ref_resource_map[2]){
		  if ((DataAttribute*)IedModel_getModelNodeByObjectReference(imodel, par.first.c_str()) != NULL) {
			  Info("Init DataAtrribute {} success",par.first);
			  DataObject* dataObject = (DataObject*)ModelNode_getParent(ModelNode_getParent(IedModel_getModelNodeByObjectReference(imodel, par.first.c_str())));
			  IedServer_setControlHandler(iserver,dataObject,(ControlHandler)controlHandlerForBinaryOutput,dataObject);
		  }
		  else {
				Error("reference {} does not exsit",par.first);
		  }
	  }
	}
  //初始化遥调
  if (!ref_resource_map[3].empty()) {
	  for(auto par:ref_resource_map[3]){
		  if ((DataAttribute*)IedModel_getModelNodeByObjectReference(imodel, par.first.c_str()) != NULL) {
			  Info("Init DataAtrribute {} success",par.first);
			  DataObject* dataObject = (DataObject*)ModelNode_getParent(ModelNode_getParent(IedModel_getModelNodeByObjectReference(imodel, par.first.c_str())));
			  DataAttribute* dataAttribute =(DataAttribute*)IedModel_getModelNodeByObjectReference(imodel,par.first.c_str());
			  IedServer_handleWriteAccess(iserver,dataAttribute,writeAccessHandler,NULL);
		  }
		  else {
				Error("reference {} does not exsit",par.first);
		  }
	  }
	}
  //设置文件服务
  mms_server=IedServer_getMmsServer(iserver);
  IedServer_setFilestoreBasepath(iserver,log_path.c_str());
  MmsServer_installFileAccessHandler(mms_server,fileAccessHandler,NULL);
  IedServer_setConnectionIndicationHandler(iserver,(IedConnectionIndicationHandler)connectionHandler,NULL);
  Start();
  Info("init iec61850server success");
  return true;
}

bool IecServer::Connect(){
	return true;
}
bool IecServer::DisConnect(){
	return true;
}

void IecServer::Start() {
  //IedServer_start(iserver,tcpPort);
  if (!m_run) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_run = true;
    //运行
	//signal(SIGINT,sigint_handler);
	IedServer_start(iserver,tcpPort);
	if(!IedServer_isRunning(iserver)){
		Error("Starting server failed!");
		return;
	}
	Info("服务器启动");
	printf("服务器启动\n");
	//signal(SIGINT,sigint_handler);
    m_threadRun = thread(&IecServer::Run, this);
    m_threadRun.detach();
  }
}

void IecServer::Stop() {
  //   Info("{}, ip: {}", __FUNCTION__, m_option->sIp);
  std::lock_guard<std::mutex> lock(m_mutex);
  if (!m_run) {
    m_run = false;
	// if(m_threadRun.joinable()){
	// 	m_threadRun.join();
	// }
	
	IedServer_stop(iserver);
	IedServer_destroy(iserver);
	IedModel_destroy(imodel);
   }
}

void IecServer::Run() {
  // Info("{}, ip: {}", __FUNCTION__, m_option->sIp)
  Info("start thread {}",m_run);
  while (m_run) {
    while (spotlist.size() > 0) {
		ProccessSpotValue();
		msleep(1000);
    }
    msleep(100);
  }
}

void IecServer::PushValue(const std::list<SpotValue>& s_list) {
    if (iserver!=NULL) {
      lock_guard<std::mutex> lock(m_mutex);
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
    lock_guard<std::mutex> lock(m_mutex);
	for(SpotValue data:spotlist){
		std::string m_resource_id=data.resource_id.erase(0,4);
		std::string m_value=data.value;
		//std::cout<<"收到数据:"<<m_resource_id<<"  "<<m_value<<std::endl;
		//遥测map中查找
		std::string m_reference;
		auto ref=resource_ref_map[0].find(m_resource_id);
		if(ref!=resource_ref_map[0].end()){
			float val_f;
			if(m_value=="-"){
				val_f=0.0;
			}
			else{
				val_f=std::stof(m_value);
			}
			m_reference=ref->second;
			MmsValue *float_value=MmsValue_newFloat(val_f);
			if ((DataAttribute*)IedModel_getModelNodeByObjectReference(imodel, m_reference.c_str()) != NULL){
				ModelNode* modelNode =IedModel_getModelNodeByObjectReference(imodel, m_reference.c_str());
				DataAttribute* dataAttribute_t=(DataAttribute*)ModelNode_getChild(ModelNode_getParent(ModelNode_getParent(modelNode)),"t");
				IedServer_lockDataModel(iserver);
				MmsValue_setUtcTimeMs(dataAttribute_t->mmsValue,data.timestamp);
				IedServer_updateAttributeValue(iserver, (DataAttribute*)modelNode, float_value);
				IedServer_unlockDataModel(iserver);
				//Info("{} updata{}:",m_reference,val_f);
				//std::cout<<"成功更新:"<<m_resource_id<<"  "<<val_f<<std::endl;
			}
		}
		else{
			//遥信map中查找
			m_reference.clear();
			auto ref_1=resource_ref_map[1].find(m_resource_id);
			if(ref_1!=resource_ref_map[1].end()){
				bool val_bool;
				if(m_value=="-"){
				val_bool=false;
				}
				else{
					if(std::stoi(m_value)>0){
						val_bool=true;
					}
					else	val_bool=false;
				}
				m_reference=ref_1->second;
				MmsValue *bool_value=MmsValue_newBoolean(val_bool);
				if ((DataAttribute*)IedModel_getModelNodeByObjectReference(imodel, m_reference.c_str()) != NULL){
					ModelNode* modelNode=IedModel_getModelNodeByObjectReference(imodel, m_reference.c_str());
					DataAttribute* dataAttribute_t=(DataAttribute*)ModelNode_getChild(ModelNode_getParent(modelNode),"t");
					IedServer_lockDataModel(iserver);
					MmsValue_setUtcTimeMs(dataAttribute_t->mmsValue,data.timestamp);
					IedServer_updateAttributeValue(iserver, (DataAttribute*)modelNode, bool_value);
					IedServer_unlockDataModel(iserver);
					//Info("{} updata{}:",m_reference,val_bool);
					//std::cout<<"成功更新:"<<m_resource_id<<"  "<<val_bool<<std::endl;
				}
			}
		}
	}
}

std::string IecServer::GetConnectStatus() {
  //   if (m_run) {
  //     if ((natsConnection_Status(m_natsConnect) ==
  //     NATS_CONN_STATUS_CONNECTED) ||
  //     natsConnection_IsDraining(m_natsConnect)) {
  //       return "SERVING";
  //     }
  //   }
  return "NOT_SERVING";
}
// void IecServer::sigint_handler(int signalld){
// 	IecServer::GetInstance().m_run=false;
// }

bool IecServer::Loadconfig(const std::string config_file){
	cfg = std::make_shared<Iecconfig>();
	xpack::json::decode_file(config_file,*cfg);
	if(cfg==nullptr){
		return false;
	}
	return true;
}
bool IecServer::ParseXlsx(const std::string filepath){
	try{
		OpenXLSX::XLDocument doc;
		std::unordered_map<std::string,std::string> reference = std::unordered_map<std::string,std::string>();
		std::unordered_map<std::string,std::string> u_reference = std::unordered_map<std::string,std::string>();
		doc.open(filepath);
		if (doc.workbook().sheetExists("YC")) {
			auto sheet = doc.workbook().worksheet("YC");
			reference.clear();
			u_reference.clear();
			for(auto iter = (++sheet.rows().begin());iter!=sheet.rows().end();iter++){
				auto valList = std::vector<OpenXLSX::XLCellValue>(iter->values());
				reference.emplace(MakeString(valList[4]),valList[6]);
				u_reference.emplace(valList[6],MakeString(valList[4]));
			}
			ref_resource_map.emplace_back(reference);
			resource_ref_map.emplace_back(u_reference);

		}
		if (doc.workbook().sheetExists("YX")) {
			auto sheet = doc.workbook().worksheet("YX");
			reference.clear();
			u_reference.clear();
			for(auto iter = (++sheet.rows().begin());iter!=sheet.rows().end();iter++){
				auto valList = std::vector<OpenXLSX::XLCellValue>(iter->values());
				reference.emplace(MakeString(valList[4]),valList[6]);
				u_reference.emplace(valList[6],MakeString(valList[4]));
			}
			ref_resource_map.emplace_back(reference);
			resource_ref_map.emplace_back(u_reference);

		}
		if (doc.workbook().sheetExists("YK")) {
			auto sheet = doc.workbook().worksheet("YK");
			reference.clear();
			u_reference.clear();
			for(auto iter = (++sheet.rows().begin());iter!=sheet.rows().end();iter++){
				auto valList = std::vector<OpenXLSX::XLCellValue>(iter->values());
				reference.emplace(MakeString(valList[4]),valList[6]);
				u_reference.emplace(valList[6],MakeString(valList[4]));
			}
			ref_resource_map.emplace_back(reference);
			resource_ref_map.emplace_back(u_reference);

		}
		if (doc.workbook().sheetExists("YT")) {
			auto sheet = doc.workbook().worksheet("YT");
			for(auto iter = (++sheet.rows().begin());iter!=sheet.rows().end();iter++){
				auto valList = std::vector<OpenXLSX::XLCellValue>(iter->values());
				reference.emplace(MakeString(valList[4]),valList[6]);
				u_reference.emplace(valList[6],MakeString(valList[4]));
			}
			ref_resource_map.emplace_back(reference);
			resource_ref_map.emplace_back(u_reference);

		}
		doc.close();
	}catch (const std::exception ex) {
	}
	if(ref_resource_map.size()<1||resource_ref_map.size()<1){
		return false;
	}
	else{
		return true;
	}
}

std::string IecServer::MakeString(std::string str) {
	std::string line = str;
	if (line.length() < 4)
		return line;
	for (int i = 3; i < line.length(); i++) {
		if (line[i-3] == '$' &&line[i-2]=='M' && line[i - 1] == 'X' && line[i] == '$') {
			line.erase(i-3, 4);
			line.insert(i-3, ".");
			line = "TEMPLATE" + line + ".mag.f";
			return line;
		}
		else if (line[i] == '$' && line[i + 1] == 'S' && line[i + 2] == 'T' && line[i + 3] == '$') {
			line.erase(i, 4);
			line.insert(i, ".");
			line = "TEMPLATE" + line + ".stVal";
			return line;
		}
		else if (line[i] == '$' && line[i + 1] == 'C' && line[i + 2] == 'O' && line[i + 3] == '$') {
			line.erase(i, 4);
			line.insert(i, ".");
			replace(line.begin(), line.end(), '$', '.');
			line = "TEMPLATE" + line;
			return line;
		}
		else if (line[i] == '$' && line[i + 1] == 'S' && line[i + 2] == 'P' && line[i + 3] == '$') {
			line.erase(i, 4);
			line.insert(i, ".");
			replace(line.begin(), line.end(), '$', '.');
			line = "TEMPLATE" + line;
			return line;
		}
	}
	return line;
}


 ControlHandlerResult IecServer::controlHandlerForBinaryOutput(ControlAction action, void* parameter, MmsValue* value, bool test){
	//std::uint64_t timestamp = Hal_getTimeInMs();

	Info("control handler called");
	Info("  ctlNum: {}", ControlAction_getCtlNum(action));

	ClientConnection clientCon = ControlAction_getClientConnection(action);

	if (clientCon) {
		printf("Control from client %s\n", ClientConnection_getPeerAddress(clientCon));
	}
	else {
		printf("clientCon == NULL!\n");
	}

	if (parameter != NULL) {
		std::string val_str="";
		if(MmsValue_getType(value)==MMS_BOOLEAN){
			if(MmsValue_getBoolean(value)==true){
			val_str="1";
			std::cout<<val_str<<std::endl;
			}
			else{
				val_str="0";
			}
		}
		else if(MmsValue_getType(value)==MMS_INTEGER){
			val_str=std::to_string(MmsValue_toInt32(value));
			std::cout<<val_str<<std::endl;
		}
		DataAttribute* dataAttribute = (DataAttribute*)ModelNode_getChild((ModelNode*)parameter, "stVal");
		//DataAttribute* dataAttribute1=(DataAttribute*)ModelNode_getChild((ModelNode*)parameter, "t");
		ModelNode* modelNode=ModelNode_getChild(ModelNode_getChild((ModelNode*)parameter, "Oper"),"ctlVal");

		std::cout<<ModelNode_getObjectReference(ModelNode_getChild((ModelNode*)parameter, "stVal"),NULL)<<std::endl;
		auto rid=IecServer::GetInstance().ref_resource_map[2].find(ModelNode_getObjectReference(modelNode,NULL));
		if(rid!=IecServer::GetInstance().ref_resource_map[2].end()){
			IedServer_updateAttributeValue(IecServer::GetInstance().iserver,dataAttribute,value);
			//IedServer_updateUTCTimeAttributeValue(IecServer::GetInstance().iserver,dataAttribute1,timestamp);
			int res=IecCenter::GetInstance().Control(rid->second,val_str);
			Info("Control {}  {}result {}",rid->second,val_str,res);
			return CONTROL_RESULT_OK;
		}
	}
	else{
		return CONTROL_RESULT_FAILED;
	}

	return CONTROL_RESULT_OK;
}

MmsDataAccessError IecServer::writeAccessHandler(DataAttribute* dataAttribute,MmsValue* value,ClientConnection connection,void* parameter){
	Info("control handler called");
	float val_f=MmsValue_toFloat(value);
	if((val_f>=0.f)&&(val_f<=1000.1f)){
		std::string val_str=std::to_string(val_f);
		ModelNode* modelNode=(ModelNode*)dataAttribute;
		std::string ref_str=ModelNode_getObjectReference(modelNode,NULL);
		std::cout<<ref_str<<std::endl;
		auto rid=IecServer::GetInstance().ref_resource_map[3].find(ref_str);
		if(rid!=IecServer::GetInstance().ref_resource_map[3].end()){
			int res=IecCenter::GetInstance().Control(rid->second,val_str);
			//IedServer_updateAttributeValue(IecServer::GetInstance().iserver,dataAttribute,value);
			// std::cout<<"控制命令参数"<<rid->second<<val_str<<std::endl;
			// std::cout<<"控制结果代码"<<res<<std::endl;
			Info("Control {}  {}result {}",rid->second,val_str,res);
			return DATA_ACCESS_ERROR_SUCCESS;
		}
		else{
			return DATA_ACCESS_ERROR_OBJECT_VALUE_INVALID;
		}
	}
	else{
		return DATA_ACCESS_ERROR_OBJECT_ACCESS_DENIED;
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
