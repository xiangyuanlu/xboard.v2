#pragma once
class BoardManager
{
public:
	BoardManager();

	~BoardManager();

	static BoardManager &Instance()
	{
		static BoardManager mgr;
		return mgr;
	}

	int AddBoard(shard_ptr<BoardInfo> boardInfo);

	int DeleteBoard(string resource_id);

	int UpdateBoard(shard_ptr<BoardInfo> boardInfo);

	std::shared_ptr<BoardInfo> GetBoard(const std::string &resource_id);

	void GetAllBoard(std::vector<std::shared_ptr<BoardInfo>> &boardInfos);


	private:

	map<string, Board> boards_;

};