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
            if (index < property.size())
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

    string valueType = "int";
    getValue(label::Label_DataType, valueType);
    if (valueType == "int")
    {
        spot->value_type = XbrotherValueType::VInt;
    }
    else if (valueType == "float")
    {
        spot->value_type = XbrotherValueType::VFloat;
    }
    else
    {
        spot->value_type = XbrotherValueType::VString;
    }

    spot->isDisplay = true;
    string isDisplay = "";
    getValue(label::Label_IsShow, isDisplay);
    if (isDisplay != "")
    {
        spot->isDisplay = atoi(isDisplay.c_str());
    }

    return 0;
}
