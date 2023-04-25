#pragma once

#include <cinatra.hpp>
#include <memory>
#include <mutex>
#include <vector>

#include "pkg/cmdbapi/resource.h"

namespace xbrother {
namespace resource {

class CMHttpKE : public IResource {
  public:
  CMHttpKE();

  ~CMHttpKE() override;

  int Init(const std::unordered_map<std::string, std::string> &params) override;
  int Init(const std::string &path, const std::string &ip, int port, int retry_times, int timeout, int per_count, const std::string &list_uri,
           const std::string &info_uri, const std::string &count_uri) override;

  std::shared_ptr<IBoardItem> QueryBoardByResourceID(const std::string &resourceID) override;

  int GetAllBoards(std::shared_ptr<IBoardItems> &items) override;

  void AddBoard(IBoardItem &info) override;

  void DelBoard(const std::string &resource_id) override;

  private:
  int port_;                                  //端口
  int timeout_;                               //超时
  int retry_times_;                           //重试次数
  int per_count_;                             //单词获取设备数
  std::string addr_;                          // IP
  std::string list_uri_;                      //获取设备列表API
  std::string info_uri_;                      //获取设备信息API
  std::shared_ptr<BoardItems4KE> bis;         //设备列表
  std::mutex lock_;                           //设备列表互斥锁
  std::shared_ptr<cinatra::http_client> cli;  // http客户端
  void getInfo(const std::string &resourceID, std::string &info);

  int getList(int num, int size, std::string &info);
};

}  // namespace resource
}  // namespace xbrother
