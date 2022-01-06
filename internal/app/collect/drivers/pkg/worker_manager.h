#pragma once
#include "board.h"
#include "worker.h"
#include "worker_builder.h"
#include <list>

class WorkerManager
{
private:
	WorkerManager();

	~WorkerManager();

	WorkerManager(const WorkerManager &) = delete;

	WorkerManager &operator=(const WorkerManager &) = delete;

public:
	static WorkerManager &Instance()
	{
		static WorkerManager mgr;
		return mgr;
	}

	int AddBoard(std::shared_ptr<Board> board);

	int DelBoard(std::string resource_id);

	int UpdateBoard(std::shared_ptr<Board> board);

	void SetWorkerBuilder(std::shared_ptr<IWorkerBuilder> builder);

	// std::list<std::shared_ptr<IWorker>> GetWorker(std::string params);

	// int CreateWorker(std::string params);

	void StopAll();

private:
	std::shared_ptr<IWorkerBuilder> worker_builder_ = nullptr;

	std::list<std::shared_ptr<IWorker>> workers_;
};