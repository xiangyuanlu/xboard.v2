//
// Created by zhangyongchang on 2019/8/16.
//

#ifndef XBOARD_CM_HTTP_H
#define XBOARD_CM_HTTP_H

#include <memory>
#include <vector>

#include "lib/http_client/http_client.h"

#include "cmjson.h"

namespace xbrother {
namespace resource {
class CMHttp : public IResource {
  public:
    CMHttp();

    ~CMHttp() override;

    std::shared_ptr<IBoardItem> QueryBoardByResourceID(const std::string &resourceID) override;

    bool GetAllBoards(BoardItems &items) override;

    void AddBoard(const std::unordered_map<std::string, std::string> &info) override;

    void DelBoard(const std::string &resource_id) override;

    bool Init(std::unordered_map<std::string, std::string> &params);

  private:
    int port_;
    int timeout_;
    int retry_times_;
    std::string addr_;
    std::string list_uri_;
    std::string info_uri_;
    std::vector<std::shared_ptr<IBoardItem>> list_;

    void getInfo(const std::string &resourceID, std::string &info);
};
} // namespace resource
} // namespace xbrother

#endif //XBOARD_CM_HTTP_H
