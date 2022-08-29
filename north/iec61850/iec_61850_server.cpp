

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
  xlsx_path="/home/xbrother/data/datamap-simple-ycyxykyt.xlsx";
  cfg_path="/home/xbrother/data/simple-ycyxykyt.cfg";
  log_path="/home/xbrother/data/log/";
  tcpPort=102;
  m_pubCount = 0;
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
    Error("parse cfg error!\n");
    return false;
  }
  //根据模型创建服务
  iserver=IedServer_create(imodel);

  if (!ref_resource_map[2].empty()) {
	  for(auto par:ref_resource_map[2]){
		  std::cout<<"进入map"<<std::endl;
		  if ((DataAttribute*)IedModel_getModelNodeByObjectReference(imodel, par.first.c_str()) != NULL) {
			  std::cout<<"找到DA"<<par.first<<std::endl;
			  DataObject* dataObject = (DataObject*)ModelNode_getParent(ModelNode_getParent(IedModel_getModelNodeByObjectReference(imodel, par.first.c_str())));
			  IedServer_setControlHandler(iserver,dataObject,(ControlHandler)controlHandlerForBinaryOutput,dataObject);
			  //std::cout<<"设置回调函数"<<std::endl;
		  }
		  else {
				printf("%s找不到数据\n",par.first);
		  }
	  }
	}
  //初始化遥调
  if (!ref_resource_map[3].empty()) {
	  for(auto par:ref_resource_map[3]){
		  std::cout<<"进入map"<<std::endl;
		  if ((DataAttribute*)IedModel_getModelNodeByObjectReference(imodel, par.first.c_str()) != NULL) {
			  std::cout<<"找到DA"<<par.first<<std::endl;
			  DataObject* dataObject = (DataObject*)ModelNode_getParent(ModelNode_getParent(IedModel_getModelNodeByObjectReference(imodel, par.first.c_str())));
			  DataAttribute* dataAttribute =(DataAttribute*)IedModel_getModelNodeByObjectReference(imodel,par.first.c_str());
			  IedServer_handleWriteAccess(iserver,dataAttribute,writeAccessHandler,NULL);
			  std::cout<<"设置遥调回调函数"<<std::endl;
		  }
		  else {
				printf("%s找不到数据\n",par.first);
		  }
	  }
	}
  //设置文件服务
  mms_server=IedServer_getMmsServer(iserver);
  IedServer_setFilestoreBasepath(iserver,log_path.c_str());
  MmsServer_installFileAccessHandler(mms_server,fileAccessHandler,NULL);
  IedServer_setConnectionIndicationHandler(iserver,(IedConnectionIndicationHandler)connectionHandler,NULL);
  Start();
  Info("server初始化成功");
  printf("初始化成功\n");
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
	Info("服务器启动");
	printf("服务器启动\n");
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
  Info("开启线程");
  printf("开启线程\n");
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
		std::string m_resource_id=data.resource_id;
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
				IedServer_lockDataModel(iserver);
				IedServer_updateAttributeValue(iserver, (DataAttribute*)IedModel_getModelNodeByObjectReference(imodel, m_reference.c_str()), float_value);
				IedServer_unlockDataModel(iserver);
				//Info("{}float_value:",val_f);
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
				m_reference=ref->second;
				MmsValue *bool_value=MmsValue_newBoolean(val_bool);
				if ((DataAttribute*)IedModel_getModelNodeByObjectReference(imodel, m_reference.c_str()) != NULL){
					IedServer_lockDataModel(iserver);
					IedServer_updateAttributeValue(iserver, (DataAttribute*)IedModel_getModelNodeByObjectReference(imodel, m_reference.c_str()), bool_value);
					IedServer_unlockDataModel(iserver);
					//Info("{}float_value:",val_f);
					//std::cout<<"成功更新:"<<m_resource_id<<"  "<<val_f<<std::endl;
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
void IecServer::sigint_handler(int signalld){
	m_run=false;
}

bool IecServer::ParseXlsx(const std::string filepath){
	OpenXLSX::XLDocument doc;
	std::unordered_map<std::string,std::string> reference = std::unordered_map<std::string,std::string>();
	std::unordered_map<std::string,std::string> u_reference = std::unordered_map<std::string,std::string>();
	doc.open(filepath);
	if (doc.workbook().sheetExists("YC")) {
		auto sheet = doc.workbook().worksheet("YC");
		if(reference.empty()==false){
			reference.clear();
		}
		if(u_reference.empty()==false){
			u_reference.clear();
		}
		for (auto& row : sheet.rows()) {
			auto valList = std::vector<OpenXLSX::XLCellValue>(row.values());
			reference.emplace(MakeString(valList[4]),valList[6]);
			u_reference.emplace(valList[6],MakeString(valList[4]));
		}
		ref_resource_map.emplace_back(reference);
		resource_ref_map.emplace_back(u_reference);

	}
	if (doc.workbook().sheetExists("YX")) {
		auto sheet = doc.workbook().worksheet("YX");
		if(reference.empty()==false){
			reference.clear();
		}
		if(u_reference.empty()==false){
			u_reference.clear();
		}
		for (auto& row : sheet.rows()) {
			auto valList = std::vector<OpenXLSX::XLCellValue>(row.values());
			reference.emplace(MakeString(valList[4]),valList[6]);
			u_reference.emplace(valList[6],MakeString(valList[4]));
		}
		ref_resource_map.emplace_back(reference);
		resource_ref_map.emplace_back(u_reference);

	}
	if (doc.workbook().sheetExists("YK")) {
		auto sheet = doc.workbook().worksheet("YK");
		if(reference.empty()==false){
			reference.clear();
		}
		if(u_reference.empty()==false){
			u_reference.clear();
		}
		for (auto& row : sheet.rows()) {
			auto valList = std::vector<OpenXLSX::XLCellValue>(row.values());
			reference.emplace(MakeString(valList[4]),valList[6]);
			u_reference.emplace(valList[6],MakeString(valList[4]));
		}
		ref_resource_map.emplace_back(reference);
		resource_ref_map.emplace_back(u_reference);

	}
	if (doc.workbook().sheetExists("YT")) {
		auto sheet = doc.workbook().worksheet("YT");
		if(reference.empty()==false){
			reference.clear();
		}
		if(u_reference.empty()==false){
			u_reference.clear();
		}
		for (auto& row : sheet.rows()) {
			auto valList = vector<OpenXLSX::XLCellValue>(row.values());
			reference.emplace(MakeString(valList[4]),valList[6]);
			u_reference.emplace(valList[6],MakeString(valList[4]));
		}
		ref_resource_map.emplace_back(reference);
		resource_ref_map.emplace_back(u_reference);

	}
	doc.close();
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

	Info("control handler called\n");
	Info("  ctlNum: %i\n", ControlAction_getCtlNum(action));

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
			if(MmsValue_getBoolean(value)==false){
				val_str+="0";
			}
			else{
				val_str+="1";
			}
			DataAttribute* dataAttribute = (DataAttribute*)ModelNode_getChild((ModelNode*)parameter, "stVal");
			ModelNode* modelNode=ModelNode_getChild(ModelNode_getChild((ModelNode*)parameter, "Oper"),"ctlVal");

			std::cout<<ModelNode_getObjectReference(ModelNode_getChild((ModelNode*)parameter, "stVal"),NULL)<<std::endl;
			auto rid=IecServer::GetInstance().ref_resource_map[2].find(ModelNode_getObjectReference(modelNode,NULL));
			if(rid!=IecServer::GetInstance().ref_resource_map[2].end()){
				int res=IecCenter::GetInstance().Control(rid->second,val_str);
				IedServer_updateAttributeValue(IecServer::GetInstance().iserver,dataAttribute,value);
				std::cout<<"控制命令参数"<<rid->second<<val_str<<std::endl;
				std::cout<<"控制结果代码"<<res<<std::endl;
			}
		}
		else if (MmsValue_getType(value)==MMS_FLOAT)
		{
			val_str+=std::to_string(MmsValue_toFloat(value));
			DataAttribute* dataAttribute = (DataAttribute*)ModelNode_getChild(ModelNode_getChild((ModelNode*)parameter, "setMag"),"f");
			ModelNode* modelNode=ModelNode_getChild(ModelNode_getChild((ModelNode*)parameter, "setMag"),"f");
			auto rid=IecServer::GetInstance().ref_resource_map[3].find(ModelNode_getObjectReference(modelNode,NULL));
			if(rid!=IecServer::GetInstance().ref_resource_map[3].end()){
				int res=IecCenter::GetInstance().Control(rid->first,val_str);
				IedServer_updateAttributeValue(IecServer::GetInstance().iserver,dataAttribute,value);
				std::cout<<"控制结果代码"<<res<<std::endl;
			}
		}
	}
	else
		return CONTROL_RESULT_FAILED;

	return CONTROL_RESULT_OK;
}

