#include "universe_agent.h"

#include "universe_command_executor.h"
#include "util/util.h"

UniverseAgent::UniverseAgent(BoardInfo &info)
    : AbstractAgent(info.transfer_param) {
  std::string luaFile =
      "/home/xbrother/app/xtemplate/protocol/" + info.protocol;
  if (access(luaFile.c_str(), F_OK) != 0) {
    luaFile =
        "/opt/data/glusterfsdata/mount/xtemplate.v2/protocol/" + info.protocol;
  }
  if (access(luaFile.c_str(), F_OK) != 0) {
    luaFile = "/home/xbrother/projects/au02/X86_DEBUG/xtemplate/protocol/" +
              info.protocol;
  }
  executor_ = std::make_shared<UniverseCommandExecutor>(luaFile);
}

UniverseAgent::~UniverseAgent() {}
