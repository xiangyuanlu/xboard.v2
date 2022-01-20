#include "abstract_agent.h"

#include "string_util.h"

using namespace std;

int AbstractAgent::Start() {
  //
  return 0;
}

int AbstractAgent::Stop() { return 0; }

int AbstractAgent::AddBoard(shared_ptr<Board> board) {
  boards_.push_back(board);
  return 0;
}

int AbstractAgent::DelBoard(string resource_id) {
  auto iter = boards_.begin();
  for (iter; iter != boards_.end(); iter++) {
    if ((*iter)->board_info_->resource_id == resource_id) {
      boards_.erase(iter);
      break;
    }
  }
  return 0;
}

int AbstractAgent::UpdateBoard(shared_ptr<Board> board) {
  DelBoard(board->board_info_->resource_id);
  AddBoard(board);
  return 0;
}

int AbstractAgent::Match(string params) {
  map<string, string> paramMap;
  SplitStringToMap(params, ';', '=', paramMap);

  if (paramMap.size() != params_.size()) {
    return -1;
  }

  for (auto &iter : paramMap) {
    if (params_.find(iter.first) == params_.end() ||
        params_[iter.first] != iter.second) {
      return -1;
    }
  }
  return 0;
}
