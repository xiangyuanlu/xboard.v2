#pragma once
class BoardManager
{
public:
	BoardManager();

	~BoardManager();

	int AddBoard();

	int DeleteBoard();

	int UpdateBoard();

	std::shared_ptr<BoardInfo> GetBoard(const std::string &resourceID);

	void GetAllBoard(std::vector<std::shared_ptr<BoardInfo>> &boards);

};