#pragma once

#include <memory>

#include "internal/pkg/queue/queue.h"

#ifdef LIBGO
#include "third_party/libgo/libgo/coroutine.h"
#else
#include <list>
#include <shared_mutex>
#endif

namespace xbrother {
	namespace xboard {

		class ProcessQueueByChan : public IQueue {
			public:
				ProcessQueueByChan();

				~ProcessQueueByChan();

				explicit ProcessQueueByChan(int capacity);

#ifdef PUSHDIRECT
				bool Push(const uintptr_t &data) override;

				bool Pop(uintptr_t &data) override;

				void PushWait(const uintptr_t &data) override;

				void PopWait(uintptr_t &data) override;
#else
				bool Push(const std::string &data) override;

				bool Pop(std::string &data) override;

				void PushWait(const std::string &data) override;

				void PopWait(std::string &data) override;
#endif

				bool IsFull() override;

				size_t FreeSize() override;

				size_t Size() override;

			private:
#ifdef LIBGO
#ifdef PUSHDIRECT
				std::shared_ptr<co_chan<uintptr_t>> chan_;
#else
				std::shared_ptr<co_chan<std::string>> chan_;		//ring队列
#endif
				co_mutex chanLock_;									//互斥锁
#else
#ifdef PUSHDIRECT
				std::shared_ptr<std::list<uintptr_t>> chan_;
#else
				std::shared_ptr<std::list<std::string>> chan_;		//list队列
#endif
				std::shared_mutex chanLock_;						//互斥锁
				std::condition_variable_any fullCond_;				//
				std::condition_variable_any emptyCond_;				//
#endif
				size_t size_;										//队列长度
				size_t capacity_;									//队列容量
		};

	} // namespace xboard
} // namespace xbrother
