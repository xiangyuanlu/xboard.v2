//
// Created by zhangyongchang on 2020/3/6.
//

#ifndef XBOARD_HTTP_API_APP_H
#define XBOARD_HTTP_API_APP_H

#include "lib/types/app.h"
#include "lib/http_server/http_server_handy.h"

namespace xbrother {
	namespace xboard {
		class HttpApiApp:public IApp {
			public:
				HttpApiApp();

				~HttpApiApp() override;

				bool Init(const std::shared_ptr<IAppContext> &context) override;

				bool Start() override;

				bool Stop() override;

				std::string GetName() override;

				std::string GetVersion() override;

				void get(const handy::HttpConnPtr &conn);

				void post(const handy::HttpConnPtr &conn);

				void del(const handy::HttpConnPtr &conn);

			private:
				std::shared_ptr<IAppContext> context_;
				std::shared_ptr<httpHandyServer> server_;

				void sendOK(const handy::HttpConnPtr &conn, const Poco::JSON::Object &resp_data);

				void sendERROR(const handy::HttpConnPtr &conn, int ret, const std::string &err_msg);
		};
	} //xboard
} //xbrother


#endif //XBOARD_HTTP_API_APP_H
