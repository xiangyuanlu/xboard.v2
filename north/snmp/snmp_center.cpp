#include "snmp_center.h"

#include "internal/pkg/proto/common/common.pb.h"
#include "internal/pkg/util/valuetrans.h"
#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"
namespace xbrother {
namespace xboard {

int SnmpCenter::InitNorth(INorthPlatform* pl) {
  Info("{} begin", __FUNCTION__);
  if (pl != nullptr) {
    m_pl = pl;
  } else {
    return -1;
  }

  StartSnmp("param");
  return 0;
}

int SnmpCenter::FreeNorth() {
  Info("{} begin", __FUNCTION__);
  return 0;
}

// srevice start
bool SnmpCenter::StartSnmp(std::string param) {
  MibManager::GetInstance()->init();
  //订阅spotvalue队列，之后会开始收到alue
  m_pl->SubscribeValue(m_valueQueue);

  SnmpService::GetInstance().Init(param);
  SnmpService::GetInstance().Start();
  return true;
}

bool SnmpCenter::StopSnmp() { SnmpService::GetInstance().Stop(); }

// snmp的北向只有开关，没有add
int SnmpCenter::AddOption(const XnorthOption& option) { return SUCCESS_X; }

// update snmp service, restart service
int SnmpCenter::UpdateOption(const XnorthOption& option) {
  std::string param = "port=161;version=1";  // trans option -> param
  SnmpService::GetInstance().Update(param);
  return SUCCESS_X;
}

// as stop snmp service
int SnmpCenter::DeleteOption(const XnorthOption& option) { return SUCCESS_X; }

int SnmpCenter::StartOption(const XnorthOption& option) {
  std::string param = "port=161;version=1";  // trans option -> param
  return StartSnmp(param);
}

int SnmpCenter::StopOption(const XnorthOption& option) { return SUCCESS_X; }

std::string SnmpCenter::TransterOption(const XnorthOption& option) {
  // TODO:组装成snmp所需要的param,such as: port=162;comminuty=public;version=1
  return option.guid() + option.target() + option.name();
}

void SnmpCenter::RecvSpotValue() {
  //等先拉设备信息
  std::this_thread::sleep_for(std::chrono::milliseconds(5000));

  Info("running {}", __FUNCTION__);
  bool hasValue = false;
#ifdef PUSHDIRECT
  //使用SpotValueWrapper直接解析,实际是走这里的
  std::shared_ptr<SpotValueWrapper> wrapper;
#else
  //没有进一步加工，可认为同PUSHDIRECT

  int spotSize = 0;
  std::string data;
  std::shared_ptr<SpotValue> boardInfo;
  std::shared_ptr<std::vector<SpotValue>> spotValues;
  PushValueReq request;
#endif

  while (m_runSpotValue) {
#ifdef PUSHDIRECT
    hasValue = m_valueQueue->Pop(wrapper);
    if (hasValue) {
      updateValue(wrapper->boardinfo, wrapper->spotvalues);
    }
#else
    hasValue = m_valueQueue->Pop(data);
    if (hasValue) {
      //解包队列数据，如果失败则直接丢弃数据
      if (!request.ParseFromString(data)) {
        Error("ParseFromString failed");
        continue;
      }
      //转成内部结构
      SpotValue_Proto2Agent(request.board(), boardInfo.get());
      spotSize = request.spots_size();
      spotValues->resize(spotSize);
      for (int i = 0; i < spotSize; ++i) {
        SpotValue_Proto2Agent(request.spots(i), &spotValues->at(i));
      }
      updateValue(boardInfo, spotValues);
    }
#endif
    else {
      std::this_thread::sleep_for(std::chrono::milliseconds(1000));
    }
  }
  //退订，防止m_valueQueue膨胀
  m_pl->UnSubscribeValue(m_valueQueue);

  Info("==========>Stop RecvSpotValue success");
}

//交由MibManager更新测点值，boardInfo暂时没有使用到
void SnmpCenter::updateValue(
    std::shared_ptr<SpotValue> boardInfo,
    std::shared_ptr<std::vector<SpotValue>> spotValues) {
  return MibManager::GetInstance()->processSpotValue(spotValues);
}

}  // namespace xboard
}  // namespace xbrother