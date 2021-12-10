#pragma once
#include <map>
#include <string>
#include <thread>
#include <vector>

#include "board.h"
#include "board_builder.h"

class BoardManager {
 public:
  BoardManager();

  ~BoardManager();

  static BoardManager &Instance() {
    static BoardManager mgr;
    return mgr;
  }

  /**
   * @brief add board, build board object
   * @param boardInfo board info
   * @return int 成功返回 XX TODO 失败返回XX TODO
   */
  int AddBoard(std::shared_ptr<BoardInfo> boardInfo);

  int DeleteBoard(std::string resource_id);

  int UpdateBoard(std::shared_ptr<BoardInfo> boardInfo);

  std::shared_ptr<BoardInfo> GetBoard(const std::string &resource_id);

  void GetAllBoard(std::vector<std::shared_ptr<BoardInfo>> &boardInfos);

  void SetSpotsCommandsBuilder(std::shared_ptr<ISpotsCommandsBuilder> builder) {
    boardbuilder_.SetSpotsCommandsBuilder(builder);
  };

 private:
  std::map<std::string, std::shared_ptr<Board>> boards_;
  BoardBuilder boardbuilder_;
};