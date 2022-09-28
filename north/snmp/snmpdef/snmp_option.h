#include <string>

struct ISnmpOption {
  int port;
};

struct SnmpOptionV12 : public ISnmpOption {
  SnmpOptionV12() {
    port = 161;
    readCommunityKey = "public";
    writeCommunityKey = "public";
  }
  SnmpOptionV12(int p, const char* r, const char* w)
      : readCommunityKey(r), writeCommunityKey(w) {
    port = p;
  }
  const char* readCommunityKey;
  const char* writeCommunityKey;
};
