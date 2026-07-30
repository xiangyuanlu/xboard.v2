#pragma once

const std::string agents_json = R"(
{
	"agents": [
		{
			"name": "ModbusAgent",
			"desc": "modbus协议采集代理组件",
			"plugin": "libmodbus_driver.so",
			"version": "1.0.0",
			"updated_at": 1687353062,
			"protocols": [
				"modbusRTU",
				"modbusRTU_HALF",
				"modbusRTU_PDU",
				"modbusTCP",
				"modbusASCII"
			],
			"path": "local",
			"builtin": 1
		},
		{
			"name": "LecsAgent",
			"desc": "lecs协议采集代理组件",
			"plugin": "liblecs_driver.so",
			"version": "1.0.0",
			"updated_at": 1687353062,
			"protocols": [
				"lecs",
				"lecsExtend"
			],
			"path": "local",
			"builtin": 1
		},
		{
			"name": "SantakAgent",
			"desc": "santak协议采集代理组件",
			"plugin": "libsantak_driver.so",
			"version": "1.0.0",
			"updated_at": 1687353062,
			"protocols": [
				"santak"
			],
			"path": "local",
			"builtin": 1
		},
		{
			"name": "SnmpAgent",
			"desc": "snmp协议采集代理组件",
			"plugin": "libsnmp_driver.so",
			"version": "1.0.0",
			"updated_at": 1687353062,
			"protocols": [
				"snmp"
			],
			"path": "local",
			"builtin": 1
		},
		{
			"name": "DigitalAgent",
			"desc": "共济板载IO采集代理组件",
			"plugin": "libiio_driver.so",
			"version": "1.0.0",
			"updated_at": 1687353062,
			"protocols": [
				"rainbowC02",
				"rainbowC",
				"rainbowB"
			],
			"path": "local",
			"builtin": 1
		},
		{
			"name": "VirtualAgent",
			"desc": "共济虚拟设备采集代理组件",
			"plugin": "libvirtual_driver.so",
			"version": "1.0.0",
			"updated_at": 1687353062,
			"protocols": [
				"virtual"
			],
			"path": "local",
			"builtin": 1
		},
		{
			"name": "AssetAgent",
			"desc": "共济资产条V4.8驱动采集代理组件",
			"plugin": "libasset_driver.so",
			"version": "1.0.0",
			"updated_at": 1687353062,
			"protocols": [
				"asset"
			],
			"path": "local",
			"builtin": 1
		},
		{
			"name": "UniverseAgent",
			"desc": "通用协议代理组件",
			"plugin": "libuniverse_driver.so",
			"version": "1.0.0",
			"updated_at": 1687353062,
			"protocols": [
				"common"
			],
			"path": "local",
			"builtin": 1
		},
		{
			"name": "HttpAgent",
			"desc": "http协议采集代理组件",
			"plugin": "libhttp_driver.so",
			"version": "1.0.0",
			"updated_at": 1687353062,
			"protocols": [
				"http"
			],
			"path": "local",
			"builtin": 1
		},
		{
			"name": "IEC61850Agent",
			"desc": "iec61850协议采集代理组件",
			"plugin": "libiec61850_driver.so",
			"version": "@TESTVER@",
			"updated_at": 1687353062,
			"protocols": [
				"iec61850"
			],
			"path": "local",
			"builtin": 1
		}
	]
}
)";
const std::string api_json =
    "{\n"
    "\t\"ip\": \"0.0.0.0\",\n"
    "\t\"port\": 6100,\n"
    "\t\"loopThreadNum\": 1\n"
    "}\n";

const std::string apps_json =
    "{\n"
    "\t\"apps\": [\n"
    "\t\t{\n"
    "\t\t\t\"name\": \"strategy\",\n"
    "\t\t\t\"desc\": \"����ƽ̨\",\n"
    "\t\t\t\"plugin\": \"libstrategy_app.so\",\n"
    "\t\t\t\"version\": \"0.0.1\",\n"
    "\t\t\t\"updated_at\": 1646480106,\n"
    "\t\t\t\"enable\": true,\n"
    "\t\t\t\"path\": \"local\",\n"
    "\t\t\t\"deps\": \"process,collect\",\n"
    "\t\t\t\"conf\": \"@RUNPATH@/config/strategy.json\"\n"
    "\t\t},\n"
    "\t\t{\n"
    "\t\t\t\"name\": \"tsdb\",\n"
    "\t\t\t\"desc\": \"�洢ƽ̨\",\n"
    "\t\t\t\"plugin\": \"libtsdb_app.so\",\n"
    "\t\t\t\"version\": \"0.0.1\",\n"
    "\t\t\t\"updated_at\": 1646480106,\n"
    "\t\t\t\"enable\": true,\n"
    "\t\t\t\"path\": \"local\",\n"
    "\t\t\t\"deps\": \"process\",\n"
    "\t\t\t\"conf\": \"@RUNPATH@/config/tsdb.json\"\n"
    "\t\t},\n"
    "\t\t{\n"
    "\t\t\t\"name\": \"north\",\n"
    "\t\t\t\"desc\": \"����ƽ̨\",\n"
    "\t\t\t\"plugin\": \"libnorth_app.so\",\n"
    "\t\t\t\"version\": \"0.0.1\",\n"
    "\t\t\t\"updated_at\": 1646480106,\n"
    "\t\t\t\"enable\": true,\n"
    "\t\t\t\"path\": \"local\",\n"
    "\t\t\t\"deps\": \"process,collect\",\n"
    "\t\t\t\"conf\": \"@RUNPATH@/config/north.json\"\n"
    "\t\t},\n"
    "\t\t{\n"
    "\t\t\t\"name\": \"process\",\n"
    "\t\t\t\"desc\": \"����ƽ̨\",\n"
    "\t\t\t\"plugin\": \"libprocess_app.so\",\n"
    "\t\t\t\"version\": \"0.0.1\",\n"
    "\t\t\t\"updated_at\": 1646480106,\n"
    "\t\t\t\"enable\": true,\n"
    "\t\t\t\"path\": \"local\",\n"
    "\t\t\t\"deps\": \"\",\n"
    "\t\t\t\"conf\": \"@RUNPATH@/config/process.json\"\n"
    "\t\t},\n"
    "\t\t{\n"
    "\t\t\t\"name\": \"collect\",\n"
    "\t\t\t\"desc\": \"����ƽ̨\",\n"
    "\t\t\t\"plugin\": \"libcollect_app.so\",\n"
    "\t\t\t\"version\": \"0.0.1\",\n"
    "\t\t\t\"updated_at\": 1646480106,\n"
    "\t\t\t\"enable\": true,\n"
    "\t\t\t\"path\": \"local\",\n"
    "\t\t\t\"deps\": \"process\",\n"
    "\t\t\t\"conf\": \"@RUNPATH@/config/collect.json\"\n"
    "\t\t},\n"
    "\t\t{\n"
    "\t\t\t\"name\": \"grpc\",\n"
    "\t\t\t\"desc\": \"RPC����\",\n"
    "\t\t\t\"plugin\": \"libgrpc_app.so\",\n"
    "\t\t\t\"version\": \"0.0.1\",\n"
    "\t\t\t\"updated_at\": 1646480106,\n"
    "\t\t\t\"enable\": false,\n"
    "\t\t\t\"path\": \"local\",\n"
    "\t\t\t\"deps\": \"strategy,tsdb,north,collect\",\n"
    "\t\t\t\"conf\": \"@RUNPATH@/config/grpc.json\"\n"
    "\t\t},\n"
    "\t\t{\n"
    "\t\t\t\"name\": \"api\",\n"
    "\t\t\t\"desc\": \"API����\",\n"
    "\t\t\t\"plugin\": \"libapi_app.so\",\n"
    "\t\t\t\"version\": \"0.0.1\",\n"
    "\t\t\t\"updated_at\": 1646480106,\n"
    "\t\t\t\"enable\": true,\n"
    "\t\t\t\"path\": \"local\",\n"
    "\t\t\t\"deps\": \"strategy,tsdb,north,collect\",\n"
    "\t\t\t\"conf\": \"@RUNPATH@/config/api.json\"\n"
    "\t\t}\n"
    "\t]\n"
    "}\n";

