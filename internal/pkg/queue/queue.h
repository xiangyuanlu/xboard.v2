#pragma once

#include <string>

namespace xbrother {

	class IQueue {
		public:
			IQueue() {}

			virtual ~IQueue() {}

#ifdef PUSHDIRECT
			virtual bool Push(const uintptr_t &data) = 0;

			virtual bool Pop(uintptr_t &data) = 0;

			virtual void PushWait(const uintptr_t &data) = 0;

			virtual void PopWait(uintptr_t &data) = 0;
#else
			virtual bool Push(const std::string &data) = 0;

			virtual bool Pop(std::string &data) = 0;

			virtual void PushWait(const std::string &data) = 0;

			virtual void PopWait(std::string &data) = 0;
#endif

			virtual bool IsFull() = 0;

			virtual size_t FreeSize() = 0;

			virtual size_t Size() = 0;
	};

} // namespace xbrother
