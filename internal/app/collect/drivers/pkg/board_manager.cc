#include "board_manager.h"
#include "../../devtmpl/load_template.h"
#include "../pkg/board.h"

BoardManager::BoardManager() {

}

BoardManager::~BoardManager() {

}

int BoardManager::AddBoard(shard_ptr<BoardInfo> boardInfo) {
    //加载驱动点表，创建测点设备信息等
    shared_ptr<boardTemplate> template = LoadManage::Load(boardInfo->driver);

    //生成board
    Board board;
    board.board_info_ = boardInfo;
    board.is_capture_packet_ = false;
    


}

int BoardManager::DeleteBoard(string resource_id) {

}

int BoardManager::UpdateBoard(shard_ptr<BoardInfo> boardInfo) {

}

std::shared_ptr<BoardInfo> BoardManager::GetBoard(const std::string &resource_id) {

}

void BoardManager::GetAllBoard(std::vector<std::shared_ptr<BoardInfo>> &boards) {

}
