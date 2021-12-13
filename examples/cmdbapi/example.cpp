#include "pkg/cmdbapi/resource_helper.h"
#include <stdio.h>
#include <unistd.h>

int main(int argc, char *argv[]) {
	//构造ResourceHelper参数，以cmjson为例，指定文件路径即可
	std::unordered_map<std::string, std::string> params;
	params["mode"] = "json";
	params["path"] = "resources.json";

	//初始化ResourceHelper，获取CMDB接口
	bool ret = xbrother::resource::ResourceHelper::getHelper().Init(params);
	if (ret) {
		printf("ResourceHelper Init Success\n\n");
	} else {
		printf("ResourceHelper Init Failed\n\n");
		return -1;
	}
	std::shared_ptr<xbrother::resource::IResource> cmdbclient = xbrother::resource::ResourceHelper::getHelper().getResource();

	//根据测点ID获取设备配置信息
	std::shared_ptr<xbrother::resource::IBoardItem> bi = cmdbclient->QueryBoardByResourceID("0_110");
	printf("QueryBoardByResourceID return:\n");
	printf("resourceID=%s name=%s boardType=%s protocol=%s isCollect=%d limitInterval=%s transfer=%s\n",
			bi->GetResourceID().c_str(), bi->GetName().c_str(), bi->GetBoardType().c_str(), bi->GetProtocol().c_str(),
			bi->GetIsCollect(), bi->GetLimitInterval().c_str(), bi->GetTransfer().c_str());
	printf("\n");

	//获取所有设备配置信息
	std::shared_ptr<xbrother::resource::IBoardItems> bis;
	cmdbclient->GetAllBoards(bis);
	std::vector<std::shared_ptr<xbrother::resource::IBoardItem>> items;
	bis->GetBoardItems(items);
	printf("GetAllBoards return:\n");
	for (auto bi = items.begin(); bi != items.end(); bi++) {
		printf("resourceID=%s name=%s boardType=%s protocol=%s isCollect=%d limitInterval=%s transfer=%s\n",
				(*bi)->GetResourceID().c_str(), (*bi)->GetName().c_str(), (*bi)->GetBoardType().c_str(), (*bi)->GetProtocol().c_str(),
				(*bi)->GetIsCollect(), (*bi)->GetLimitInterval().c_str(), (*bi)->GetTransfer().c_str());
	}
	printf("\n");

	while (true) {
		usleep(5000);
	}

	return 0;
}

