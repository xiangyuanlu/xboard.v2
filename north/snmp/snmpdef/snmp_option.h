#pragma once
#include "snmp_pp/snmp_pp.h"
struct ISnmpOption {
  int port;                       //监听端口号
  Snmp_pp::snmp_version version;  // snmp版本
};

struct SnmpOptionV12 : public ISnmpOption {
  SnmpOptionV12() {
    port = 161;
    version = Snmp_pp::version2c;
    readCommunityKey = "public";
    writeCommunityKey = "public";
  }
  SnmpOptionV12(int p, Snmp_pp::snmp_version _version, const char* r,
                const char* w)
      : readCommunityKey(r), writeCommunityKey(w) {
    port = p;
    version = _version;
  }
  SnmpOptionV12(int p, char _version, const char* r, const char* w)
      : readCommunityKey(r), writeCommunityKey(w) {
    port = p;
    switch (_version) {
      case '1':
        version = Snmp_pp::version1;
        break;
      case '3':
        version = Snmp_pp::version3;
        break;
      default:
        version = Snmp_pp::version2c;
        break;
    }
  }
  Snmp_pp::OctetStr readCommunityKey;
  Snmp_pp::OctetStr writeCommunityKey;
};
