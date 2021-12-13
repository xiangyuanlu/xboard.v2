#pragma once

#include <string>
#include <unordered_map>
#include <mutex>
#include <memory>

#include "north.h"
#include "internal/app/app.h"
#include "internal/appmgr/appmgr.h"

namespace xbrother {
namespace xboard {

typedef INorth *(*NORTH_CREATE_FUNC)();

typedef std::string (*NORTH_VER_FUNC)();

const char *NORTH_APP_NAME = "north";

class NorthApp : public IApp, public xbrother::publisher::IPublisher, public IUpdateValue {
  public:
    NorthApp();

    ~NorthApp() override;

    bool Init(IAppContext * context);

    bool Start() override;

    bool Stop() override;

    bool PublishData(const xbrother::publisher::IBoardInfo *board,
      const std::vector <std::shared_ptr<xbrother::publisher::ISpotInfo>> &spots) override;

    std::string GetName() override;

    std::string GetVersion() override;

    bool Update(const std::string &resource_id, const std::string &value) override;

  protected:
    bool load_so();

    bool unload_so();

    bool start_app();

    bool stop_app();

    bool read_config();

  private:

    bool flag_;
    void *handle_;
    INorth *north_;
    NORTH_CREATE_FUNC func_handle_;
    IAppContext * context_;
    std::string so_path_;
    std::string config_path_;
    std::mutex lock_;
    std::unordered_map<std::string, std::string> north_params_;
};
} //namespace xboard
} //namespace xbrother

