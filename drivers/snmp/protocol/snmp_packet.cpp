#include "snmp_packet.h"

#include <libsnmp.h>
#include <absl/strings/numbers.h>
#include <absl/strings/str_split.h>
#include <absl/strings/strip.h>

#include <set>
#include <string_view>
#include "pkg/util/log/log.h"

// Convert regex OID to normal OID.
// e.g. "1\.3\.6\.1\.4\.1\.59326\.2\.1\.15\.6" -> "1.3.6.1.4.1.59326.2.1.15.6"
// If the OID contains real regex chars (not just escaped dots), extract the
// numeric prefix up to the first unrecognized pattern.

static std::string regexOidToOid(const std::string &oid_regex) {
  std::string result;
  for (size_t i = 0; i < oid_regex.size(); i++) {
    char c = oid_regex[i];
    if (c == '\\' && i + 1 < oid_regex.size() && oid_regex[i + 1] == '.') {
      result += '.';
      i++;
    } else if (std::isdigit(c) || c == '.') {
      result += c;
    } else {
      break;
    }
  }
  while (!result.empty() && result.back() == '.') {
    result.pop_back();
  }
  return result;
}

const long MIN_RID = 1000;
const long MAX_RID = 32767;

SnmpRequestPacket::SnmpRequestPacket(CommandType mode, std::string version, std::string community, std::string ip, std::string port) {
  mode_ = mode;
  ver_ = version;
  comm_ = community;
  req_ip_ = ip;
  req_port_ = port;
  req_id = MIN_RID;
}

int SnmpRequestPacket::pack() {
  // get包不重复组装
  if (CommandType::ReadCommand == mode_ && buf_len > 0) {
    return buf_len;
  }
  SnmpMessage snmpmsg;
  Pdu pdu;  // construct a Pdu object
  Vb vb;
  int ver_enum = 1;
  // if(std::string::npos != ver_.find("0") || std::string::npos != ver_.find("v1") || std::string::npos != ver_.find("V1")){
  if(std::string::npos != ver_.find("0") || std::string::npos != ver_.find("1")){
    ver_enum = 0;
  }
  // try {
  //   ver_enum = std::stoi(ver_);
  // } catch (const std::exception& e) {
  //   Error("version format is wrong ver:{},use defalut v2c", ver_);
  // }

  snmp_version version = snmp_version(ver_enum);
  //comminuty=public|ver=3|level=2
  int pos = comm_.find("|");
  std::string true_com = comm_;
  std::string write_com = true_com;
  if(std::string::npos != pos){
    true_com = comm_.substr(0, pos);
    write_com = true_com;
    if ((pos + 1) < comm_.size()) {
      if (comm_.substr(pos + 1) != "") {
        write_com = comm_.substr(pos + 1);
      }
    }
  }
  OctetStr community(true_com.c_str());
  //读命令
  std::set<std::string> addedOids;
  if (CommandType::ReadCommand == mode_) {
    for (auto&& oid_str : oidList_) {
      Oid oid(oid_str.c_str());
      if (oid.valid()) {
        vb.set_oid(oid);
        pdu += vb;
      } else {
        std::string converted = regexOidToOid(oid_str);
        Debug("pack regex oid: {} -> {}", oid_str, converted);
        if (!converted.empty() && addedOids.find(converted) == addedOids.end()) {
          Oid cvtOid(converted.c_str());
          if (cvtOid.valid()) {
            vb.set_oid(cvtOid);
            pdu += vb;
            addedOids.insert(converted);
          } else {
            Error("pack regex oid converted invalid: {}", converted);
          }
        }
      }
    }
    pdu.set_type(sNMP_PDU_GET);
  } else if (CommandType::WriteCommand == mode_) {
    community = write_com.c_str();
    switch (val_type_) {
      case SVInt: {
        if (0 == args.index()) {
          int val_i = std::get<0>(args);
          vb.set_value(val_i);
        }
      } break;
      case SVFloat: {
        if (1 == args.index()) {
          std::string d_str = std::to_string(std::get<1>(args));
          vb.set_value(d_str.c_str());
        }
      } break;
      case SVString: {
        if (2 == args.index()) {
          std::string v_str = std::get<2>(args);
          vb.set_value(v_str.c_str());
        }
      } break;
      default: {
        // log_error
        // return 0;
      }
    }
    //一条写命令，只有一个测点
    auto size = oidList_.size();
    auto oid_str = oidList_.front();
    Oid oid(oid_str.c_str());  // default is sysDescr
    if (oid.valid()) {
      vb.set_oid(oid);  // set the Oid portion of the Vb
      pdu += vb;
    }
    pdu.set_type(sNMP_PDU_SET);
  } else {
    // log_error
  }

  pdu.set_error_index(0);
  pdu.set_request_id(req_id++);
  req_id = (req_id > MAX_RID) ? MIN_RID : req_id;

  // if (!pdu.valid()) {
  //   log_error
  //     return SNMP_CLASS_INVALID_PDU;
  // }

  int status = snmpmsg.load(pdu, community, version);
  if (status != SNMP_CLASS_SUCCESS) {
    // log_error
    // return status;
  }

  if (!req_ip_.empty() && !req_port_.empty()) {
    uint32_t dst_ip = inet_addr(req_ip_.c_str());
    int dst_port = std::atoi(req_port_.c_str());
    int msg_len = snmpmsg.len();
    buf.resize(6 + msg_len);
    buf[0] = (dst_ip >> 24) & 0xff;
    buf[1] = (dst_ip >> 16) & 0xff;
    buf[2] = (dst_ip >> 8) & 0xff;
    buf[3] = (dst_ip >> 0) & 0xff;

    buf[4] = (dst_port >> 8) & 0xff;
    buf[5] = (dst_port >> 0) & 0xff;

    uint8_t* msg_data = snmpmsg.data();
    memcpy(&(buf[6]), msg_data, msg_len);
    // for (int i = 0; i < msg_len; i++) {
    //   buf[i + 6] = msg_data[i];
    // }
    buf_len = 6 + msg_len;
  } else {
    int msg_len = snmpmsg.len();
    buf.resize(msg_len);
    uint8_t* msg_data = snmpmsg.data();
    memcpy(&(buf[0]), msg_data, msg_len);
    buf_len = msg_len;
  }

  return buf_len;
}

