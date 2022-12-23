#pragma once

#include <list>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "board.h"
class IEC61850BoardManager {
 private:
  IEC61850BoardManager();

  ~IEC61850BoardManager();

  IEC61850BoardManager(const IEC61850BoardManager &) = delete;

  IEC61850BoardManager &operator=(const IEC61850BoardManager &) = delete;

 public:
  static IEC61850BoardManager &Instance() {
    static IEC61850BoardManager mgr;
    return mgr;
  }

  /**
   * @brief add board, build board object
   * @param boardInfo board info
   * @return int 成功返回 XX TODO 失败返回XX TODO
   */
  // int AddBoard(const BoardInfo &boardInfo);

  int AddBoard(const BoardInfo &boardInfo, std::shared_ptr<Board> &board);

  int DeleteBoard(std::string resource_id);

  int UpdateBoard(const BoardInfo &boardInfo);

  int UpdateTemplate(const std::string &boardType);
  std::shared_ptr<Board> GetBoard(const std::string &resource_id);

  void GetAllBoard(std::vector<std::shared_ptr<Board>> &boardInfos);

 private:
  std::mutex mtx_board_;
  std::map<std::string, std::shared_ptr<Board>> boards_;
};