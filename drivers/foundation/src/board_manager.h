#pragma once
#include <list>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "board.h"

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
  // int AddBoard(const BoardInfo &boardInfo);

  template <typename CmdBuilder>
  int AddBoard(const BoardInfo &boardInfo, std::shared_ptr<Board> &board);

  int DeleteBoard(std::string resource_id);
  template <typename CmdBuilder>
  int UpdateBoard(const BoardInfo &boardInfo);
  template <typename CmdBuilder>
  int UpdateTemplate(const std::string &boardType);
  std::shared_ptr<Board> GetBoard(const std::string &resource_id);

  void GetAllBoard(std::vector<std::shared_ptr<Board>> &boardInfos);

  private:
  std::mutex mtx_board_;
  std::map<std::string, std::shared_ptr<Board>> boards_;
};