int SnmpRequestPacket::unpack() { return 0; }

int SnmpRequestPacket::prewrap(){
  if(true == prewrapped){
    return 0;
  }
  //./build/xtest localhost 1.3.6.1.6.3.10.2.1.1.0 -v3 -authSHA -privAES128 -sl3 -uashapassword -upaespwassword -snsnmpuser

  Debug("snmp comm param :{}", comm_);
  int pos = comm_.find("|");
  std::string ps = comm_.substr(pos+1);
  Debug("snmp v3 param :{}", ps);
  std::map<std::string_view, std::string_view> pm = absl::StrSplit(ps, absl::ByAnyChar("|:"));

  for(auto &it:pm){
      Debug("snmp v3 param key:{}  value:{}", it.first, it.second);
  }
  snmp_version version = version3;
  if(0 == pm.count("privPassword")){
    Error("snmp wrap param error: no privPassword");
    return -100;
  }
  if(0 == pm.count("authPassword")){
    Error("snmp wrap param error: no authPassword");
    return -101;
  }
  if(0 == pm.count("secName")){
    Error("snmp wrap param error: no secName");
    return -102;
  }
  if(0 == pm.count("secModel")){
    Error("snmp wrap param error no secModel");
    return -103;
  }
  if(0 == pm.count("secLevel")){
    Error("snmp wrap param error no secLevel");
    return -104;
  }
  // if(0 == pm.count("cName")){
  //   Error("snmp wrap param error no cName");
  //   return -105;
  // }
  // if(0 == pm.count("cEngineID")){
  //   Error("snmp wrap param error no cEngineID");
  //   return -100;
  // }
  if(0 == pm.count("authPROTO")){
    Error("snmp wrap param error no authPROTO");
    return -107;
  }
  if(0 == pm.count("privPROTO")){
    Error("snmp wrap param error no privPROTO");
    return -108;
  }

  privPassword = std::string(pm["privPassword"]).c_str();
  authPassword = std::string(pm["authPassword"]).c_str();
  secName = std::string(pm["secName"]).c_str();
  secModel = std::stoi(std::string(pm["secModel"]));
  secLevel = std::stoi(std::string(pm["secLevel"]));
  if(pm.count("cName") > 0){
    cName = std::string(pm["cName"]).c_str();
  }
  cEngineID = "snmpGet";

  std::string authStr = std::string(pm["authPROTO"]);
  const char* ptr = authStr.c_str();
  if(0 == strcmp(ptr, "MD5")){
    authPROTO = SNMP_AUTHPROTOCOL_HMACMD5;
  }else if(0 == strcmp(ptr, "SHA")){
    authPROTO = SNMP_AUTHPROTOCOL_HMACSHA;
  }else if (strcasecmp(ptr, "HMAC128SHA224") == 0)
    authPROTO = SNMP_AUTHPROTOCOL_HMAC128SHA224;
  else if (strcasecmp(ptr, "HMAC192SHA256") == 0)
    authPROTO = SNMP_AUTHPROTOCOL_HMAC192SHA256;
  else if (strcasecmp(ptr, "HMAC256SHA384") == 0)
    authPROTO = SNMP_AUTHPROTOCOL_HMAC256SHA384;
  else if (strcasecmp(ptr, "HMAC384SHA512") == 0)
    authPROTO = SNMP_AUTHPROTOCOL_HMAC384SHA512;
  else{
    authPROTO = SNMP_AUTHPROTOCOL_NONE;
    Error("snmp unknown authentication:{}", ptr);
  }

  ptr = std::string(pm["privPROTO"]).c_str();
  if (strcasecmp(ptr, "DES") == 0)
    privPROTO = SNMP_PRIVPROTOCOL_DES;
  else if (strcasecmp(ptr, "3DESEDE") == 0)
    privPROTO = SNMP_PRIVPROTOCOL_3DESEDE;
  else if (strcasecmp(ptr, "IDEA") == 0)
    privPROTO = SNMP_PRIVPROTOCOL_IDEA;
  else if (strcasecmp(ptr, "AES128") == 0)
    privPROTO = SNMP_PRIVPROTOCOL_AES128;
  else if (strcasecmp(ptr, "AES192") == 0)
    privPROTO = SNMP_PRIVPROTOCOL_AES192;
  else if (strcasecmp(ptr, "AES256") == 0)
    privPROTO = SNMP_PRIVPROTOCOL_AES256;
  else{
    privPROTO = SNMP_PRIVPROTOCOL_NONE;
    Error("snmp unknown privacy protocol:{}", ptr);
  }

  Debug("snmp wrap target ip:{}  port:{}", req_ip_, req_port_);
  UdpAddress address(req_ip_.c_str());
  address.set_port(std::stoi(req_port_));
  // UTarget utarget(address);
  utarget.set_address(address);
  utarget.set_version(version3);          // set the SNMP version SNMPV1 or V2 or V3
  utarget.set_retry(3);            // set the number of auto retries
  utarget.set_timeout(200);          // set timeout
  utarget.set_security_model(secModel);
  utarget.set_security_name(secName);
  pdu.set_security_level(secLevel);
  pdu.set_context_name (cName);
  pdu.set_context_engine_id(cEngineID);

  target = *(dynamic_cast<SnmpTarget*>(&utarget));

  Vb vb;                                 // construct a Vb object
  if (CommandType::ReadCommand == mode_) {
    for (auto&& oid_str : oidList_) {
      Oid oid(oid_str.c_str());  // default is sysDescr
      if (oid.valid()) {
        vb.set_oid(oid);  // set the Oid portion of the Vb
        pdu += vb;
      } else {
        continue;
      }
    }
    pdu.set_type(sNMP_PDU_GET);
  } else if (CommandType::WriteCommand == mode_) {
    switch (val_type_) {
      case SVInt: {
        if (0 == args.index()) {
          int val_i = std::get<0>(args);
          vb.set_value(val_i);
        }
      } break;
      case SVFloat: {
        if (1 == args.index()) {
          std::string d_str = std::to_string(std::get<1>(args));
          vb.set_value(d_str.c_str());
        }
      } break;
      case SVString: {
        if (2 == args.index()) {
          std::string v_str = std::get<2>(args);
          vb.set_value(v_str.c_str());
        }
      } break;
      default: {
        Error("snmp wrap val_type_ type not supported:{}",val_type_);
        return 110;
      }
    }
    //一条写命令，只有一个测点
    auto size = oidList_.size();
    auto oid_str = oidList_.front();
    Oid oid(oid_str.c_str());  // default is sysDescr
    if (oid.valid()) {
      vb.set_oid(oid);  // set the Oid portion of the Vb
      pdu += vb;
    }
    pdu.set_type(sNMP_PDU_SET);
  } else {
    Error("snmp wrap val_type_ type not supported:{}",mode_);
    return -110;
  }

  prewrapped = true;
  return 0;
}

