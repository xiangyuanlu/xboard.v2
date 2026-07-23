#include "blob_file_mgr.h"

#include <map>

#include "pkg/util/log/log.h"
namespace xbrother {
namespace xboard {

BlobFlieMgr::BlobFlieMgr() {}

BlobFlieMgr::~BlobFlieMgr() {}
int BlobFlieMgr::open(const std::string& ip, int port, const std::string& guid, const std::string& param) {
  std::lock_guard<std::mutex> lock(clientsMutex);
  std::string key;
  std::map<std::string, std::string> paramResult;
  int start_pos = 0;
  int end_pos = 0;
  while (end_pos != std::string::npos) {
    end_pos = param.find("&", start_pos);
    std::string tempStr = param.substr(start_pos, end_pos);
    start_pos = end_pos + 1;
    std::string name = tempStr.substr(0, tempStr.find("="));
    std::string value = tempStr.substr(tempStr.find("=") + 1);

    paramResult[name] = value;
  }
  if (paramResult.find("Key") == paramResult.end()) return -1;
  key = paramResult["Key"];
  std::string fileName = key.substr(key.rfind("|") + 1);
  std::string resource_id = key.substr(0, key.find("|"));

  for (auto it = clientsMap.begin(); it != clientsMap.end();) {
    if (it->second.ip == ip) {
      Info("close previous blob connection before open, key:{}", it->first);
      it->second.client->close();
      it = clientsMap.erase(it);
    } else {
      ++it;
    }
  }

  BlobClientInfo bInfo;
  std::string url = "http://" + ip + ":" + std::to_string(port) + "/buckets/comtrade/objects/" + fileName;
  bInfo.client = c_client_factory::instance().new_client();
  bInfo.client->AddHeader("User-Agent", "xboard-north-client");
  bInfo.client->AddHeader("Transfer-Encoding", "chunked");
  bInfo.client->AddHeader("Guid", guid);
  bInfo.client->AddHeader("ResourceID", resource_id);
  bInfo.client->AddHeader("Accept-Encoding", "gzip");
  bInfo.ip = ip;

  if (!bInfo.client->Open(url)) {
    bInfo.client->close();
    Info("fail to push blob, url {}", url);
    return -1;
  }
  bInfo.resource_id = resource_id;
  key += ip;
  auto result = clientsMap.emplace(key, bInfo);
  if (!result.second) {
    bInfo.client->close();
    Error("save blob connection failed, duplicate key:{}", key);
    return -1;
  }
  return 0;
}
int BlobFlieMgr::write(const std::string& url, const std::string& param,
                       const std::string& ip) {
  std::lock_guard<std::mutex> lock(clientsMutex);
  std::string key;
  std::map<std::string, std::string> paramResult;
  int start_pos = 0;
  int end_pos = 0;
  std::string paStr = url.substr(url.find("?") + 1);
  while (end_pos != std::string::npos) {
    end_pos = paStr.find("&", start_pos);
    std::string tempStr = paStr.substr(start_pos, end_pos);
    start_pos = end_pos + 1;
    std::string name = tempStr.substr(0, tempStr.find("="));
    std::string value = tempStr.substr(tempStr.find("=") + 1);

    paramResult[name] = value;
  }

  if (paramResult.find("Key") == paramResult.end()) return -1;
  key = paramResult["Key"];

  key += ip;
  auto it = clientsMap.find(key);
  if (it == clientsMap.end()) return -1;
  bool b = it->second.client->SenChunk(param);
  if (!b) {
    Error("http send msg to server fail! key:{}", key);
    it->second.client->close();
    clientsMap.erase(it);
    return -1;
  }
  it->second.md5.upgradeData(param);
  Info("file send successfully!");
  return 0;
}
int BlobFlieMgr::close(const std::string& param, const std::string& ip) {
  std::lock_guard<std::mutex> lock(clientsMutex);
  std::string key;
  std::map<std::string, std::string> paramResult;
  int start_pos = 0;
  int end_pos = 0;
  while (end_pos != std::string::npos) {
    end_pos = param.find("&", start_pos);
    std::string tempStr = param.substr(start_pos, end_pos);
    start_pos = end_pos + 1;
    std::string name = tempStr.substr(0, tempStr.find("="));
    std::string value = tempStr.substr(tempStr.find("=") + 1);
    paramResult[name] = value;
  }

  if (paramResult.find("Key") == paramResult.end()) return -1;
  key = paramResult["Key"];

  key += ip;
  auto it = clientsMap.find(key);
  if (it != clientsMap.end()) {
    it->second.client->close(it->second.md5.toStr());
    clientsMap.erase(it);
  }

  return 0;
}
}  // namespace xboard
}  // namespace xbrother