const std::string collect_json =
    "{\n"
    "\t\"resource\": {\n"
    "\t\t\"mode\": \"json\",\n"
    "\t\t\"path\": \"@RUNPATH@/config/resources.json\",\n"
    "\t\t\"ip\": \"127.0.0.1\",\n"
    "\t\t\"port\": 6500,\n"
    "\t\t\"retry_times\": 3,\n"
    "\t\t\"timeout\": 30000,\n"
    "\t\t\"per_count\": 1000,\n"
    "\t\t\"list_uri\": \"/api/v3/xboard/device/list\",\n"
    "\t\t\"info_uri\": \"/api/v3/xboard/device/info\"\n"
    "\t},\n"
    "\n"
    "\t\"agent_manager\": {\n"
    "\t\t\"agents\": \"@RUNPATH@/config/agents.json\",\n"
    "\t\t\"template_path\": \"@RUNPATH@/metric\",\n"
    "\t\t\"protocol_path\": \"@RUNPATH@/protocol\",\n"
    "\t\t\"plugin_path\": \"@RUNPATH@/driver\",\n"
    "\t\t\"virtual_path\": \"@RUNPATH@/driver\",\n"
    "\t\t\"failQueue\": {\n"
    "\t\t\t\"capacity\": 100,\n"
    "\t\t\t\"sleepInterval\": 1000\n"
    "\t\t},\n"
    "\t\t\"coroutine\": {\n"
    "\t\t\t\"minThreadNumber\": 0,\n"
    "\t\t\t\"maxThreadNumber\": 0\n"
    "\t\t},\n"
    "\t\t\"collect_thread_watchdog_check_interval_ms\": \"5000\",\n"
    "\t\t\"collect_thread_watchdog_stall_ms\": \"30000\",\n"
    "\t\t\"collect_thread_watchdog_restart_cooldown_ms\": \"60000\",\n"
    "\t\t\"collect_thread_watchdog_max_interrupt_attempts\": \"3\"\n"
    "\t},\n"
    "\n"
    "\t\"datatransit\": {\n"
    "\t\t\"local\": {\n"
    "\t\t\t\"capacity\": 1000\n"
    "\t\t},\n"
    "\t\t\"remote\": {\n"
    "\t\t\t\"ip\": \"127.0.0.1\",\n"
    "\t\t\t\"port\": 6101,\n"
    "\t\t\t\"maxConnection\": 100,\n"
    "\t\t\t\"maxIdleConnection\": 10,\n"
    "\t\t\t\"reserveConnection\": 5,\n"
    "\t\t\t\"getConnectionTimeout\": 100,\n"
    "\t\t\t\"checkAliveOnGet\": false,\n"
    "\t\t\t\"checkAliveOnPut\": false \n"
    "\t\t}\n"
    "\t},\n"
    "\n"
    "\t\"publish\": {\n"
    "\t\t\"valueTopic\": \"value\",\n"
    "\t\t\"eventTopic\": \"event\",\n"
    "\t\t\"pushInterval\": 60\n"
    "\t}\n"
    "}\n";

const std::string env_json =
    "{\n"
    "\t\"vars\": [\n"
    "\t\t{\n"
    "\t\t\t\"name\": \"@RUNPATH@\",\n"
    "\t\t\t\"value\": \"/home/vagrant/cpp/xboard/build\"\n"
    "\t\t},\n"
    "\t\t{\n"
    "\t\t\t\"name\": \"@LOGPATH@\",\n"
    "\t\t\t\"value\": \"/home/vagrant/cpp/xboard/build/log\"\n"
    "\t\t},\n"
    "\t\t{\n"
    "\t\t\t\"name\": \"@QUEUEPATH@\",\n"
    "\t\t\t\"value\": \"/home/vagrant/cpp/xboard/build/dbs/queue\"\n"
    "\t\t},\n"
    "\t\t{\n"
    "\t\t\t\"name\": \"@RDBPATH@\",\n"
    "\t\t\t\"value\": \"/home/vagrant/cpp/xboard/build/dbs/sqlite\"\n"
    "\t\t},\n"
    "\t\t{\n"
    "\t\t\t\"name\": \"@TFCARD@\",\n"
    "\t\t\t\"value\": \"/dev/sda1\"\n"
    "\t\t},\n"
    "\t\t{\n"
    "\t\t\t\"name\": \"@TSDBPATH@\",\n"
    "\t\t\t\"value\": \"home/vagrant/cpp/xboard/build/dbs/tsdb\"\n"
    "\t\t}\n"
    "\t]\n"
    "}\n";

