#pragma once

const std::string agents_json =
"{\n" \
"\t\"agents\": [\n" \
"\t\t{\n" \
"\t\t\t\"name\": \"ModbusAgent\",\n" \
"\t\t\t\"desc\": \"modbus协议采集代理组件\",\n" \
"\t\t\t\"plugin\": \"libmodbus_driver.so\",\n" \
"\t\t\t\"version\": \"0.0.1\",\n" \
"\t\t\t\"updated_at\": 1646480106,\n" \
"\t\t\t\"protocols\": [\n" \
"\t\t\t\t\"modbusRTU\",\n" \
"\t\t\t\t\"modbusRTU_HALF\",\n" \
"\t\t\t\t\"modbusRTU_PDU\",\n" \
"\t\t\t\t\"modbusTCP\",\n" \
"\t\t\t\t\"modbusASCII\"\n" \
"\t\t\t],\n" \
"\t\t\t\"path\": \"local\"\n" \
"\t\t},\n" \
"\t\t{\n" \
"\t\t\t\"name\": \"LecsAgent\",\n" \
"\t\t\t\"desc\": \"lecs协议采集代理组件\",\n" \
"\t\t\t\"plugin\": \"liblecs_driver.so\",\n" \
"\t\t\t\"version\": \"0.0.1\",\n" \
"\t\t\t\"updated_at\": 1646480106,\n" \
"\t\t\t\"protocols\": [\n" \
"\t\t\t\t\"lecs\",\n" \
"\t\t\t\t\"lecsExtend\"\n" \
"\t\t\t],\n" \
"\t\t\t\"path\": \"local\"\n" \
"\t\t},\n" \
"\t\t{\n" \
"\t\t\t\"name\": \"SantakAgent\",\n" \
"\t\t\t\"desc\": \"santak协议采集代理组件\",\n" \
"\t\t\t\"plugin\": \"libsantak_driver.so\",\n" \
"\t\t\t\"version\": \"0.0.1\",\n" \
"\t\t\t\"updated_at\": 1646480106,\n" \
"\t\t\t\"protocols\": [\n" \
"\t\t\t\t\"santak\"\n" \
"\t\t\t],\n" \
"\t\t\t\"path\": \"local\"\n" \
"\t\t},\n" \
"\t\t{\n" \
"\t\t\t\"name\": \"SnmpAgent\",\n" \
"\t\t\t\"desc\": \"snmp协议采集代理组件\",\n" \
"\t\t\t\"plugin\": \"libsnmp_driver.so\",\n" \
"\t\t\t\"version\": \"0.0.1\",\n" \
"\t\t\t\"updated_at\": 1646480106,\n" \
"\t\t\t\"protocols\": [\n" \
"\t\t\t\t\"snmp\"\n" \
"\t\t\t],\n" \
"\t\t\t\"path\": \"local\"\n" \
"\t\t},\n" \
"\t\t{\n" \
"\t\t\t\"name\": \"DigitalAgent\",\n" \
"\t\t\t\"desc\": \"共济板载IO采集代理组件\",\n" \
"\t\t\t\"plugin\": \"libdigital_driver.so\",\n" \
"\t\t\t\"version\": \"0.0.1\",\n" \
"\t\t\t\"updated_at\": 1646480106,\n" \
"\t\t\t\"protocols\": [\n" \
"\t\t\t\t\"rainbowC02\",\n" \
"\t\t\t\t\"rainbowC\",\n" \
"\t\t\t\t\"rainbowB\"\n" \
"\t\t\t],\n" \
"\t\t\t\"path\": \"local\"\n" \
"\t\t},\n" \
"\t\t{\n" \
"\t\t\t\"name\": \"VirtualAgent\",\n" \
"\t\t\t\"desc\": \"共济虚拟设备采集代理组件\",\n" \
"\t\t\t\"plugin\": \"libvirtual_driver.so\",\n" \
"\t\t\t\"version\": \"0.0.1\",\n" \
"\t\t\t\"updated_at\": 1646480106,\n" \
"\t\t\t\"protocols\": [\n" \
"\t\t\t\t\"virtual\"\n" \
"\t\t\t],\n" \
"\t\t\t\"path\": \"local\"\n" \
"\t\t},\n" \
"\t\t{\n" \
"\t\t\t\"name\": \"AssetAgent\",\n" \
"\t\t\t\"desc\": \"共济资产条V4.8驱动采集代理组件\",\n" \
"\t\t\t\"plugin\": \"libasset_driver.so\",\n" \
"\t\t\t\"version\": \"0.0.1\",\n" \
"\t\t\t\"updated_at\": 1646480106,\n" \
"\t\t\t\"protocols\": [\n" \
"\t\t\t\t\"asset\"\n" \
"\t\t\t],\n" \
"\t\t\t\"path\": \"local\"\n" \
"\t\t},\n" \
"\t\t{\n" \
"\t\t\t\"name\": \"CommonAgent\",\n" \
"\t\t\t\"desc\": \"通用协议代理组件\",\n" \
"\t\t\t\"plugin\": \"libcommon_driver.so\",\n" \
"\t\t\t\"version\": \"0.0.1\",\n" \
"\t\t\t\"updated_at\": 1646480106,\n" \
"\t\t\t\"protocols\": [\n" \
"\t\t\t\t\"common\"\n" \
"\t\t\t],\n" \
"\t\t\t\"path\": \"local\"\n" \
"\t\t},\n" \
"\t\t{\n" \
"\t\t\t\"name\": \"TestAgent\",\n" \
"\t\t\t\"desc\": \"测试采集代理组件\",\n" \
"\t\t\t\"plugin\": \"libtest_driver.so\",\n" \
"\t\t\t\"version\": \"0.0.1\",\n" \
"\t\t\t\"updated_at\": 1646480106,\n" \
"\t\t\t\"protocols\": [\n" \
"\t\t\t\t\"test\"\n" \
"\t\t\t],\n" \
"\t\t\t\"path\": \"local\"\n" \
"\t\t}\n" \
"\t]\n" \
"}\n";

