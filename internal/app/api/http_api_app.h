#pragma once

#include "internal/app/app.h"
#include "internal/appmgr/appmgr.h"
#include "third_party/handy/handy/handy.h"

namespace xbrother {
	namespace xboard {

		class HttpApiApp: public IApp {
			public:
				HttpApiApp();

				~HttpApiApp() override;

				bool Init(IAppContext * context) override;

				bool Start() override;

				bool Stop() override;

				std::string GetName() override;

				std::string GetVersion() override;

			public:
				void get(const handy::HttpConnPtr &conn);

				void post(const handy::HttpConnPtr &conn);

				void del(const handy::HttpConnPtr &conn);

			private:
				IAppContext * context_;
				std::shared_ptr<handy::HttpServer> server_;

				void sendOK(const handy::HttpConnPtr &conn, const std::string &resp_data);

				void sendERROR(const handy::HttpConnPtr &conn, int ret, const std::string &err_msg);
		};
	} //xboard
} //xbrother