const std::string grpc_json =
    "{\n"
    "\t\"ip\": \"0.0.0.0\",\n"
    "\t\"port\": 6101\n"
    "}\n";

const std::string interprete_C02_json =
    "{\n"
    "\n"
    "}\n";

const std::string leveldb_json =
    "{\n"
    "\t\"DbOption\": {\n"
    "\t\t\"write_buffer_size\" : 0,\n"
    "\t\t\"max_open_files\": 1000,\n"
    "\t\t\"block_cache_size\": 0,\n"
    "\t\t\"block_size\": 16384,\n"
    "\t\t\"max_file_size\": 16777216,\n"
    "\t\t\"compression\": false,\n"
    "\t\t\"bits_per_key\": 10\n"
    "\t},\n"
    "\n"
    "\t\"ReadOption\": {\n"
    "\t\t\"verify_checksums\": false,\n"
    "\t\t\"fill_cache\": false\n"
    "\t},\n"
    "\n"
    "\t\"WriteOption\": {\n"
    "\t\t\"sync\": false\n"
    "\t}\n"
    "}\n";

const std::string event_json =
    "{\n"
    "\t\"eventPlugin\" : {\n"
    "\t\t\"event\": \"@RUNPATH@/config/event.json\",\n"
    "\t\t\"protocol_path\": \"@RUNPATH@/protocol\",\n"
    "\t\t\"plugin_path\": \"@RUNPATH@/libs\"\n"
    "\t},\n"
    "\n"
    "\t\"eventDB\": {\n"
    "\t\t\"name\": \"sqlite\",\n"
    "\t\t\"conf\": \"@RUNPATH@/config/sqlite.json\"\n"
    "\t},\n"
    "\n"
    "\t\"subscribe\": {\n"
    "\t\t\"valueQueue\": {\n"
    "\t\t\t\"topic\": \"value\",\n"
    "\t\t\t\"queue\": \"north.value\",\n"
    "\t\t\t\"type\": \"chan\",\n"
    "\t\t\t\"capacity\": 10000,\n"
    "\t\t\t\"processors\": []\n"
    "\t\t},\n"
    "\n"
    "\t\t\"eventQueue\": {\n"
    "\t\t\t\"topic\": \"event\",\n"
    "\t\t\t\"queue\": \"north.event\",\n"
    "\t\t\t\"type\": \"chan\",\n"
    "\t\t\t\"capacity\": 1000,\n"
    "\t\t\t\"processors\": []\n"
    "\t\t},\n"
    "\t\t\"sleepInterval\": 1000\n"
    "\t},\n"
    "\n"
    "\t\"rule\": {\n"
    "\t\t\"rule_path\": \"/home/xbrother/rule\"\n"
    "\t},\n"
    "\n"
    "\t\"order\": {\n"
    "\t\t\"first\": \"filter\",\n"
    "\t\t\"second\": \"compress\",\n"
    "\t\t\"third\": \"event\"\n"
    "\t},\n"
    "\n"
    "\t\"alarmType\": [{\n"
    "\t\t\"id\": 1,\n"
    "\t\t\"name\": \"通讯中断\"\n"
    "\t\t},\n"
    "\t\t{\n"
    "\t\t\t\"id\": 30,\n"
    "\t\t\t\"name\": \"停止采集\"\n"
    "\t\t},\n"
    "\t\t{\n"
    "\t\t\t\"id\": 2,\n"
    "\t\t\t\"name\": \"过高报警\"\n"
    "\t\t},\n"
    "\t\t{\n"
    "\t\t\t\"id\": 3,\n"
    "\t\t\t\"name\": \"不正常值\"\n"
    "\t\t},\n"
    "\t\t{\n"
    "\t\t\t\"id\": 4,\n"
    "\t\t\t\"name\": \"过低报警\"\n"
    "\t\t},\n"
    "\t\t{\n"
    "\t\t\t\"id\": 5,\n"
    "\t\t\t\"name\": \"错误数据\"\n"
    "\t\t},\n"
    "\t\t{\n"
    "\t\t\t\"id\": 21,\n"
    "\t\t\t\"name\": \"故障\"\n"
    "\t\t},\n"
    "\t\t{\n"
    "\t\t\t\"id\": 22,\n"
    "\t\t\t\"name\": \"事件\"\n"
    "\t\t}],\n"
    "\n"
    "\t\"alarmLevel\": [{\n"
    "\t\t\t\"id\": 1,\n"
    "\t\t\t\"name\": \"紧急\"\n"
    "\t\t},\n"
    "\t\t{\n"
    "\t\t\t\"id\": 2,\n"
    "\t\t\t\"name\": \"严重\"\n"
    "\t\t},\n"
    "\t\t{\n"
    "\t\t\t\"id\": 3,\n"
    "\t\t\t\"name\": \"重要\"\n"
    "\t\t},\n"
    "\t\t{\n"
    "\t\t\t\"id\": 4,\n"
    "\t\t\t\"name\": \"次要\"\n"
    "\t\t},\n"
    "\t\t{\n"
    "\t\t\t\"id\": 5,\n"
    "\t\t\t\"name\": \"预警\"\n"
    "\t\t}],\n"
    "\n"
    "\t\"confirmStatus\": [{\n"
    "\t\t\t\"id\": 1,\n"
    "\t\t\t\"name\": \"产生\"\n"
    "\t\t},\n"
    "\t\t{\n"
    "\t\t\t\"id\": 2,\n"
    "\t\t\t\"name\": \"恢复\"\n"
    "\t\t},\n"
    "\t\t{\n"
    "\t\t\t\"id\": 3,\n"
    "\t\t\t\"name\": \"受理\"\n"
    "\t\t},\n"
    "\t\t{\n"
    "\t\t\t\"id\": 4,\n"
    "\t\t\t\"name\": \"确认\"\n"
    "\t\t},\n"
    "\t\t{\n"
    "\t\t\t\"id\": 5,\n"
    "\t\t\t\"name\": \"屏蔽\"\n"
    "\t\t},\n"
    "\t\t{\n"
    "\t\t\t\"id\": 6,\n"
    "\t\t\t\"name\": \"复杂收敛\"\n"
    "\t\t},\n"
    "\t\t{\n"
    "\t\t\t\"id\": 7,\n"
    "\t\t\t\"name\": \"派单\"\n"
    "\t\t},\n"
    "\t\t{\n"
    "\t\t\t\"id\": 8,\n"
    "\t\t\t\"name\": \"撤销派单\"\n"
    "\t\t}]\n"
    "}\n"
    "\n";

