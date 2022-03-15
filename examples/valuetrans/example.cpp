#include <iostream>

#include "internal/pkg/util/valuetrans.h"

#include "third_party/grpc/third_party/protobuf/src/google/protobuf/util/json_util.h"

using google::protobuf::util::MessageToJsonString;

int main(int argc, char *argv[]) {
	uint64_t t = time(nullptr);
	SpotValue v("0_101_1", "123", Normal, t);

	std::cout << v.resource_id << std::endl;
	std::cout << v.status << std::endl;

	internal::pkg::proto::common::SpotValue sv;
	SpotValue_Agent2Proto(v, &sv);

	std::cout << sv.resource_id() << std::endl;
	std::cout << sv.status() << std::endl;

	std::string json;
	MessageToJsonString(sv, &json);
	std::cout << json << std::endl;

	return 0;
}

