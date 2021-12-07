#pragma once

class BoardTemplate
{
public:
    BoardTemplate()
    {
    }
    ~BoardTemplate();
    
    std::unordered_map<std::string, int> readH_;
    std::unordered_map<std::string, int> writeH_;
    std::vector<std::vector<std::string>> readSpot_;
    std::vector<std::vector<std::string>> writeSpot_;
    std::unordered_map<std::string, std::string> baseInfo_;
    std::vector<std::vector<std::string>> command_;
};



class LoadManager
{
public:
    static int Load(const string &board_type， shard_ptr<BoardTemplate> &t);
    
    static void SetTemplateDir(const string &templateDir); //设置驱动点表文件路径

    static int LoadFromExcel(const string &board_type， shard_ptr<BoardTemplate> &t); //根据类型加载

    static int LoadFromDb(const string &board_type， shard_ptr<BoardTemplate> &t);

private:
    static string templateDir_;//要么配置路径， 要么读取系统版本指定路径
};