const std::string api_json =
"{\n" \
"\t\"ip\": \"0.0.0.0\",\n" \
"\t\"port\": 6100,\n" \
"\t\"loopThreadNum\": 1\n" \
"}\n";

const std::string apps_json =
"{\n" \
"\t\"apps\": [\n" \
"\t\t{\n" \
"\t\t\t\"name\": \"strategy\",\n" \
"\t\t\t\"desc\": \"策略平台\",\n" \
"\t\t\t\"plugin\": \"libstrategy_app.so\",\n" \
"\t\t\t\"version\": \"0.0.1\",\n" \
"\t\t\t\"updated_at\": 1646480106,\n" \
"\t\t\t\"enable\": true,\n" \
"\t\t\t\"path\": \"local\",\n" \
"\t\t\t\"deps\": \"process,collect\",\n" \
"\t\t\t\"conf\": \"@RUNPATH@/config/strategy.json\"\n" \
"\t\t},\n" \
"\t\t{\n" \
"\t\t\t\"name\": \"tsdb\",\n" \
"\t\t\t\"desc\": \"存储平台\",\n" \
"\t\t\t\"plugin\": \"libtsdb_app.so\",\n" \
"\t\t\t\"version\": \"0.0.1\",\n" \
"\t\t\t\"updated_at\": 1646480106,\n" \
"\t\t\t\"enable\": true,\n" \
"\t\t\t\"path\": \"local\",\n" \
"\t\t\t\"deps\": \"process\",\n" \
"\t\t\t\"conf\": \"@RUNPATH@/config/tsdb.json\"\n" \
"\t\t},\n" \
"\t\t{\n" \
"\t\t\t\"name\": \"north\",\n" \
"\t\t\t\"desc\": \"北向平台\",\n" \
"\t\t\t\"plugin\": \"libnorth_app.so\",\n" \
"\t\t\t\"version\": \"0.0.1\",\n" \
"\t\t\t\"updated_at\": 1646480106,\n" \
"\t\t\t\"enable\": true,\n" \
"\t\t\t\"path\": \"local\",\n" \
"\t\t\t\"deps\": \"process,collect\",\n" \
"\t\t\t\"conf\": \"@RUNPATH@/config/north.json\"\n" \
"\t\t},\n" \
"\t\t{\n" \
"\t\t\t\"name\": \"process\",\n" \
"\t\t\t\"desc\": \"处理平台\",\n" \
"\t\t\t\"plugin\": \"libprocess_app.so\",\n" \
"\t\t\t\"version\": \"0.0.1\",\n" \
"\t\t\t\"updated_at\": 1646480106,\n" \
"\t\t\t\"enable\": true,\n" \
"\t\t\t\"path\": \"local\",\n" \
"\t\t\t\"deps\": \"\",\n" \
"\t\t\t\"conf\": \"@RUNPATH@/config/process.json\"\n" \
"\t\t},\n" \
"\t\t{\n" \
"\t\t\t\"name\": \"collect\",\n" \
"\t\t\t\"desc\": \"南向平台\",\n" \
"\t\t\t\"plugin\": \"libcollect_app.so\",\n" \
"\t\t\t\"version\": \"0.0.1\",\n" \
"\t\t\t\"updated_at\": 1646480106,\n" \
"\t\t\t\"enable\": true,\n" \
"\t\t\t\"path\": \"local\",\n" \
"\t\t\t\"deps\": \"process\",\n" \
"\t\t\t\"conf\": \"@RUNPATH@/config/collect.json\"\n" \
"\t\t},\n" \
"\t\t{\n" \
"\t\t\t\"name\": \"grpc\",\n" \
"\t\t\t\"desc\": \"RPC网关\",\n" \
"\t\t\t\"plugin\": \"libgrpc_app.so\",\n" \
"\t\t\t\"version\": \"0.0.1\",\n" \
"\t\t\t\"updated_at\": 1646480106,\n" \
"\t\t\t\"enable\": false,\n" \
"\t\t\t\"path\": \"local\",\n" \
"\t\t\t\"deps\": \"strategy,tsdb,north,collect\",\n" \
"\t\t\t\"conf\": \"@RUNPATH@/config/grpc.json\"\n" \
"\t\t},\n" \
"\t\t{\n" \
"\t\t\t\"name\": \"api\",\n" \
"\t\t\t\"desc\": \"API网关\",\n" \
"\t\t\t\"plugin\": \"libapi_app.so\",\n" \
"\t\t\t\"version\": \"0.0.1\",\n" \
"\t\t\t\"updated_at\": 1646480106,\n" \
"\t\t\t\"enable\": true,\n" \
"\t\t\t\"path\": \"local\",\n" \
"\t\t\t\"deps\": \"strategy,tsdb,north,collect\",\n" \
"\t\t\t\"conf\": \"@RUNPATH@/config/api.json\"\n" \
"\t\t}\n" \
"\t]\n" \
"}\n";

