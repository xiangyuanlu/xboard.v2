#pragma once

#include <deque>
#include <thread>

#include "internal/app/app.h"
#include "internal/pkg/config/tsdbconf.h"
#include "internal/pkg/proto/tsdb/tsdb.pb.h"
#include "internal/pkg/queue/queue.h"
#include "internal/app/event/event_app.h"
#include "internal/pkg/tsdb/tsdb.h"

using google::protobuf::Empty;
using internal::pkg::proto::tsdb::GetHistoryDataReq;
using internal::pkg::proto::tsdb::GetHistoryDataResp;
using internal::pkg::proto::tsdb::GetTsdbConfigResp;
using internal::pkg::proto::tsdb::PostTsdbConfigReq;

namespace xbrother {
namespace xboard {

class TsdbApp : public IApp, public ITsdb {
 public:
  TsdbApp();

  ~TsdbApp() override;

  static TsdbApp* GetInstance();

  int Init(IAppContext* cfg) override;

  int Start() override;

  int Stop() override;

  std::string GetName() override;

  std::string GetVersion() override;

  int GetHistoryData(std::vector<std::string>& ids, uint64_t begin,
                     uint64_t end,
                     std::unordered_map<std::string, std::vector<SpotValue>>&
                         res2values) override;

 public:
  // RPC接口
  int GetHistoryData(const GetHistoryDataReq* request,
                     GetHistoryDataResp* response);
  int GetTsdbConfig(const Empty* request, GetTsdbConfigResp* response);
  int PostTsdbConfig(const PostTsdbConfigReq* request, Empty* response);

  int IsTsdbMount(std::string& mountPath);

 private:
  //从配置数据库获取存储动态配置，如果不存在则采用默认配置
  int getTsdbConfigFromDbOrDefault(StorageDynamicConf& dynamicConf);

  //数据存储函数
  void storageFunc(int threadNum);

  //设置存储配置更新标志
  void setTsdbUpdateFlag(bool flag);

  //检查是否满足存储策略
  bool isStoragePolicySatisfy(const SpotValue& sv,
                              const StorageDynamicConf& dynamicConf);

  //检查测点值是否发生变化（仅记录变化点）
  bool isValueChanged(const SpotValue& sv);

  //补点：将稀疏的变化点按 1 分钟间隔补成连续时间序列
  void interpolateToMinuteInterval(
      std::unordered_map<std::string, std::vector<SpotValue>>& res2values,
      uint64_t begin, uint64_t end);

 private:
  static TsdbApp* g_pTsdbApp;                     // TSDB服务单例
  std::atomic<bool> isStarted;                    //服务启动标志
  std::shared_ptr<TsdbConf> cfg_;                 //服务配置
  std::string mountPath_;                         // TF卡挂载目录
  std::vector<std::thread> storageThreadPool_;    //数据存储线程池
  std::deque<std::atomic<bool>> tsdbUpdateFlag_;  //存储配置更新标志
  std::atomic<bool> storageThreadPoolStatus_;     //数据存储线程池状态
  std::shared_ptr<IQueue> valueQueue_;            //上游的数据队列
  uint64_t startTimeStamp_;                       //服务启动时间
  std::unordered_map<std::string, uint32_t> res2Time_;  //测点最近一次存储时间
  std::mutex res2TimeLock_;                             //互斥锁
  std::unordered_map<std::string, std::string> lastStoredValue_;  //上次存储的值
  std::mutex lastStoredValueLock_;                                 //值变化检测互斥锁
  bool useLocalStroage;  //本地空间存储标志
  EventApp* m_eventApp;
#ifdef PUSHDIRECT
  std::mutex pushLock_;
#endif
};

#ifdef __cplusplus
extern "C" {
#endif
IApp* CreateApp();
#ifdef __cplusplus
}
#endif

}  // namespace xboard
}  // namespace xbrother
