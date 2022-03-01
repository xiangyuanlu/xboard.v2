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

				bool Push(std::string &data) override;

				bool Pop(std::string &data) override;

				bool IsFull() override;

			private:
#ifdef LIBGO
				std::shared_ptr<co_chan<std::string>> chan_;		//ring队列
				co_mutex chanLock_;									//互斥锁
#else
				std::shared_ptr<std::list<std::string>> chan_;		//list队列
				std::shared_mutex chanLock_;						//互斥锁
#endif
				size_t size_;										//队列长度
				size_t capacity_;									//队列容量
		};

	} // namespace xboard
} // namespace xbrother