const std::string rule_schema =
    "{\n"
    "\t\"schemas\": [\n"
    "\t\t{\n"
    "\t\t\t\"name\": \"ThresholdRule\",\n"
    "\t\t\t\"displayName\": \"静态阈值算法\",\n"
    "\t\t\t\"uiSchema\": {\n"
    "\t\t\t\t\"@type\": \"type.googleapis.com/xtwin.api.type.JSONContent\",\n"
    "\t\t\t\t\"json\": \"{\"$schema\":\"http://json-schema.org/draft-04/schema#\",\"$ref\":\"#/definitions/ThresholdRule\",\"definitions\":{\"ThresholdRule\":{\"required\":[\"name\",\"display_name\",\"level\",\"content_tpl\",\"suggestion\",\"trigger_operator\",\"trigger_threshold\",\"trigger_time\",\"recover_operator\",\"recover_threshold\",\"recover_time\"],\"properties\":{\"name\":{\"type\":\"string\",\"title\":\"自定义编码\"},\"display_name\":{\"maxLength\":20,\"type\":\"string\",\"title\":\"规则名称\"},\"trigger_operator\":{\"enum\":[1,2,3,4,5,6],\"enumNames\":[\"\\u003e\",\"=\",\"\\u003c\",\"\\u003e=\",\"\\u003c=\",\"!=\"],\"type\":\"integer\",\"title\":\"告警运算符\",\"default\":1},\"trigger_threshold\":{\"type\":\"number\",\"title\":\"告警值\"},\"recover_operator\":{\"enum\":[1,2,3,4,5,6],\"enumNames\":[\"\\u003e\",\"=\",\"\\u003c\",\"\\u003e=\",\"\\u003c=\",\"!=\"],\"type\":\"integer\",\"title\":\"恢复运算符\",\"default\":1},\"recover_threshold\":{\"type\":\"number\",\"title\":\"恢复值\"},\"level\":{\"enum\":[1,2,3,4,5],\"enumNames\":[\"紧急\",\"严重\",\"重要\",\"次要\",\"预警\"],\"type\":\"integer\",\"title\":\"告警等级\",\"default\":1},\"recover_time\":{\"maximum\":65535,\"type\":\"number\",\"title\":\"闪烁时间\"},\"trigger_time\":{\"maximum\":65535,\"type\":\"number\",\"title\":\"超限时间\"},\"content_tpl\":{\"maxLength\":64,\"title\":\"告警内容\"},\"suggestion\":{\"maxLength\":64,\"title\":\"处理建议\"}},\"additionalProperties\":false,\"type\":\"object\"}}}\"\n"
    "\t\t\t}\n"
    "\t\t},\n"
    "\t\t{\n"
    "\t\t\t\"name\": \"ChangeRule\",\n"
    "\t\t\t\"displayName\": \"变化算法\",\n"
    "\t\t\t\"uiSchema\": {\n"
    "\t\t\t\t\"@type\": \"type.googleapis.com/xtwin.api.type.JSONContent\",\n"
    "\t\t\t\t\"json\": \"{\"$schema\":\"http://json-schema.org/draft-04/schema#\",\"$ref\":\"#/definitions/ChangeRule\",\"definitions\":{\"ChangeRule\":{\"required\":[\"name\",\"display_name\",\"level\",\"content_tpl\"],\"properties\":{\"name\":{\"type\":\"string\",\"title\":\"自定义编码\"},\"display_name\":{\"maxLength\":20,\"type\":\"string\",\"title\":\"规则名称\"},\"level\":{\"enum\":[1,2,3,4,5],\"enumNames\":[\"紧急\",\"严重\",\"重要\",\"次要\",\"预警\"],\"type\":\"integer\",\"title\":\"告警等级\",\"default\":1},\"content_tpl\":{\"maxLength\":64,\"title\":\"告警内容\"}},\"additionalProperties\":false,\"type\":\"object\"}}}\"\n"
    "\t\t\t}\n"
    "\t\t},\n"
    "\t\t{\n"
    "\t\t\t\"name\": \"ValidateRule\",\n"
    "\t\t\t\"displayName\": \"有效性算法\",\n"
    "\t\t\t\"uiSchema\": {\n"
    "\t\t\t\t\"@type\": \"type.googleapis.com/xtwin.api.type.JSONContent\",\n"
    "\t\t\t\t\"json\": \"{\"$schema\":\"http://json-schema.org/draft-04/schema#\",\"$ref\":\"#/definitions/ValidateRule\",\"definitions\":{\"ValidateRule\":{\"required\":[\"name\",\"display_name\",\"level\",\"content_tpl\",\"maximum\",\"exclusive_maximum\",\"minimum\",\"exclusive_minimum\",\"filter_type\",\"filter_value\"],\"properties\":{\"name\":{\"type\":\"string\",\"title\":\"自定义编码\"},\"display_name\":{\"maxLength\":20,\"type\":\"string\",\"title\":\"规则名称\"},\"maximum\":{\"type\":\"integer\",\"title\":\"最大值\"},\"exclusive_maximum\":{\"type\":\"boolean\",\"title\":\"最大值有效性\"},\"minimum\":{\"type\":\"integer\",\"title\":\"最小值\"},\"exclusive_minimum\":{\"type\":\"boolean\",\"title\":\"最小值有效性\"},\"level\":{\"enum\":[1,2,3,4,5],\"enumNames\":[\"紧急\",\"严重\",\"重要\",\"次要\",\"预警\"],\"type\":\"integer\",\"title\":\"告警等级\",\"default\":1},\"filter_type\":{\"enum\":[\"times\",\"interval\"],\"enumNames\":[\"次数\",\"时间间隔(s)\"],\"type\":\"string\",\"title\":\"过滤类型\",\"default\":\"times\"},\"filter_value\":{\"type\":\"integer\",\"title\":\"次数/时间（s）\"},\"content_tpl\":{\"maxLength\":64,\"title\":\"告警内容\"},\"suggestion\":{\"maxLength\":64,\"title\":\"处理建议\"}},\"additionalProperties\":false,\"type\":\"object\"}}}\"\n"
    "\t\t\t}\n"
    "\t\t},\n"
    "\t\t{\n"
    "\t\t\t\"name\": \"Compress\",\n"
    "\t\t\t\"displayName\": \"压缩算法\",\n"
    "\t\t\t\"uiSchema\": {\n"
    "\t\t\t\t\"@type\": \"type.googleapis.com/xtwin.api.type.JSONContent\",\n"
    "\t\t\t\t\"json\": \"{\"$schema\":\"http://json-schema.org/draft-04/schema#\",\"$ref\":\"#/definitions/Compress\",\"definitions\":{\"Compress\":{\"required\":[\"compress_type\",\"mode\",\"value\",\"interval\"],\"properties\":{\"compress_type\":{\"enum\":[\"default\"],\"enumNames\":[\"默认\"],\"type\":\"string\",\"title\":\"压缩器类型\",\"default\":\"default\"},\"mode\":{\"enum\":[\"ratio\",\"value\"],\"enumNames\":[\"变化率\",\"变化大小\"],\"type\":\"string\",\"title\":\"压缩方式\",\"default\":\"ratio\"},\"value\":{\"type\":\"number\",\"title\":\"参数值\"},\"interval\":{\"type\":\"number\",\"title\":\"最大间隔\"}},\"additionalProperties\":false,\"type\":\"object\"}}}\"\n"
    "\t\t\t}\n"
    "\t\t}\n"
    "\t]\n"
    "}\n";

