#include "load_template.h"
#include "../../third_party/OpenXLSX-0.2.0/library/OpenXLSX.hpp"
#include "label.h"
#include <unistd.h>
using namespace std;
using namespace xbrother;

string LoadManager::templateDir_ = "";

int LoadManager::Load(const std::string &board_type, bool is_template_board, std::shared_ptr<BoardTemplate> &board_template)
{
    if (is_template_board)
    {
        return LoadFromExcel(board_type, board_template);
    }
    else
    {
        return LoadFromDb(board_type, board_template);
    }
}

void LoadManager::SetTemplateDir(const std::string &template_dir)
{
    templateDir_ = template_dir;
}

int LoadManager::LoadFromExcel(const std::string &board_type, std::shared_ptr<BoardTemplate> &board_template)
{
    string filePath = "";
    if (templateDir_ == "")
    {
        // templateDir_ = "/xbrother/app/xtemplate/drivers/";
        templateDir_ = "/home/xbrother/Development/testDD/";
        filePath = templateDir_ + board_type + ".xlsx";

        if (access(filePath.c_str(), F_OK) != 0)
        {
            templateDir_ = "/opt/data/glusterfsdata/mount/xtemplate.v2/drivers/";
            filePath = templateDir_ + board_type + ".xlsx";
            if (access(filePath.c_str(), F_OK) != 0)
            {
                templateDir_ = "";
                return -1;
            }
        }
    }
    try
    {
        OpenXLSX::XLDocument doc;
        doc.open(filePath);

        if (doc.workbook().sheetExists(label::Label_SHEET_DEVICE_INFO))
        { // 读取模板表基本信息
            auto sheet = doc.workbook().worksheet(label::Label_SHEET_DEVICE_INFO);
            int row_count = sheet.rowCount();
            for (int r = 1; r < row_count; r++)
            {
                auto cell_key = sheet.cell(r, 2);
                auto cell_value = sheet.cell(r, 3);
                if (cell_key.valueType() == OpenXLSX::XLValueType::Empty)
                {
                    continue;
                }

                if (cell_key.valueType() == OpenXLSX::XLValueType::Empty)
                {
                    board_template->baseInfo_[cell_key.value().asString()] = "";
                }
                else
                {
                    board_template->baseInfo_[cell_key.value().asString()] = cell_value.value().asString();
                }
            }
        }

        if (doc.workbook().sheetExists(label::Label_SHEET_READ_SPOT))
        { // 读取 读测点 信息表
            auto sheet = doc.workbook().worksheet(label::Label_SHEET_READ_SPOT);
            int row_count = sheet.rowCount();
            int col_index = 1;
            while (true)
            { // 读取表头
                auto cell_title = sheet.cell(1, col_index);
                if (cell_title.valueType() == OpenXLSX::XLValueType::Empty)
                {
                    break;
                }
                board_template->readH_[cell_title.value().asString()] = col_index - 1;
                col_index++;
            }

            for (int r = 2; r <= row_count; r++)
            { // 读取每行测点数据
                vector<string> spot_params;
                for (int i = 1; i < board_template->readH_.size(); i++)
                {
                    auto cell_value = sheet.cell(r, i);

                    if (cell_value.valueType() == OpenXLSX::XLValueType::Empty)
                    {
                        spot_params.push_back("");
                    }
                    else
                    {
                        spot_params.push_back(cell_value.value().asString());
                    }
                }
                board_template->readSpot_.push_back(spot_params);
            }
        }

        if (doc.workbook().sheetExists(label::Label_SHEET_WRITE_SPOT))
        { // 读取 写测点 信息表
            auto sheet = doc.workbook().worksheet(label::Label_SHEET_WRITE_SPOT);
            int row_count = sheet.rowCount();
            int col_index = 1;
            while (true)
            { // 读取表头
                auto cell_title = sheet.cell(1, col_index);
                if (cell_title.valueType() == OpenXLSX::XLValueType::Empty)
                {
                    break;
                }
                board_template->writeH_[cell_title.value().asString()] = col_index - 1;
                col_index++;
            }

            for (int r = 2; r <= row_count; r++)
            { // 读取每行测点数据
                vector<string> spot_params;
                for (int i = 1; i < board_template->writeH_.size(); i++)
                {
                    auto cell_value = sheet.cell(r, i);

                    if (cell_value.valueType() == OpenXLSX::XLValueType::Empty)
                    {
                        spot_params.push_back("");
                    }
                    else
                    {
                        spot_params.push_back(cell_value.value().asString());
                    }
                }
                board_template->writeSpot_.push_back(spot_params);
            }
        }

        if (doc.workbook().sheetExists(label::Label_SHEET_COMMAND))
        { // 读取命令表信息
            auto sheet = doc.workbook().worksheet(label::Label_SHEET_COMMAND);
            int row_count = sheet.rowCount();
            int col_index = 1;
            while (true)
            {
                auto cell_title = sheet.cell(1, col_index);
                if (cell_title.valueType() == OpenXLSX::XLValueType::Empty)
                {
                    break;
                }
                col_index++;
            }

            for (int r = 2; r < col_index; r++)
            {
                vector<string> cmd_params;
                for (int i = 1; i < board_template->writeH_.size(); i++)
                {
                    auto cell_value = sheet.cell(r, i);

                    if (cell_value.valueType() == OpenXLSX::XLValueType::Empty)
                    {
                        cmd_params.push_back("");
                    }
                    else
                    {
                        cmd_params.push_back(cell_value.value().asString());
                    }
                }
                board_template->command_.push_back(cmd_params);
            }
        }

        if (doc.workbook().sheetExists(label::Label_SHEET_GROUP))
        {
        }

        doc.close();
        return 0;
    }
    catch (const std::exception ex)
    {
    }
    return 0;
}

int LoadManager::LoadFromDb(const std::string &board_type, std::shared_ptr<BoardTemplate> &t)
{
    return 0;
}

string BoardTemplate::GetReadSpotPropertyValue(int spot_index, const string &name)
{
    try
    {
        auto index = readH_.at(name);
        if (index < readSpot_[spot_index].size())
        {
            return readSpot_[spot_index][index];
        }
        return "";
    }
    catch (std::out_of_range)
    {
        return "";
    }
}

string BoardTemplate::GetWriteSpotPropertyValue(int spot_index, const string &name)
{
    try
    {
        auto index = writeH_.at(name);
        if (index < writeSpot_[spot_index].size())
        {
            return writeSpot_[spot_index][index];
        }
        return "";
    }
    catch (std::out_of_range)
    {
        return "";
    }
}