const std::string collect_json =
"{\n" \
"\t\"resource\": {\n" \
"\t\t\"mode\": \"json\",\n" \
"\t\t\"path\": \"@RUNPATH@/config/resources.json\",\n" \
"\t\t\"ip\": \"127.0.0.1\",\n" \
"\t\t\"port\": 6500,\n" \
"\t\t\"retry_times\": 3,\n" \
"\t\t\"timeout\": 30000,\n" \
"\t\t\"per_count\": 1000,\n" \
"\t\t\"list_uri\": \"/api/v3/xboard/device/list\",\n" \
"\t\t\"info_uri\": \"/api/v3/xboard/device/info\"\n" \
"\t},\n" \
"\n" \
"\t\"agent_manager\": {\n" \
"\t\t\"agents\": \"@RUNPATH@/config/agents.json\",\n" \
"\t\t\"template_path\": \"@RUNPATH@/metric\",\n" \
"\t\t\"protocol_path\": \"@RUNPATH@/protocol\",\n" \
"\t\t\"plugin_path\": \"@RUNPATH@/driver\",\n" \
"\t\t\"virtual_path\": \"@RUNPATH@/driver\",\n" \
"\t\t\"failQueue\": {\n" \
"\t\t\t\"capacity\": 100,\n" \
"\t\t\t\"sleepInterval\": 1000\n" \
"\t\t},\n" \
"\t\t\"coroutine\": {\n" \
"\t\t\t\"minThreadNumber\": 0,\n" \
"\t\t\t\"maxThreadNumber\": 0\n" \
"\t\t}\n" \
"\t},\n" \
"\n" \
"\t\"datatransit\": {\n" \
"\t\t\"local\": {\n" \
"\t\t\t\"capacity\": 1000\n" \
"\t\t},\n" \
"\t\t\"remote\": {\n" \
"\t\t\t\"ip\": \"127.0.0.1\",\n" \
"\t\t\t\"port\": 6101,\n" \
"\t\t\t\"maxConnection\": 100,\n" \
"\t\t\t\"maxIdleConnection\": 10,\n" \
"\t\t\t\"reserveConnection\": 5,\n" \
"\t\t\t\"getConnectionTimeout\": 100,\n" \
"\t\t\t\"checkAliveOnGet\": false,\n" \
"\t\t\t\"checkAliveOnPut\": false \n" \
"\t\t}\n" \
"\t},\n" \
"\n" \
"\t\"publish\": {\n" \
"\t\t\"valueTopic\": \"value\",\n" \
"\t\t\"eventTopic\": \"event\",\n" \
"\t\t\"pushInterval\": 60\n" \
"\t}\n" \
"}\n";