const std::string north_json =
    "{\n"
    "\t\"plugin_manager\" : {\n"
    "\t\t\"norths\": \"@RUNPATH@/config/norths.json\",\n"
    "\t\t\"protocol_path\": \"@RUNPATH@/protocol\",\n"
    "\t\t\"plugin_path\": \"@RUNPATH@/northor\"\n"
    "\t},\n"
    "\n"
    "\t\"threadPool\": {\n"
    "\t\t\"maxCoroutineCount\": 1024,\n"
    "\t\t\"minThreadNumber\": 1,\n"
    "\t\t\"maxThreadNumber\": 1\n"
    "\t},\n"
    "\n"
    "\t\"optionDB\": {\n"
    "\t\t\"name\": \"sqlite\",\n"
    "\t\t\"conf\": \"@RUNPATH@/config/sqlite.json\"\n"
    "\t},\n"
    "\n"
    "\t\"datatransit\": {\n"
    "\t\t\"local\": {\n"
    "\t\t\t\"capacity\": 1000\n"
    "\t\t},\n"
    "\t\t\"remote\": {\n"
    "\t\t\t\"ip\": \"127.0.0.1\",\n"
    "\t\t\t\"port\": 6101,\n"
    "\t\t\t\"maxConnection\": 100,\n"
    "\t\t\t\"maxIdleConnection\": 10,\n"
    "\t\t\t\"reserveConnection\": 5,\n"
    "\t\t\t\"getConnectionTimeout\": 100,\n"
    "\t\t\t\"checkAliveOnGet\": false,\n"
    "\t\t\t\"checkAliveOnPut\": false \n"
    "\t\t}\n"
    "\t},\n"
    "\n"
    "\t\"subscribe\": {\n"
    "\t\t\"valueQueue\": {\n"
    "\t\t\t\"topic\": \"value\",\n"
    "\t\t\t\"queue\": \"north.value\",\n"
    "\t\t\t\"type\": \"chan\",\n"
    "\t\t\t\"capacity\": 10000,\n"
    "\t\t\t\"processors\": [\n"
    "\t\t\t]\n"
    "\t\t},\n"
    "\t\t\"eventQueue\": {\n"
    "\t\t\t\"topic\": \"event\",\n"
    "\t\t\t\"queue\": \"north.event\",\n"
    "\t\t\t\"type\": \"chan\",\n"
    "\t\t\t\"capacity\": 1000,\n"
    "\t\t\t\"processors\": [\n"
    "\t\t\t]\n"
    "\t\t},\n"
    "\t\t\"sleepInterval\": 1000\n"
    "\t}\n"
    "}\n";

