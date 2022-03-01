#include <iostream>

#include "internal/pkg/util/valuetrans.h"

int main(int argc, char *argv[]) {
	uint64_t t = time(nullptr);
	SpotValue v("0_101_1", "123", Normal, t);

	std::cout << v.resource_id << std::endl;
	std::cout << v.status << std::endl;

	internal::pkg::proto::common::SpotValue sv;
	//sv.set_resource_id(v.resource_id);
	//sv.set_value(v.value);
	//sv.set_time(v.timestamp);
	//sv.set_status(v.status);
	SpotValue_Agent2Proto(v, &sv);

	std::cout << sv.resource_id() << std::endl;
	std::cout << sv.status() << std::endl;

	return 0;
}

