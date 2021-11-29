#pragma once

#include <string>
#include <unordered_map>

#include "resource.h"

namespace xbrother {
namespace resource {
class BoardItemJson : public IBoardItem {
  public:
    BoardItemJson();

    ~BoardItemJson();

    std::string ResourceID();

    std::string Transfer();

    void SetValue(const std::string &key, const std::string &value);

    bool IsCollect();

    bool IsDeleted();

    std::string Protocol();

    std::string GetInfoByKey(const std::string key);

    void updateCollect();

  private:
    bool collect_;
    std::unordered_map<std::string, std::string> values_;
};

class Cmjson : public IResource {
  public:
    Cmjson(const std::string &filepath);

    ~Cmjson();

    bool Init();

    std::shared_ptr<IBoardItem> QueryBoardByResourceID(const std::string &resourceID) override;

    bool GetAllBoards(BoardItems &items) override;

    void AddBoard(const std::unordered_map<std::string, std::string> &info) override;

    void DelBoard(const std::string &resource_id) override;

  private:
    std::string path_;
};

} // namespace resource
} // namespace xbrothe 
