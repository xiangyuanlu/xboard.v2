#pragma once

#include <string>
#include <vector>

#include "third_party/xpack/json.h"

namespace xbrother {

//命令动作
struct ProtocolAction {
  std::string name;
  std::vector<std::string> params;

  XPACK(O(name, params));
};

//流程控制
struct ProtocolFlowCtrl {
  int id;
  int type;
  std::vector<ProtocolAction> actions;
  int packet_id;
  std::string params;

  XPACK(O(id, type, actions, packet_id, params));
};

//命令收发流程
struct ProtocolFlow {
  std::string id;
  std::vector<ProtocolFlowCtrl> flow_control;

  XPACK(O(id, flow_control));
};

//协议数据包
struct ProtocolPacket {
  int id;
  std::string desc;
  std::vector<ProtocolAction> actions;
  std::vector<std::string> fields;

  XPACK(O(id, desc, actions, fields));
};

//协议字段
struct ProtocolField {
  std::string name;
  std::string desc;
  int length;
  int value_source;
  std::string deft;
  std::string parse_function;
  int padding_mode;
  std::string padding_value;
  std::string convert_function;

  XPACK(O(name, desc, length, value_source), A(deft, "default"), O(parse_function, padding_mode, padding_value, convert_function));
};

//协议配置，对应比如modbusRTU.json
struct ProtocolConf {
  std::string protocol;
  std::string description;
  std::string version;
  std::string agent;
  std::vector<std::string> transfer;
  std::vector<std::string> params;
  std::string pri;
  std::vector<ProtocolField> fields;
  std::vector<ProtocolPacket> packets;
  std::vector<ProtocolFlow> flows;

  XPACK(O(protocol, description, version, agent, transfer, params), A(pri, "private"), O(fields, packets, flows));
};
struct AlpProtocolConf {
  std::string name;
  std::string version;
  std::string tlp_driver_name;
  std::vector<std::string> validate_tlp_names;

  XPACK(O(name, version, tlp_driver_name, validate_tlp_names));
};

struct AlpProtocolConf2 {
  std::string name;
  std::string version;
  std::string tlp_driver_name;
  std::vector<std::string> validate_tlp_names;

  XPACK(O(name, version, tlp_driver_name, validate_tlp_names));
};

}  // namespace xbrother
