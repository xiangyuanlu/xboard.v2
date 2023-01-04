#pragma once
#include "snmp_pp/snmp_pp.h"

struct SnmpOption {
  SnmpOption() {
    port = -1;
    version = Snmp_pp::version2c;
    readCommunityKey = "public";
    writeCommunityKey = "private";
  }
  SnmpOption(int p, Snmp_pp::snmp_version _version, const char* r,
             const char* w)
      : readCommunityKey(r), writeCommunityKey(w) {
    port = p;
    version = _version;
  }
  SnmpOption(int p, char _version, const char* r, const char* w)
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
  int port;                       //监听端口号
  Snmp_pp::snmp_version version;  // snmp版本
  Snmp_pp::OctetStr readCommunityKey;
  Snmp_pp::OctetStr writeCommunityKey;
};