const std::string env_json =
"{\n" \
"\t\"vars\": [\n" \
"\t\t{\n" \
"\t\t\t\"name\": \"@RUNPATH@\",\n" \
"\t\t\t\"value\": \"/home/vagrant/cpp/xboard/build\"\n" \
"\t\t},\n" \
"\t\t{\n" \
"\t\t\t\"name\": \"@LOGPATH@\",\n" \
"\t\t\t\"value\": \"/home/vagrant/cpp/xboard/build/log\"\n" \
"\t\t},\n" \
"\t\t{\n" \
"\t\t\t\"name\": \"@QUEUEPATH@\",\n" \
"\t\t\t\"value\": \"/home/vagrant/cpp/xboard/build/dbs/queue\"\n" \
"\t\t},\n" \
"\t\t{\n" \
"\t\t\t\"name\": \"@RDBPATH@\",\n" \
"\t\t\t\"value\": \"/home/vagrant/cpp/xboard/build/dbs/sqlite\"\n" \
"\t\t},\n" \
"\t\t{\n" \
"\t\t\t\"name\": \"@TFCARD@\",\n" \
"\t\t\t\"value\": \"/dev/sda1\"\n" \
"\t\t},\n" \
"\t\t{\n" \
"\t\t\t\"name\": \"@TSDBPATH@\",\n" \
"\t\t\t\"value\": \"home/vagrant/cpp/xboard/build/dbs/tsdb\"\n" \
"\t\t}\n" \
"\t]\n" \
"}\n";

const std::string grpc_json =
"{\n" \
"\t\"ip\": \"0.0.0.0\",\n" \
"\t\"port\": 6101\n" \
"}\n";

const std::string interprete_C02_json =
"{\n" \
"\n" \
"}\n";

const std::string leveldb_json =
"{\n" \
"\t\"DbOption\": {\n" \
"\t\t\"write_buffer_size\" : 0,\n" \
"\t\t\"max_open_files\": 1000,\n" \
"\t\t\"block_cache_size\": 0,\n" \
"\t\t\"block_size\": 16384,\n" \
"\t\t\"max_file_size\": 16777216,\n" \
"\t\t\"compression\": false,\n" \
"\t\t\"bits_per_key\": 10\n" \
"\t},\n" \
"\n" \
"\t\"ReadOption\": {\n" \
"\t\t\"verify_checksums\": false,\n" \
"\t\t\"fill_cache\": false\n" \
"\t},\n" \
"\n" \
"\t\"WriteOption\": {\n" \
"\t\t\"sync\": false\n" \
"\t}\n" \
"}\n";

