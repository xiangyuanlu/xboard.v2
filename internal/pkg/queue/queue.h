#pragma once

#include <string>

namespace xbrother {
	namespace xboard {

		class IQueue {
			public:
				IQueue(int capacity) {};

				virtual ~IQueue() {};

				virtual bool Push(std::string &data) = 0;

				virtual bool Pop(std::string &data) = 0;
		};

	} // namespace xboard
} // namespace xbrother
