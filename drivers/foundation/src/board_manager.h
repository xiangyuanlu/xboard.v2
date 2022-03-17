#pragma once
#include <list>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "board.h"
#include "board_builder.h"

class BoardManager {
 private:
  BoardManager();

  ~BoardManager();

  BoardManager(const BoardManager &) = delete;

  BoardManager &operator=(const BoardManager &) = delete;

 public:
  static BoardManager &Instance() {
    static BoardManager mgr;
    return mgr;
  }

  /**
   * @brief add board, build board object
   * @param boardInfo board info
   * @return int 成功返回 XX TODO 失败返回XX TODO
   */
  int AddBoard(const BoardInfo &boardInfo);

  int DeleteBoard(std::string resource_id);

  int UpdateBoard(BoardInfo &boardInfo);

  std::shared_ptr<Board> GetBoard(const std::string &resource_id);

  void GetAllBoard(std::vector<std::shared_ptr<Board>> &boardInfos);

  void SetSpotsCommandsBuilder(std::shared_ptr<ISpotsCommandsBuilder> builder) {
    boardbuilder_.SetSpotsCommandsBuilder(builder);
  };

 private:
  void BoardCRUD();  //对board 的添加和删除操作

  bool disposed_ = false;
  std::mutex mtx_board_;
  std::map<std::string, std::shared_ptr<Board>> boards_;

  std::mutex mtxBoardCrud_;
  //待创建,删除的板卡列表
  std::list<BoardInfo> boardCRUDList_;
  std::thread trdBrdCrud_;
  BoardBuilder boardbuilder_;
};