MmsDataAccessError IecServer::writeAccessHandler(DataAttribute* dataAttribute,MmsValue* value,ClientConnection connection,void* parameter){
	float val_f=MmsValue_toFloat(value);
	if((val_f>=0.f)&&(val_f<=1000.1f)){
		std::string val_str=std::to_string(val_f);
		std::cout<<"控制值"<<val_str<<std::endl;
		ModelNode* modelNode=(ModelNode*)dataAttribute;
		std::string ref_str=ModelNode_getObjectReference(modelNode,NULL);
		std::cout<<ref_str<<std::endl;
		auto rid=IecServer::GetInstance().ref_resource_map[3].find(ref_str);
		if(rid!=IecServer::GetInstance().ref_resource_map[3].end()){
			int res=IecCenter::GetInstance().Control(rid->second,val_str);
			//IedServer_updateAttributeValue(IecServer::GetInstance().iserver,dataAttribute,value);
			std::cout<<"控制命令参数"<<rid->second<<val_str<<std::endl;
			std::cout<<"控制结果代码"<<res<<std::endl;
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
		printf("Connection opened\n");
	else
		printf("Connection closed\n");
}

MmsError IecServer::fileAccessHandler(void* parameter, MmsServerConnection connection, MmsFileServiceType service,
	const char* localFilename, const char* otherFilename)
{
	printf("fileAccessHandler: service = %i, local-file: %s other-file: %s\n", service, localFilename, otherFilename);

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
