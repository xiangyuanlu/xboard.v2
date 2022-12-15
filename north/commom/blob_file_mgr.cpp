#include "blob_file_mgr.h"

#include "pkg/util/log/log.h"
namespace xbrother {
namespace xboard {

BlobFlieMgr::BlobFlieMgr() {}

BlobFlieMgr::~BlobFlieMgr() {}
int BlobFlieMgr::open(const std::string& ip, int port, const std::string& guid, const std::string& param) {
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
    return -1;
  }
  bInfo.resource_id = resource_id;
  auto iter = clientsMap.find(key);
  if (iter == clientsMap.end()) {
    std::vector<BlobClientInfo> tem = std::vector<BlobClientInfo>();
    tem.push_back(bInfo);
    clientsMap.emplace(key, tem);
  } else {
    auto tem = iter->second;
    tem.push_back(bInfo);
    clientsMap[key] = tem;
  }
  return 0;
}
int BlobFlieMgr::write(const std::string& url, const std::string& param,
                       const std::string& ip) {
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

  if (clientsMap.find(key) == clientsMap.end()) return -1;
  for (auto& clientInfo : clientsMap[key]) {
    if (clientInfo.ip == ip) {
      bool b = clientInfo.client->SenChunk(param);
      if (!b) {
        Error("http send msg to server fail! key:{}", key);
        return -1;
      }
      clientInfo.md5.upgradeData(param);
      Info("file send successfully!url : {}", url);
    }
  }
  return 0;
}
int BlobFlieMgr::close(const std::string& param) {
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
  if (clientsMap.find(key) != clientsMap.end()) {
    for (auto clientInfo : clientsMap[key]) {
      clientInfo.client->close(clientInfo.md5.toStr());
    }
    clientsMap.erase(key);
  }
  return 0;
}
}  // namespace xboard
}  // namespace xbrother