const std::string north_json =
"{\n" \
"\t\"plugin_manager\" : {\n" \
"\t\t\"norths\": \"@RUNPATH@/config/norths.json\",\n" \
"\t\t\"protocol_path\": \"@RUNPATH@/protocol\",\n" \
"\t\t\"plugin_path\": \"@RUNPATH@/northor\"\n" \
"\t},\n" \
"\n" \
"\t\"threadPool\": {\n" \
"\t\t\"maxCoroutineCount\": 1024,\n" \
"\t\t\"minThreadNumber\": 1,\n" \
"\t\t\"maxThreadNumber\": 1\n" \
"\t},\n" \
"\n" \
"\t\"optionDB\": {\n" \
"\t\t\"name\": \"sqlite\",\n" \
"\t\t\"conf\": \"@RUNPATH@/config/sqlite.json\"\n" \
"\t},\n" \
"\n" \
"\t\"datatransit\": {\n" \
"\t\t\"local\": {\n" \
"\t\t\t\"capacity\": 1000\n" \
"\t\t},\n" \
"\t\t\"remote\": {\n" \
"\t\t\t\"ip\": \"127.0.0.1\",\n" \
"\t\t\t\"port\": 6101,\n" \
"\t\t\t\"maxConnection\": 100,\n" \
"\t\t\t\"maxIdleConnection\": 10,\n" \
"\t\t\t\"reserveConnection\": 5,\n" \
"\t\t\t\"getConnectionTimeout\": 100,\n" \
"\t\t\t\"checkAliveOnGet\": false,\n" \
"\t\t\t\"checkAliveOnPut\": false \n" \
"\t\t}\n" \
"\t},\n" \
"\n" \
"\t\"subscribe\": {\n" \
"\t\t\"valueQueue\": {\n" \
"\t\t\t\"topic\": \"value\",\n" \
"\t\t\t\"queue\": \"north.value\",\n" \
"\t\t\t\"type\": \"chan\",\n" \
"\t\t\t\"capacity\": 10000,\n" \
"\t\t\t\"processors\": [\n" \
"\t\t\t]\n" \
"\t\t},\n" \
"\t\t\"eventQueue\": {\n" \
"\t\t\t\"topic\": \"event\",\n" \
"\t\t\t\"queue\": \"north.event\",\n" \
"\t\t\t\"type\": \"chan\",\n" \
"\t\t\t\"capacity\": 1000,\n" \
"\t\t\t\"processors\": [\n" \
"\t\t\t]\n" \
"\t\t},\n" \
"\t\t\"sleepInterval\": 1000\n" \
"\t}\n" \
"}\n";