const std::string norths_json =
    "{\n"
    "\t\"norths\": [\n"
    "\t\t{\n"
    "\t\t\t\"name\": \"NsqNorth\",\n"
    "\t\t\t\"desc\": \"nsqЭ�鱱��������\",\n"
    "\t\t\t\"plugin\": \"libnsq_northor.so\",\n"
    "\t\t\t\"version\": \"0.0.1\",\n"
    "\t\t\t\"updated_at\": 1646480106,\n"
    "\t\t\t\"protocols\": [\n"
    "\t\t\t\t\"nsq\"\n"
    "\t\t\t],\n"
    "\t\t\t\"path\": \"local\"\n"
    "\t\t},\n"
    "\t\t{\n"
    "\t\t\t\"name\": \"MqttNorth\",\n"
    "\t\t\t\"desc\": \"mqttЭ�鱱��������\",\n"
    "\t\t\t\"plugin\": \"libmqtt_northor.so\",\n"
    "\t\t\t\"version\": \"0.0.1\",\n"
    "\t\t\t\"updated_at\": 1646480106,\n"
    "\t\t\t\"protocols\": [\n"
    "\t\t\t\t\"mqtt\"\n"
    "\t\t\t],\n"
    "\t\t\t\"path\": \"local\"\n"
    "\t\t},\n"
    "\t\t{\n"
    "\t\t\t\"name\": \"SnmpNorth\",\n"
    "\t\t\t\"desc\": \"snmpЭ�鱱��������\",\n"
    "\t\t\t\"plugin\": \"libsnmp_northor.so\",\n"
    "\t\t\t\"version\": \"0.0.1\",\n"
    "\t\t\t\"updated_at\": 1646480106,\n"
    "\t\t\t\"protocols\": [\n"
    "\t\t\t\t\"snmpV1\",\n"
    "\t\t\t\t\"snmpV2\",\n"
    "\t\t\t\t\"snmpV3\"\n"
    "\t\t\t],\n"
    "\t\t\t\"path\": \"local\"\n"
    "\t\t},\n"
    "\t\t{\n"
    "\t\t\t\"name\": \"ModbusTCPNorth\",\n"
    "\t\t\t\"desc\": \"modbusTCPЭ�鱱��������\",\n"
    "\t\t\t\"plugin\": \"libmodbusTCP_northor.so\",\n"
    "\t\t\t\"version\": \"0.0.1\",\n"
    "\t\t\t\"updated_at\": 1646480106,\n"
    "\t\t\t\"protocols\": [\n"
    "\t\t\t\t\"modbusTCP\"\n"
    "\t\t\t],\n"
    "\t\t\t\"path\": \"local\"\n"
    "\t\t},\n"
    "\t\t{\n"
    "\t\t\t\"name\": \"XbrotherNorth\",\n"
    "\t\t\t\"desc\": \"����restfulЭ�鱱��������\",\n"
    "\t\t\t\"plugin\": \"libxbrother_northor.so\",\n"
    "\t\t\t\"version\": \"0.0.1\",\n"
    "\t\t\t\"updated_at\": 1646480106,\n"
    "\t\t\t\"protocols\": [\n"
    "\t\t\t\t\"xbrother\"\n"
    "\t\t\t],\n"
    "\t\t\t\"path\": \"local\"\n"
    "\t\t},\n"
    "\t\t{\n"
    "\t\t\t\"name\": \"104North\",\n"
    "\t\t\t\"desc\": \"104Э�鱱��������\",\n"
    "\t\t\t\"plugin\": \"lib104_northor.so\",\n"
    "\t\t\t\"version\": \"0.0.1\",\n"
    "\t\t\t\"updated_at\": 1646480106,\n"
    "\t\t\t\"protocols\": [\n"
    "\t\t\t\t\"104\"\n"
    "\t\t\t],\n"
    "\t\t\t\"path\": \"local\"\n"
    "\t\t},\n"
    "\t\t{\n"
    "\t\t\t\"name\": \"IEC61850North\",\n"
    "\t\t\t\"desc\": \"61850Э�鱱��������\",\n"
    "\t\t\t\"plugin\": \"lib61850_northor.so\",\n"
    "\t\t\t\"version\": \"0.0.1\",\n"
    "\t\t\t\"updated_at\": 1646480106,\n"
    "\t\t\t\"protocols\": [\n"
    "\t\t\t\t\"61850\"\n"
    "\t\t\t],\n"
    "\t\t\t\"path\": \"local\"\n"
    "\t\t},\n"
    "\t\t{\n"
    "\t\t\t\"name\": \"OdccNorth\",\n"
    "\t\t\t\"desc\": \"odccЭ�鱱��������\",\n"
    "\t\t\t\"plugin\": \"libodcc_northor.so\",\n"
    "\t\t\t\"version\": \"0.0.1\",\n"
    "\t\t\t\"updated_at\": 1646480106,\n"
    "\t\t\t\"protocols\": [\n"
    "\t\t\t\t\"odcc\"\n"
    "\t\t\t],\n"
    "\t\t\t\"path\": \"local\"\n"
    "\t\t},\n"
    "\t\t{\n"
    "\t\t\t\"name\": \"BNorth\",\n"
    "\t\t\t\"desc\": \"b�ӿ�Э�鱱��������\",\n"
    "\t\t\t\"plugin\": \"libb_northor.so\",\n"
    "\t\t\t\"version\": \"0.0.1\",\n"
    "\t\t\t\"updated_at\": 1646480106,\n"
    "\t\t\t\"protocols\": [\n"
    "\t\t\t\t\"b1\",\n"
    "\t\t\t\t\"b2\",\n"
    "\t\t\t\t\"b3\"\n"
    "\t\t\t],\n"
    "\t\t\t\"path\": \"local\"\n"
    "\t\t},\n"
    "\t\t{\n"
    "\t\t\t\"name\": \"CNorth\",\n"
    "\t\t\t\"desc\": \"c�ӿ�Э�鱱��������\",\n"
    "\t\t\t\"plugin\": \"libc_northor.so\",\n"
    "\t\t\t\"version\": \"0.0.1\",\n"
    "\t\t\t\"updated_at\": 1646480106,\n"
    "\t\t\t\"protocols\": [\n"
    "\t\t\t\t\"c1\",\n"
    "\t\t\t\t\"c2\",\n"
    "\t\t\t\t\"c3\"\n"
    "\t\t\t],\n"
    "\t\t\t\"path\": \"local\"\n"
    "\t\t},\n"
    "\t\t{\n"
    "\t\t\t\"name\": \"TestNorth\",\n"
    "\t\t\t\"desc\": \"���Ա���������\",\n"
    "\t\t\t\"plugin\": \"libtest_northor.so\",\n"
    "\t\t\t\"version\": \"0.0.1\",\n"
    "\t\t\t\"updated_at\": 1646480106,\n"
    "\t\t\t\"protocols\": [\n"
    "\t\t\t\t\"test\"\n"
    "\t\t\t],\n"
    "\t\t\t\"path\": \"local\"\n"
    "\t\t}\n"
    "\t]\n"
    "}\n";

const std::string process_json =
    "{\n"
    "\t\"processor_manager\": {\n"
    "\t\t\"processors\": \"@RUNPATH@/config/processors.json\",\n"
    "\t\t\"plugin_path\": \"@RUNPATH@/processor\"\n"
    "\t},\n"
    "\n"
    "\t\"threadPool\": {\n"
    "\t\t\"maxCoroutineCount\": 1024,\n"
    "\t\t\"minThreadNumber\": 1,\n"
    "\t\t\"maxThreadNumber\": 2\n"
    "\t}\n"
    "}\n";

const std::string processors_json =
    "{\n"
    "\t\"processors\": [\n"
    "\t]\n"
    "}\n";

