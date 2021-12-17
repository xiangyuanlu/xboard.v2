#include "spot_build.h"

#include <tuple>

using namespace std;
using namespace xbrother;

int SpotBuilderHelper::BuildSpot(std::vector<std::string> &property, std::unordered_map<std::string, int> &readH,
                                 std::shared_ptr<Spot> spot)
{

    auto getValue = [&](const string &labelName, string &value)
    {
        try
        {
            auto index = readH.at(labelName);
            if (index <= property.size())
            {
                value = property[index];
                return true;
            }
            return false;
        }
        catch (std::out_of_range)
        {
            return false;
        }
    };

    string idStr = "";
    auto result = getValue(label::Label_ID, idStr);
    spot->id = atoi(idStr.c_str()); //  测点序号

    getValue(label::Label_StandardID, spot->resource_id);
    getValue(label::Label_SPointName, spot->name);

    int spotType = atoi(spot->resource_id.substr(0, 1).c_str());
    switch (spotType)
    {
    case 1:
        spot->spot_type = XbrotherSpotType::SAnalog;
        break;
    case 2:
        spot->spot_type = XbrotherSpotType::SDigit;
        break;
    case 3:
        spot->spot_type = XbrotherSpotType::SControl;
        break;
    case 4:
        spot->spot_type = XbrotherSpotType::SAlarm;
        break;
    case 5:
        spot->spot_type = XbrotherSpotType::SConfig;
        break;

    default:
        spot->spot_type = XbrotherSpotType::SAnalog;
        break;
    }

    string isShow = "";
    getValue(label::Label_IsShow, isShow);
    spot->isDisplay = atoi(isShow.c_str());

    string parseFunc = "";
    getValue(label::Label_ParseFunc, parseFunc);

    string transform = "";
    getValue(label::Label_Transform, transform);
    double d = atof(transform.c_str());

    string transformFunc = "";
    getValue(label::Label_TransformFunc, transformFunc);

    spot->spot_parser_ = std::make_shared<BinarySpotParser>(parseFunc, transformFunc, d);
    return 0;
}