const std::string norths_json =
"{\n" \
"\t\"norths\": [\n" \
"\t\t{\n" \
"\t\t\t\"name\": \"NsqNorth\",\n" \
"\t\t\t\"desc\": \"nsq协议北向代理组件\",\n" \
"\t\t\t\"plugin\": \"libnsq_northor.so\",\n" \
"\t\t\t\"version\": \"0.0.1\",\n" \
"\t\t\t\"updated_at\": 1646480106,\n" \
"\t\t\t\"protocols\": [\n" \
"\t\t\t\t\"nsq\"\n" \
"\t\t\t],\n" \
"\t\t\t\"path\": \"local\"\n" \
"\t\t},\n" \
"\t\t{\n" \
"\t\t\t\"name\": \"MqttNorth\",\n" \
"\t\t\t\"desc\": \"mqtt协议北向代理组件\",\n" \
"\t\t\t\"plugin\": \"libmqtt_northor.so\",\n" \
"\t\t\t\"version\": \"0.0.1\",\n" \
"\t\t\t\"updated_at\": 1646480106,\n" \
"\t\t\t\"protocols\": [\n" \
"\t\t\t\t\"mqtt\"\n" \
"\t\t\t],\n" \
"\t\t\t\"path\": \"local\"\n" \
"\t\t},\n" \
"\t\t{\n" \
"\t\t\t\"name\": \"SnmpNorth\",\n" \
"\t\t\t\"desc\": \"snmp协议北向代理组件\",\n" \
"\t\t\t\"plugin\": \"libsnmp_northor.so\",\n" \
"\t\t\t\"version\": \"0.0.1\",\n" \
"\t\t\t\"updated_at\": 1646480106,\n" \
"\t\t\t\"protocols\": [\n" \
"\t\t\t\t\"snmpV1\",\n" \
"\t\t\t\t\"snmpV2\",\n" \
"\t\t\t\t\"snmpV3\"\n" \
"\t\t\t],\n" \
"\t\t\t\"path\": \"local\"\n" \
"\t\t},\n" \
"\t\t{\n" \
"\t\t\t\"name\": \"ModbusTCPNorth\",\n" \
"\t\t\t\"desc\": \"modbusTCP协议北向代理组件\",\n" \
"\t\t\t\"plugin\": \"libmodbusTCP_northor.so\",\n" \
"\t\t\t\"version\": \"0.0.1\",\n" \
"\t\t\t\"updated_at\": 1646480106,\n" \
"\t\t\t\"protocols\": [\n" \
"\t\t\t\t\"modbusTCP\"\n" \
"\t\t\t],\n" \
"\t\t\t\"path\": \"local\"\n" \
"\t\t},\n" \
"\t\t{\n" \
"\t\t\t\"name\": \"XbrotherNorth\",\n" \
"\t\t\t\"desc\": \"共济restful协议北向代理组件\",\n" \
"\t\t\t\"plugin\": \"libxbrother_northor.so\",\n" \
"\t\t\t\"version\": \"0.0.1\",\n" \
"\t\t\t\"updated_at\": 1646480106,\n" \
"\t\t\t\"protocols\": [\n" \
"\t\t\t\t\"xbrother\"\n" \
"\t\t\t],\n" \
"\t\t\t\"path\": \"local\"\n" \
"\t\t},\n" \
"\t\t{\n" \
"\t\t\t\"name\": \"104North\",\n" \
"\t\t\t\"desc\": \"104协议北向代理组件\",\n" \
"\t\t\t\"plugin\": \"lib104_northor.so\",\n" \
"\t\t\t\"version\": \"0.0.1\",\n" \
"\t\t\t\"updated_at\": 1646480106,\n" \
"\t\t\t\"protocols\": [\n" \
"\t\t\t\t\"104\"\n" \
"\t\t\t],\n" \
"\t\t\t\"path\": \"local\"\n" \
"\t\t},\n" \
"\t\t{\n" \
"\t\t\t\"name\": \"61850North\",\n" \
"\t\t\t\"desc\": \"61850协议北向代理组件\",\n" \
"\t\t\t\"plugin\": \"lib61850_northor.so\",\n" \
"\t\t\t\"version\": \"0.0.1\",\n" \
"\t\t\t\"updated_at\": 1646480106,\n" \
"\t\t\t\"protocols\": [\n" \
"\t\t\t\t\"61850\"\n" \
"\t\t\t],\n" \
"\t\t\t\"path\": \"local\"\n" \
"\t\t},\n" \
"\t\t{\n" \
"\t\t\t\"name\": \"OdccNorth\",\n" \
"\t\t\t\"desc\": \"odcc协议北向代理组件\",\n" \
"\t\t\t\"plugin\": \"libodcc_northor.so\",\n" \
"\t\t\t\"version\": \"0.0.1\",\n" \
"\t\t\t\"updated_at\": 1646480106,\n" \
"\t\t\t\"protocols\": [\n" \
"\t\t\t\t\"odcc\"\n" \
"\t\t\t],\n" \
"\t\t\t\"path\": \"local\"\n" \
"\t\t},\n" \
"\t\t{\n" \
"\t\t\t\"name\": \"BNorth\",\n" \
"\t\t\t\"desc\": \"b接口协议北向代理组件\",\n" \
"\t\t\t\"plugin\": \"libb_northor.so\",\n" \
"\t\t\t\"version\": \"0.0.1\",\n" \
"\t\t\t\"updated_at\": 1646480106,\n" \
"\t\t\t\"protocols\": [\n" \
"\t\t\t\t\"b1\",\n" \
"\t\t\t\t\"b2\",\n" \
"\t\t\t\t\"b3\"\n" \
"\t\t\t],\n" \
"\t\t\t\"path\": \"local\"\n" \
"\t\t},\n" \
"\t\t{\n" \
"\t\t\t\"name\": \"CNorth\",\n" \
"\t\t\t\"desc\": \"c接口协议北向代理组件\",\n" \
"\t\t\t\"plugin\": \"libc_northor.so\",\n" \
"\t\t\t\"version\": \"0.0.1\",\n" \
"\t\t\t\"updated_at\": 1646480106,\n" \
"\t\t\t\"protocols\": [\n" \
"\t\t\t\t\"c1\",\n" \
"\t\t\t\t\"c2\",\n" \
"\t\t\t\t\"c3\"\n" \
"\t\t\t],\n" \
"\t\t\t\"path\": \"local\"\n" \
"\t\t},\n" \
"\t\t{\n" \
"\t\t\t\"name\": \"TestNorth\",\n" \
"\t\t\t\"desc\": \"测试北向代理组件\",\n" \
"\t\t\t\"plugin\": \"libtest_northor.so\",\n" \
"\t\t\t\"version\": \"0.0.1\",\n" \
"\t\t\t\"updated_at\": 1646480106,\n" \
"\t\t\t\"protocols\": [\n" \
"\t\t\t\t\"test\"\n" \
"\t\t\t],\n" \
"\t\t\t\"path\": \"local\"\n" \
"\t\t}\n" \
"\t]\n" \
"}\n";

