#pragma once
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

	int AddBoard();

	int GetBus();

	int GreatBus();

	void StopAll();
};