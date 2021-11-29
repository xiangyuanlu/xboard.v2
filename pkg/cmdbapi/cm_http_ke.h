//
// Created by zhangyongchang on 2020/5/6.
//

#ifndef XBOARD_CM_HTTP_KE_H
#define XBOARD_CM_HTTP_KE_H
#include <memory>
#include <vector>
#include <mutex>

#include "Poco/JSON/Parser.h"

#include "lib/http_client/http_client.h"
#include "lib/http_client/http_poco_client.h"

#include "cmjson.h"

namespace xbrother {
namespace resource {
class CMHttpKE : public IResource{
  public:
    CMHttpKE();

    ~CMHttpKE() override;

    std::shared_ptr<IBoardItem> QueryBoardByResourceID(const std::string &resourceID) override;

    bool GetAllBoards(BoardItems &items) override;

    void AddBoard(const std::unordered_map<std::string, std::string> &info) override;

    void DelBoard(const std::string &resource_id) override;

    bool Init(std::unordered_map<std::string, std::string> &params);

  private:
    int port_;
    int timeout_;
    int retry_times_;
    int per_count_;
    std::mutex lock_;
    std::string addr_;
    std::string list_uri_;
    std::string count_uri_;
    std::string info_uri_;
    std::vector<std::shared_ptr<IBoardItem>> list_;

    void getInfo(const std::string &resourceID, std::string &info);

    void getInfoPoco(const std::string &resourceID, std::string &info);

    std::shared_ptr<BoardItemJson> parseBoard(Poco::JSON::Object::Ptr data);

    int getBoardCount();

    bool getList(int num, int size, std::string &info);

    bool getListPoco(int num, int size, std::string &info);
};
} // namespace resource
} // namespace xbrother

#endif //XBOARD_CM_HTTP_KE_H
