#pragma once

#include "c_http_client.h"
#include "pkg/util/md5/md5.h"

namespace xbrother {
namespace xboard {
struct BlobClientInfo {
  std::shared_ptr<c_http_client> client;
  std::string resource_id;
  MD5 md5;
};
class BlobFlieMgr {
  private:
  BlobFlieMgr();

  ~BlobFlieMgr();

  BlobFlieMgr(const BlobFlieMgr&) = delete;

  BlobFlieMgr& operator=(const BlobFlieMgr&) = delete;

  public:
  static BlobFlieMgr& Instance() {
    static BlobFlieMgr mgr;
    return mgr;
  }

  public:
  //录波文件推送接口
  int open(const std::string& ip, int port, const std::string& guid, const std::string& param);
  int write(const std::string& url, const std::string& param);
  int close(const std::string& param);

  private:
  std::unordered_map<std::string, BlobClientInfo> clientsMap;
};
}  // namespace xboard
}  // namespace xbrother