const std::string process_json =
"{\n" \
"\t\"processor_manager\": {\n" \
"\t\t\"processors\": \"@RUNPATH@/config/processors.json\",\n" \
"\t\t\"plugin_path\": \"@RUNPATH@/processor\"\n" \
"\t},\n" \
"\n" \
"\t\"threadPool\": {\n" \
"\t\t\"maxCoroutineCount\": 1024,\n" \
"\t\t\"minThreadNumber\": 1,\n" \
"\t\t\"maxThreadNumber\": 2\n" \
"\t}\n" \
"}\n";

const std::string processors_json =
"{\n" \
"\t\"processors\": [\n" \
"\t]\n" \
"}\n";

const std::string schedule_simple_json =
"{\n" \
"\t\"threadPool\": {\n" \
"\t\t\"maxCoroutineCount\": 1024,\n" \
"\t\t\"minThreadNumber\": 1,\n" \
"\t\t\"maxThreadNumber\": 1\n" \
"\t},\n" \
"\n" \
"\t\"triggerPolicy\": {\n" \
"\t\t\"dataTrigger\": {\n" \
"\t\t\t\"enable\": false\n" \
"\t\t},\n" \
"\t\t\"eventTrigger\": {\n" \
"\t\t\t\"enable\": false\n" \
"\t\t},\n" \
"\t\t\"timeTrigger\": {\n" \
"\t\t\t\"enable\": true,\n" \
"\t\t\t\"cycle\": 1000\n" \
"\t\t}\n" \
"\t},\n" \
"\n" \
"\t\"interprete\": {\n" \
"\t\t\"name\": \"C02\",\n" \
"\t\t\"conf\": \"@RUNPATH@/config/interprete_C02.json\"\n" \
"\t}\n" \
"}\n";

const std::string sqlite_json =
"{\n" \
"\t\"path\": \"@RDBPATH@/sqlite.db\"\n" \
"}\n";