const std::string schedule_simple_json =
    "{\n"
    "\t\"threadPool\": {\n"
    "\t\t\"maxCoroutineCount\": 1024,\n"
    "\t\t\"minThreadNumber\": 1,\n"
    "\t\t\"maxThreadNumber\": 1\n"
    "\t},\n"
    "\n"
    "\t\"triggerPolicy\": {\n"
    "\t\t\"dataTrigger\": {\n"
    "\t\t\t\"enable\": false\n"
    "\t\t},\n"
    "\t\t\"eventTrigger\": {\n"
    "\t\t\t\"enable\": false\n"
    "\t\t},\n"
    "\t\t\"timeTrigger\": {\n"
    "\t\t\t\"enable\": true,\n"
    "\t\t\t\"cycle\": 1000\n"
    "\t\t}\n"
    "\t},\n"
    "\n"
    "\t\"interprete\": {\n"
    "\t\t\"name\": \"C02\",\n"
    "\t\t\"conf\": \"@RUNPATH@/config/interprete_C02.json\"\n"
    "\t}\n"
    "}\n";

const std::string sqlite_json =
    "{\n"
    "\t\"path\": \"@RDBPATH@/sqlite.db\"\n"
    "}\n";

const std::string file_json =
    "{\n"
    "\t\"path\": \"@RUNPATH@/config/collect_ke.json\"\n"
    "}\n";

const std::string strategy_json =
    "{\n"
    "\t\"schedule\": {\n"
    "\t\t\"name\": \"simple\",\n"
    "\t\t\"conf\": \"@RUNPATH@/config/schedule_simple.json\"\n"
    "\t},\n"
    "\n"
    "\t\"infoDB\": {\n"
    "\t\t\"name\": \"sqlite\",\n"
    "\t\t\"conf\": \"@RUNPATH@/config/sqlite.json\"\n"
    "\t},\n"
    "\n"
    "\t\"flushInfoDBInterval\": 5000,\n"
    "\n"
    "\t\"subscribe\": {\n"
    "\t\t\"valueQueue\": {\n"
    "\t\t\t\"topic\": \"value\",\n"
    "\t\t\t\"queue\": \"strategy.value\",\n"
    "\t\t\t\"type\": \"chan\",\n"
    "\t\t\t\"capacity\": 10000,\n"
    "\t\t\t\"processors\": [\n"
    "\t\t\t]\n"
    "\t\t},\n"
    "\t\t\"eventQueue\": {\n"
    "\t\t\t\"topic\": \"event\",\n"
    "\t\t\t\"queue\": \"strategy.event\",\n"
    "\t\t\t\"type\": \"chan\",\n"
    "\t\t\t\"capacity\": 1000,\n"
    "\t\t\t\"processors\": [\n"
    "\t\t\t]\n"
    "\t\t},\n"
    "\t\t\"sleepInterval\": 1000\n"
    "\t}\n"
    "}\n";

const std::string tsdb_json =
    "{\n"
    "\t\"threadPool\": {\n"
    "\t\t\"maxCoroutineCount\": 1024,\n"
    "\t\t\"minThreadNumber\": 1,\n"
    "\t\t\"maxThreadNumber\": 1\n"
    "\t},\n"
    "\n"
    "\t\"confDB\": {\n"
    "\t\t\"name\": \"sqlite\",\n"
    "\t\t\"conf\": \"@RUNPATH@/config/sqlite.json\"\n"
    "\t},\n"
    "\n"
    "\t\"subscribe\": {\n"
    "\t\t\"valueQueue\": {\n"
    "\t\t\t\"topic\": \"value\",\n"
    "\t\t\t\"queue\": \"tsdb.value\",\n"
    "\t\t\t\"type\": \"chan\",\n"
    "\t\t\t\"capacity\": 10000,\n"
    "\t\t\t\"processors\": [\n"
    "\t\t\t]\n"
    "\t\t},\n"
    "\t\t\"eventQueue\": {\n"
    "\t\t\t\"topic\": \"event\",\n"
    "\t\t\t\"queue\": \"tsdb.event\",\n"
    "\t\t\t\"type\": \"chan\",\n"
    "\t\t\t\"capacity\": 1000,\n"
    "\t\t\t\"processors\": [\n"
    "\t\t\t]\n"
    "\t\t},\n"
    "\t\t\"sleepInterval\": 1000\n"
    "\t},\n"
    "\n"
    "\t\"storageDefault\": {\n"
    "\t\t\"staticConf\": {\n"
    "\t\t\t\"maxSearchTimeLength\": 3,\n"
    "\t\t\t\"maxSearchPointCount\": 50,\n"
    "\t\t\t\"persistenceDevice\": \"@TFCARD@\",\n"
    "\t\t\t\"persistenceDir\": \"@TSDBPATH@\"\n"
    "\t\t},\n"
    "\t\t\"dynamicConf\": {\n"
    "\t\t\t\"spotTimeInterval\": 300,\n"
    "\t\t\t\"maxPersistenceTime\": 30,\n"
    "\t\t\t\"storage\": false\n"
    "\t\t\t\"maxEvent\": 10000\n"
    "\t\t}\n"
    "\t},\n"
    "\n"
    "\t\"tsdbEngine\": {\n"
    "\t\t\"name\": \"leveldb\",\n"
    "\t\t\"conf\": \"@RUNPATH@/config/leveldb.json\"\n"
    "\t}\n"
    "}\n";

const std::string xboard_json =
    "{\n"
    "\t\"logger\": {\n"
    "\t\t\"dir\": \"@LOGPATH@\",\n"
    "\t\t\"run\": \"xboardRun.log\",\n"
    "\t\t\"debug\": \"xboardDebug.log\",\n"
    "\t\t\"count\": 3,\n"
    "\t\t\"size\": 5,\n"
    "\t\t\"unit\": \"MB\",\n"
    "\t\t\"level\": \"info\",\n"
    "\t\t\"flushInterval\": 1\n"
    "\t},\n"
    "\n"
    "\t\"app_manager\": {\n"
    "\t\t\"apps\": \"@RUNPATH@/config/apps.json\",\n"
    "\t\t\"plugin_path\": \"@RUNPATH@/app\"\n"
    "\t}\n"
    "}\n";

