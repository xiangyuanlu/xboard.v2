#include <iostream>

#include "iec_61850_center.h"
#include "blob_file_mgr.h"

namespace xbrother {
namespace xboard {
IecCenter::IecCenter() { 
  std::cout<<"构造北向代理"<<std::endl;
  //m_server = &IecServer::GetInstance();
  IecServer::GetInstance().Init();
  //m_serverMgr = std::make_shared<IecServerMgr>(); 
  }
IecCenter::~IecCenter() { FreeNorth(); }

int IecCenter::InitNorth(INorthPlatform* pl) {
  m_pl = pl;
  if (!InitSubSpotValue()) {
    return NORTH_CREATE_ERROR;
  }

  StartThreads();
  Info("InitNorth success");

  return SUCCESS_X;
}

bool IecCenter::InitSubSpotValue() {
  if (m_pl != nullptr) {
    int ret = m_pl->SubscribeValue(m_valueQueue);
    if (ret == 0) {
      return true;
    }
    Error("SubscribeValue failed:{}", getErrMsg(ret));
  }
  Error("InitSubSpotValue error, m_pl is null");
  return false;
}

void IecCenter::StartThreads() {
    Info("{}", __FUNCTION__);
    m_runSpotValue = true;
    std::thread thread_recv_spotvalue(&IecCenter::RecvSpotValue, this);
    thread_recv_spotvalue.detach();
  }

  void IecCenter::StopThreads() {
    Info("{}", __FUNCTION__);
    std::lock_guard<std::mutex> lock(m_mutex);
    m_runSpotValue = false;
}

int IecCenter::FreeNorth() {
  Info("{}", __FUNCTION__);
  StopThreads();
  //IecServer::GetInstance().Stop();
  return 0;
}

void IecCenter::RecvSpotValue() {
    Info("{} running", __FUNCTION__);
    bool hasValue = false;
    int recvCount = 0;
    int listsize = 0;
  #ifdef PUSHDIRECT/home/xbrother/app/xboard.v2/libs
    // uintptr_t bvPtr;
    // uintptr_t svsPtr;
    std::shared_ptr<SpotValueWrapper> wrapper;
  #else
    int size = 0;
    std::string data;
    SpotValue boardInfo;
    std::vector<SpotValue> spotValues;
    PushValueReq request;
  #endif

    while (m_runSpotValue) {
  #ifdef PUSHDIRECT
      hasValue = m_valueQueue->Pop(wrapper);
      listsize = m_valueQueue->Size();
  #else
      hasValue = m_valueQueue->Pop(data);
  #endif

      if (hasValue) {
        recvCount++;
  #ifndef PUSHDIRECT
        //解包队列数据，如果失败丢弃数据
        if (!request.ParseFromString(data)) {
          Error("ParseFromString failed");
          continue;
        }

        //转成内部结构
        SpotValue_Proto2Agent(request.board(), &boardInfo);
        size = request.spots_size();
        spotValues.resize(size);
        for (int i = 0; i < size; ++i) {
          SpotValue_Proto2Agent(request.spots(i), &spotValues[i]);
        }

  #endif

  #ifdef PUSHDIRECT
        if (recvCount % 3000 == 0 || recvCount == 1) {
          Info(
              "==>RecvSpotValue list size:{}, resource_id:{}, spotvalue "
              "size:{}，recvCount:{}",
              listsize, wrapper->boardinfo->resource_id,
              wrapper->spotvalues->size(), recvCount);
        }

        PushValue(wrapper->boardinfo, wrapper->spotvalues);
  #else
        PushValue(boardInfo, spotValues);
  #endif
      }

  #ifdef PUSHDIRECT
      // if (boardInfo) delete boardInfo;
      // if (spotValues) delete spotValues;
  #endif

      if (!hasValue) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1000));
      }
    }
    //退订
    m_pl->UnSubscribeValue(m_valueQueue);
}

int IecCenter::Control(const std::string& spot_id, const std::string& value) {
  Info("{} spot_id:{} value:{}", __FUNCTION__, spot_id, value);
  return m_pl->Control(spot_id, value);
}
void IecCenter::PushValue(std::shared_ptr<SpotValue> header,
                          std::shared_ptr<std::vector<SpotValue>> body) {
  auto s_list=std::list<SpotValue>();
  for(uint i=0;i< body->size();i++){
    std::cout<<"spotvalue:"<<body->at(i).resource_id<<"  "<<body->at(i).value<<std::endl;
		s_list.emplace_back(body->at(i));
	}
  IecServer::GetInstance().PushValue(s_list);
}