const std::string strategy_json =
"{\n" \
"\t\"schedule\": {\n" \
"\t\t\"name\": \"simple\",\n" \
"\t\t\"conf\": \"@RUNPATH@/config/schedule_simple.json\"\n" \
"\t},\n" \
"\n" \
"\t\"infoDB\": {\n" \
"\t\t\"name\": \"sqlite\",\n" \
"\t\t\"conf\": \"@RUNPATH@/config/sqlite.json\"\n" \
"\t},\n" \
"\n" \
"\t\"flushInfoDBInterval\": 5000,\n" \
"\n" \
"\t\"subscribe\": {\n" \
"\t\t\"valueQueue\": {\n" \
"\t\t\t\"topic\": \"value\",\n" \
"\t\t\t\"queue\": \"strategy.value\",\n" \
"\t\t\t\"type\": \"chan\",\n" \
"\t\t\t\"capacity\": 10000,\n" \
"\t\t\t\"processors\": [\n" \
"\t\t\t]\n" \
"\t\t},\n" \
"\t\t\"eventQueue\": {\n" \
"\t\t\t\"topic\": \"event\",\n" \
"\t\t\t\"queue\": \"strategy.event\",\n" \
"\t\t\t\"type\": \"chan\",\n" \
"\t\t\t\"capacity\": 1000,\n" \
"\t\t\t\"processors\": [\n" \
"\t\t\t]\n" \
"\t\t},\n" \
"\t\t\"sleepInterval\": 1000\n" \
"\t}\n" \
"}\n";

const std::string tsdb_json =
"{\n" \
"\t\"threadPool\": {\n" \
"\t\t\"maxCoroutineCount\": 1024,\n" \
"\t\t\"minThreadNumber\": 1,\n" \
"\t\t\"maxThreadNumber\": 1\n" \
"\t},\n" \
"\n" \
"\t\"confDB\": {\n" \
"\t\t\"name\": \"sqlite\",\n" \
"\t\t\"conf\": \"@RUNPATH@/config/sqlite.json\"\n" \
"\t},\n" \
"\n" \
"\t\"subscribe\": {\n" \
"\t\t\"valueQueue\": {\n" \
"\t\t\t\"topic\": \"value\",\n" \
"\t\t\t\"queue\": \"tsdb.value\",\n" \
"\t\t\t\"type\": \"chan\",\n" \
"\t\t\t\"capacity\": 10000,\n" \
"\t\t\t\"processors\": [\n" \
"\t\t\t]\n" \
"\t\t},\n" \
"\t\t\"eventQueue\": {\n" \
"\t\t\t\"topic\": \"event\",\n" \
"\t\t\t\"queue\": \"tsdb.event\",\n" \
"\t\t\t\"type\": \"chan\",\n" \
"\t\t\t\"capacity\": 1000,\n" \
"\t\t\t\"processors\": [\n" \
"\t\t\t]\n" \
"\t\t},\n" \
"\t\t\"sleepInterval\": 1000\n" \
"\t},\n" \
"\n" \
"\t\"storageDefault\": {\n" \
"\t\t\"staticConf\": {\n" \
"\t\t\t\"maxSearchTimeLength\": 3,\n" \
"\t\t\t\"maxSearchPointCount\": 50,\n" \
"\t\t\t\"persistenceDevice\": \"@TFCARD@\",\n" \
"\t\t\t\"persistenceDir\": \"@TSDBPATH@\"\n" \
"\t\t},\n" \
"\t\t\"dynamicConf\": {\n" \
"\t\t\t\"spotTimeInterval\": 300,\n" \
"\t\t\t\"maxPersistenceTime\": 30,\n" \
"\t\t\t\"storage\": false\n" \
"\t\t}\n" \
"\t},\n" \
"\n" \
"\t\"tsdbEngine\": {\n" \
"\t\t\"name\": \"leveldb\",\n" \
"\t\t\"conf\": \"@RUNPATH@/config/leveldb.json\"\n" \
"\t}\n" \
"}\n";

const std::string xboard_json =
"{\n" \
"\t\"logger\": {\n" \
"\t\t\"dir\": \"@LOGPATH@\",\n" \
"\t\t\"run\": \"xboardRun.log\",\n" \
"\t\t\"debug\": \"xboardDebug.log\",\n" \
"\t\t\"count\": 3,\n" \
"\t\t\"size\": 5,\n" \
"\t\t\"unit\": \"MB\",\n" \
"\t\t\"level\": \"info\",\n" \
"\t\t\"flushInterval\": 1\n" \
"\t},\n" \
"\n" \
"\t\"app_manager\": {\n" \
"\t\t\"apps\": \"@RUNPATH@/config/apps.json\",\n" \
"\t\t\"plugin_path\": \"@RUNPATH@/app\"\n" \
"\t}\n" \
"}\n";

