#pragma once

#include <string>

namespace xbrother {

	class IQueue {
		public:
			IQueue() {}

			virtual ~IQueue() {}

			virtual bool Push(std::string &data) = 0;

			virtual bool Pop(std::string &data) = 0;

			virtual bool IsFull() = 0;
	};

} // namespace xbrother
