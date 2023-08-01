#include "b_platform.h"

#include <unistd.h>

#include "common_util.h"
#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"

namespace xbrother {
namespace xboard {

//平台初始化
int BPlatform::InitPlatform(INorthPlatform* pl) {
  if (pl == nullptr) return UNKNOW_ERROR;
  m_pl = pl;
  return SUCCESS_X;
}

int BPlatform::SubscribeSpotValue() {
  int ret = m_pl->SubscribeValue(m_valueQueue);
  if (ret != SUCCESS_X) {
    Error("bnorth subscribeValue failed:{}", getErrMsg(ret));
    return ret;
  }
  Info("bnorth subscribeValue success");
  return SUCCESS_X;
}

int BPlatform::SubscribeEvent() {
  int ret = m_pl->SubscribeEvent(m_eventQueue);
  if (ret != SUCCESS_X) {
    Error("bnorth subscribeEvent failed:{}", getErrMsg(ret));
    return ret;
  }
  Info("bnorth subscribeEvent success");
  return SUCCESS_X;
}

int BPlatform::StartPlatformThreads() {
  if (m_runFlag) return SUCCESS_X;
  m_runFlag = true;

  Info("{}", __FUNCTION__);
  int ret;
  if ((ret = SubscribeSpotValue()) != SUCCESS_X) return ret;
  if ((ret = SubscribeEvent()) != SUCCESS_X) return ret;

  if (m_valueThread.joinable()) m_valueThread.join();
  std::thread thread_recv_value(&BPlatform::RecvSpotValue, this);
  m_valueThread.swap(thread_recv_value);

  if (m_eventThread.joinable()) m_eventThread.join();
  std::thread thread_recv_event(&BPlatform::RecvEvent, this);
  m_eventThread.swap(thread_recv_event);

  return SUCCESS_X;
}

void BPlatform::StopPlatformThreads() {
  Info("{}", __FUNCTION__);
  m_runFlag = false;
  if (m_valueThread.joinable()) m_valueThread.join();
  if (m_eventThread.joinable()) m_eventThread.join();
}

int BPlatform::Control(const std::string& spot_id, const std::string& value) {
  Info("bnorth: control spot resource_id:{} value:{}", spot_id, value);
  return m_pl->Control(spot_id, value);
}

//字符串封装成xboard的success回包
void BPlatform::AdvancedSuccess(std::string& body) {
  nlohmann::json jsonData = {{"error_code", "00"}, {"error_msg", "success"}, {"data", body}};
  body = jsonData.dump();
}

// json添加xboard的success信息
nlohmann::json BPlatform::GetSuccessMsg() { return {{"error_code", "00"}, {"error_msg", "success"}}; }

//封装成xboard的Error回包
void BPlatform::AdvancedError(std::string& body) {
  std::string respHeader = "{\"error_code\":\"-1\",\"error_msg\":\"";
  body.insert(body.begin(), respHeader.begin(), respHeader.end());
  body += "\"}";
}

void BPlatform::RecvSpotValue() {
  pthread_setname_np(pthread_self(), "bnorth_value");

  Info("bnorth: start receive spot value...");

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

  while (m_runFlag) {
#ifdef PUSHDIRECT
    hasValue = m_valueQueue->Pop(wrapper);
    if (hasValue) {
      UpdateValue(wrapper->boardinfo, wrapper->spotvalues);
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
      UpdateValue(boardInfo, spotValues);
    }
#endif
    else {
      std::this_thread::sleep_for(std::chrono::milliseconds(1000));
    }
  }
  //退出线程，自动取消订阅
  m_pl->UnSubscribeValue(m_valueQueue);
  Info("bnorth: stop receive spot value");
}

void BPlatform::RecvEvent() {
  pthread_setname_np(pthread_self(), "bnorth_event");

  Info("bnorth: start receive spot event...");

  bool hasValue = false;
  std::shared_ptr<EventInfo> wrapper;

  while (m_runFlag) {
    hasValue = m_eventQueue->PopEvent(wrapper);

    if (hasValue) {
      PushEvent(wrapper);
    } else {
      std::this_thread::sleep_for(std::chrono::milliseconds(1000));
    }
  }
  //退订
  m_pl->UnSubscribeEvent(m_eventQueue);

  Info("==========>Stop RecvEvent success");
}

//更新测点值
void BPlatform::UpdateValue(const std::shared_ptr<SpotValue>& boardValue,
                            const std::shared_ptr<std::vector<SpotValue>>& spotValues) {
  m_spotCache.UpdateValue(boardValue, spotValues);
  for (auto& spot : *spotValues.get()) {
    auto handle = m_storageMgr->GetStorageHandle(spot.resource_id);
    if (handle) handle->Storage(spot);
  }
}

}  // namespace xboard
}  // namespace xbrother