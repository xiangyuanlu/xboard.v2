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

  template <typename CmdExe>
  int AddBoard(const BoardInfo &boardInfo);

  int DeleteBoard(std::string resource_id);

  int UpdateBoard(BoardInfo &boardInfo);

  int UpdateTemplate(const std::string &boardType);
  std::shared_ptr<Board> GetBoard(const std::string &resource_id);

  void GetAllBoard(std::vector<std::shared_ptr<Board>> &boardInfos);

  void SetSpotsCommandsBuilder(std::shared_ptr<ISpotsCommandsBuilder> builder) {
    if (boardbuilder_ != nullptr) {
      boardbuilder_->SetSpotsCommandsBuilder(builder);
    }
  };

  void SetBoardBuilder(std::shared_ptr<IBoardBuilder> builder) { boardbuilder_ = builder; };

 private:
  std::mutex mtx_board_;
  std::map<std::string, std::shared_ptr<Board>> boards_;

    std::shared_ptr<IBoardBuilder> boardbuilder_;
};