std::shared_ptr<TNorthOption> IecCenter::TransterOption(
    const XnorthOption& option) {
  if (option.guid() == "" || option.id() == "") {
    Error("TransterOption error, guid or id is empty");
    return nullptr;
  }

  std::shared_ptr<TNorthOption> natsOption = std::make_shared<TNorthOption>();
  natsOption->sId = option.id();
  natsOption->sIp = option.target();
  natsOption->sGuid = option.guid();
  natsOption->sName = option.name();
  natsOption->needBreakCache = option.breakpoint();
  natsOption->needTimingPush = option.timingpush();
  natsOption->dMaxCache = option.continuetime();      //单位天
  natsOption->iPushInterval = option.pushinterval();  //单位分钟
  Info("clientOption:{}", natsOption->ToString());
  return natsOption;
}

int IecCenter::AddOption(const XnorthOption& option) {
  //Info("{} option:{}", __FUNCTION__, option.DebugString());
  // auto mqttOpt = TransterOption(option);
  // auto server = m_serverMgr->GetServer(mqttOpt);
  // if (server == nullptr) {
  //   if (m_serverMgr->AddServer(mqttOpt)) {
  //     Info("AddServer success, client id:{}", mqttOpt->sId);
  //     return 0;
  //   }
  // } else {
  //   Error("AddServer error, this client is not exist, clientOption:{}", mqttOpt->ToString());
  // }
  return 1;
}

int IecCenter::UpdateOption(const XnorthOption& option) {
  // //Info("{} option:{}", __FUNCTION__, option.DebugString());
  // auto mqttOpt = TransterOption(option);
  // if (mqttOpt == nullptr) return 1;
  // auto server = m_serverMgr->GetServer(mqttOpt);
  // if (server == nullptr) {
  //   return AddOption(option);
  // } else {
  //   Error("UpdateOption error, this client is not exist, clientOption:{}",
  //         mqttOpt->ToString());
  // }
  return 1;
}

int IecCenter::DeleteOption(const XnorthOption& option) {
  // Info("{} option:{}", __FUNCTION__, option.DebugString());
  // auto mqttOpt = TransterOption(option);
  // if (mqttOpt == nullptr) return 1;
  // auto server = m_serverMgr->GetServer(mqttOpt);
  // if (server != nullptr) {
  //   if (m_serverMgr->DeServer(mqttOpt)) {
  //     Info("DeleteOption success, client id:{}", mqttOpt->sId);
  //     return 0;
  //   }
  // } else {
  //   Error("DeleteOption error, this client is not exist, clientOption:{}",
  //         mqttOpt->ToString());
  // }
  return 1;
}

int IecCenter::StartOption(const XnorthOption& option) {
  Info("{} option:{}", __FUNCTION__, option.DebugString());
  return 0;
}

int IecCenter::StopOption(const XnorthOption& option) {
  Info("{} option:{}", __FUNCTION__, option.DebugString());
  return 0;
}
int IecCenter::AdvanceRPCNorth(const XnorthOption& option,
                               const std::string& url,
                               const std::string& params, std::string& result) {
  Info("{} option:{}", __FUNCTION__, option.DebugString());
  auto mqttOpt = TransterOption(option);
  if (mqttOpt == nullptr) return 1;

  int rc = 0;
  std::string ip = "127.0.0.1";
  if (url == "open") {
    std::vector<std::string> sp;
    int port = 6950;
    util::SplitString(mqttOpt->sGuid, ":", sp);
    try {
      port = std::stoi(sp.back());
    } catch (const std::exception& e) {
      Error("Blob port format is wrong :{}  {}", mqttOpt->sGuid, sp.back());
    }
    Info("Blob-ip:{},Blob-port:{} ,params:{}", ip, port, params);
    rc = BlobFlieMgr::Instance().open(ip, port, mqttOpt->sGuid, params);
  } else if (url == "close") {
    rc = BlobFlieMgr::Instance().close(params);
  } else if (url.find("write") != string::npos) {
    rc = BlobFlieMgr::Instance().write(url, params);
  }

  return rc;
}
}  // namespace xboard
}  // namespace xbrother