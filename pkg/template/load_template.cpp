#include "load_template.h"



bool LoadManage::setTemplateDir(const string &templateDir, int ttlSec)
{
    if (!file::dirExists(templateDir))
    {
        Errorf("template manage set template dir is not exists path:%s", templateDir.c_str());
        return false;
    }
    templateDir_ = templateDir;
    ttlSec_ = ttlSec;
    Debugf("template manage set template dir path:%s", templateDir_.c_str());
    return true;
}
bool loadManage::listTemplates(std::vector<string> &tpls)
{
    if (!file::dirExists(templateDir_))
    {
        Errorf("template manage set template dir is not exists path:%s", templateDir_.c_str());
        return false;
    }

    file::getChildren(templateDir_, &tpls);
    return true;
}

bool loadManage::removeTemplate(const string &deviceType)
{
    string path = deviceType;
    auto index = path.find(".");
    while (index != string::npos)
    {
        path.replace(index, 1, "_");
        index = path.find(".");
    }
    path = templateDir_ + "/" + path + ".xlsx";
    // TODO: 返回删除状态
    file::deleteFile(path);
    return true;
}

shared_ptr<templateManage> loadManage::loadByName(const string &filename) noexcept
{
    string path = templateDir_ + "/" + filename;
    return loadFile(path);
}

shared_ptr<templateManage> loadManage::loadFile(const string &path) noexcept
{
    Errorf("load manage path:%s", path.c_str());
    xlsxParse parse(path.c_str());
    if (!parse.loadXlsx())
    {
        Errorf("loadFile loadXlsx fail");
        return nullptr;
    }
    try
    {
        baseInfo info;
        if (!parse.parseBaseInfo(info))
        {
            Errorf("loadFile parseBaseInfo fail");
            return nullptr;
        }
        if (info.find("template_name") == info.end())
        {
            Errorf("baseinfo is error, not found template_name");
            return nullptr;
        }
        switch (parse.getBoardType(info.at("template_name")))
        {
        case ModbusBoardType:
        {
            modbusParse m(&parse);
            auto t = m.parse();
            if (t)
            {
                return t;
            }
        }
        case LecsBoardType:
        {
            lecsParse m(&parse);
            auto t = m.parse();
            if (t)
            {
                //cacheManage.addCache(path,t,ttlSec_);
                return t;
            }
        }
        case SnmpBoardType:
        {
            snmpParse m(&parse);
            auto t = m.parse();
            if (t)
            {
                return t;
            }
        }
        case SantakBoradType:
        {
            santakParse m(&parse);
            auto t = m.parse();
            if (t)
            {
                return t;
            }
        }
        case ByteCommBoardType:
        {
            byteParse m(&parse);
            auto t = m.parse();
            if (t)
            {
                return t;
            }
        }
        case Common_Binary_Extend:
        {
            byteExtParse m(&parse);
            auto t = m.parse();
            if (t)
            {
                return t;
            }
        }
        case Common:
        {
            commParse m(&parse);
            auto t = m.parse();
            if (t)
            {
                return t;
            }
        }
        }
    }
    catch (...)
    {
        Errorf("parse borad template path:%s fail", path.c_str());
        return nullptr;
    }
    Errorf("loadManage::loadFile fail");
    return nullptr;
}

bool loadManage::getBaseInfoByBoardType(const string &deviceType, baseInfo &info) noexcept
{
    string path = deviceType;
    auto index = path.find(".");
    while (index != string::npos)
    {
        path.replace(index, 1, "_");
        index = path.find(".");
    }
    path = templateDir_ + "/" + path + ".xlsx";
    Debugf("load manage path:%s", path.c_str());
    return getBaseInfoByPath(path, info);
}

shared_ptr<templateManage> loadManage::load(const string &templateType) noexcept
{
    string path = templateType;
    auto index = path.find(".");
    while (index != string::npos)
    {
        path.replace(index, 1, "_");
        index = path.find(".");
    }
    path = templateDir_ + "/" + path + ".xlsx";
    Debugf("load manage path:%s", path.c_str());
    xlsxParse parse(path.c_str());
    if (!parse.loadXlsx())
    {
        return nullptr;
    }
    try
    {
        baseInfo info;
        if (!parse.parseBaseInfo(info))
        {
            return nullptr;
        }
        switch (parse.getBoardType(info.at("template_name")))
        {
        case ModbusBoardType:
        {
            modbusParse m(&parse);
            auto t = m.parse();
            if (t)
            {
                return t;
            }
        }
        case LecsBoardType:
        {
            lecsParse m(&parse);
            auto t = m.parse();
            if (t)
            {
                return t;
            }
        }
        case SnmpBoardType:
        {
            snmpParse m(&parse);
            auto t = m.parse();
            if (t)
            {
                return t;
            }
        }
        case SantakBoradType:
        {
            santakParse m(&parse);
            auto t = m.parse();
            if (t)
            {
                return t;
            }
        }
        case ByteCommBoardType:
        {
            byteParse m(&parse);
            auto t = m.parse();
            if (t)
            {
                return t;
            }
        }
        case Common_Binary_Extend:
        {
            byteExtParse m(&parse);
            auto t = m.parse();
            if (t)
            {
                return t;
            }
        }
        case Common:
        {
            commParse m(&parse);
            auto t = m.parse();
            if (t)
            {
                return t;
            }
        }
        }
    }
    catch (...)
    {
        Infof("parse borad template path:%s fail", path.c_str());
        return nullptr;
    }
    return nullptr;
}
