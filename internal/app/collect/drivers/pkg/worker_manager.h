#pragma once
#include "board.h"

class WorkerManager
{
public:
	static WorkerManager &Instance()
	{
		static WorkerManager mgr;
		return mgr;
	}
	WorkerManager();

	~WorkerManager();

	int AddBoard(std::shared_ptr<Board> board);

	int DelBoard(std::string resource_id);

	int UpdateBoard(std::string resource_id);

	int GetBus();

	int GreatBus();

	void StopAll();
};