int SnmpRequestPacket::wrap(){
  int rt = prewrap();
  if(0 != rt){
    return 1;
  }
  const char *filename = "snmpv3_boot_counter";
  unsigned int snmpEngineBoots = 0;
  int status = getBootCounter(filename, cEngineID, snmpEngineBoots);
  if ((status != SNMPv3_OK) && (status < SNMPv3_FILEOPEN_ERROR)){
    Error("snmp wrap Error loading snmpEngineBoots counter sts:{}", status);
    return 1;
  }
  snmpEngineBoots++;
  status = saveBootCounter(filename, cEngineID, snmpEngineBoots);
  if (status != SNMPv3_OK){
    Error("snmp wrap Error saving snmpEngineBoots counter sts:{}", status);
    return 1;
  }
  int construct_status;
  v3_MP = new v3MP(cEngineID, snmpEngineBoots, construct_status);
  if (construct_status != SNMPv3_MP_OK){
    Error("snmp wrap Error initializing v3MP sts:{}", status);
    return 1;
  }

  USM *usm = v3_MP->get_usm();
  usm->add_usm_user(secName,authPROTO, privPROTO, authPassword, privPassword);

 return 0; 
}


int SnmpResponsePacket::pack() { return 0; }
int SnmpResponsePacket::unpack() {
  int size = buf.size();
  if (size > 0) {
    return size;
  }
  return 0;
}