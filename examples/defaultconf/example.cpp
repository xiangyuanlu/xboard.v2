#include <fstream>
#include <memory>

#include "internal/pkg/config/envconf.h"

#include "configs/config_json.h"

int main(int argc, char *argv[]) {
	std::ofstream out;

	out.open("env.json");
	out << env_json;
	out.close();

	auto envCfg = std::make_shared<xbrother::EnvConf>();
	xpack::json::decode(env_json, *envCfg);

	out.open("agents.json");
	out << envCfg->ReplaceString(agents_json);
	out.close();

	out.open("api.json");
	out << envCfg->ReplaceString(api_json);
	out.close();

	out.open("apps.json");
	out << envCfg->ReplaceString(apps_json);
	out.close();

	out.open("collect.json");
	out << envCfg->ReplaceString(collect_json);
	out.close();

	out.open("grpc.json");
	out << envCfg->ReplaceString(grpc_json);
	out.close();

	out.open("interprete_C02.json");
	out << envCfg->ReplaceString(interprete_C02_json);
	out.close();

	out.open("leveldb.json");
	out << envCfg->ReplaceString(leveldb_json);
	out.close();

	out.open("north_fail_queue.stxxl");
	out << envCfg->ReplaceString(north_fail_queue_stxxl);
	out.close();

	out.open("north.json");
	out << envCfg->ReplaceString(north_json);
	out.close();

	out.open("norths.json");
	out << envCfg->ReplaceString(norths_json);
	out.close();

	out.open("process.json");
	out << envCfg->ReplaceString(process_json);
	out.close();

	out.open("processors.json");
	out << envCfg->ReplaceString(processors_json);
	out.close();

	out.open("schedule_simple.json");
	out << envCfg->ReplaceString(schedule_simple_json);
	out.close();

	out.open("sqlite.json");
	out << envCfg->ReplaceString(sqlite_json);
	out.close();

	out.open("strategy.json");
	out << envCfg->ReplaceString(strategy_json);
	out.close();

	out.open("tsdb.json");
	out << envCfg->ReplaceString(tsdb_json);
	out.close();

	out.open("xboard.json");
	out << envCfg->ReplaceString(xboard_json);
	out.close();

	return 0;
}