const std::string event_rule_schema = R"(
    {
        "schemas": [
            {
                "name": "ThresholdRule",
                "displayName": "静态阈值算法",
                "uiSchema": {
                    "@type": "type.googleapis.com/xtwin.api.type.JSONContent",
                    "json": "{\"$schema\":\"http://json-schema.org/draft-04/schema#\",\"$ref\":\"#/definitions/ThresholdRule\",\"definitions\":{\"ThresholdRule\":{\"required\":[\"name\",\"display_name\",\"level\",\"content_tpl\",\"suggestion\",\"trigger_operator\",\"trigger_threshold\",\"trigger_time\",\"recover_operator\",\"recover_threshold\",\"recover_time\"],\"properties\":{\"name\":{\"type\":\"string\",\"title\":\"自定义编码\"},\"display_name\":{\"maxLength\":20,\"type\":\"string\",\"title\":\"规则名称\"},\"trigger_operator\":{\"enum\":[1,2,3,4,5,6],\"enumNames\":[\"\\u003e\",\"=\",\"\\u003c\",\"\\u003e=\",\"\\u003c=\",\"!=\"],\"type\":\"integer\",\"title\":\"告警运算符\",\"default\":1},\"trigger_threshold\":{\"type\":\"number\",\"title\":\"告警值\"},\"recover_operator\":{\"enum\":[1,2,3,4,5,6],\"enumNames\":[\"\\u003e\",\"=\",\"\\u003c\",\"\\u003e=\",\"\\u003c=\",\"!=\"],\"type\":\"integer\",\"title\":\"恢复运算符\",\"default\":1},\"recover_threshold\":{\"type\":\"number\",\"title\":\"恢复值\"},\"level\":{\"enum\":[1,2,3,4,5],\"enumNames\":[\"紧急\",\"严重\",\"重要\",\"次要\",\"预警\"],\"type\":\"integer\",\"title\":\"告警等级\",\"default\":1},\"recover_time\":{\"maximum\":65535,\"type\":\"number\",\"title\":\"闪烁时间\"},\"trigger_time\":{\"maximum\":65535,\"type\":\"number\",\"title\":\"超限时间\"},\"content_tpl\":{\"maxLength\":64,\"title\":\"告警内容\"},\"suggestion\":{\"maxLength\":64,\"title\":\"处理建议\"}},\"additionalProperties\":false,\"type\":\"object\"}}}"
                }
            },
            {
                "name": "ChangeRule",
                "displayName": "变化算法",
                "uiSchema": {
                    "@type": "type.googleapis.com/xtwin.api.type.JSONContent",
                    "json": "{\"$schema\":\"http://json-schema.org/draft-04/schema#\",\"$ref\":\"#/definitions/ChangeRule\",\"definitions\":{\"ChangeRule\":{\"required\":[\"name\",\"display_name\",\"level\",\"content_tpl\"],\"properties\":{\"name\":{\"type\":\"string\",\"title\":\"自定义编码\"},\"display_name\":{\"maxLength\":20,\"type\":\"string\",\"title\":\"规则名称\"},\"level\":{\"enum\":[1,2,3,4,5],\"enumNames\":[\"紧急\",\"严重\",\"重要\",\"次要\",\"预警\"],\"type\":\"integer\",\"title\":\"告警等级\",\"default\":1},\"content_tpl\":{\"maxLength\":64,\"title\":\"告警内容\"}},\"additionalProperties\":false,\"type\":\"object\"}}}"
                }
            },
            {
                "name": "ValidateRule",
                "displayName": "有效性算法",
                "uiSchema": {
                    "@type": "type.googleapis.com/xtwin.api.type.JSONContent",
                    "json": "{\"$schema\":\"http://json-schema.org/draft-04/schema#\",\"$ref\":\"#/definitions/ValidateRule\",\"definitions\":{\"ValidateRule\":{\"required\":[\"name\",\"display_name\",\"level\",\"content_tpl\",\"maximum\",\"exclusive_maximum\",\"minimum\",\"exclusive_minimum\",\"filter_type\",\"filter_value\"],\"properties\":{\"name\":{\"type\":\"string\",\"title\":\"自定义编码\"},\"display_name\":{\"maxLength\":20,\"type\":\"string\",\"title\":\"规则名称\"},\"maximum\":{\"type\":\"integer\",\"title\":\"最大值\"},\"exclusive_maximum\":{\"type\":\"boolean\",\"title\":\"最大值有效性\"},\"minimum\":{\"type\":\"integer\",\"title\":\"最小值\"},\"exclusive_minimum\":{\"type\":\"boolean\",\"title\":\"最小值有效性\"},\"level\":{\"enum\":[1,2,3,4,5],\"enumNames\":[\"紧急\",\"严重\",\"重要\",\"次要\",\"预警\"],\"type\":\"integer\",\"title\":\"告警等级\",\"default\":1},\"filter_type\":{\"enum\":[\"times\",\"interval\"],\"enumNames\":[\"次数\",\"时间间隔(s)\"],\"type\":\"string\",\"title\":\"过滤类型\",\"default\":\"times\"},\"filter_value\":{\"type\":\"integer\",\"title\":\"次数/时间（s）\"},\"content_tpl\":{\"maxLength\":64,\"title\":\"告警内容\"},\"suggestion\":{\"maxLength\":64,\"title\":\"处理建议\"}},\"additionalProperties\":false,\"type\":\"object\"}}}"
                }
            },
            {
                "name": "Compress",
                "displayName": "压缩算法",
                "uiSchema": {
                    "@type": "type.googleapis.com/xtwin.api.type.JSONContent",
                    "json": "{\"$schema\":\"http://json-schema.org/draft-04/schema#\",\"$ref\":\"#/definitions/Compress\",\"definitions\":{\"Compress\":{\"required\":[\"compress_type\",\"mode\",\"value\",\"interval\"],\"properties\":{\"compress_type\":{\"enum\":[\"default\"],\"enumNames\":[\"默认\"],\"type\":\"string\",\"title\":\"压缩器类型\",\"default\":\"default\"},\"mode\":{\"enum\":[\"ratio\",\"value\"],\"enumNames\":[\"变化率\",\"变化大小\"],\"type\":\"string\",\"title\":\"压缩方式\",\"default\":\"ratio\"},\"value\":{\"type\":\"number\",\"title\":\"参数值\"},\"interval\":{\"type\":\"number\",\"title\":\"最大间隔\"}},\"additionalProperties\":false,\"type\":\"object\"}}}"
                }
            }
        ]
    }
    )";
