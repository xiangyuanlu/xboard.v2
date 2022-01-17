
#include "codecmanager.h"
#include "codec.h"
#include <iostream>
std::unordered_map<std::string, EncodeFunc> EncodeFuncMap;
std::unordered_map<std::string, DecodeFunc> DecodeFuncMap;

extern struct MapInitializer MapInitl_;

EncodeFunc GetEncode(const std::string &name)
{
    try
    {
        return EncodeFuncMap.at(name);
    }
    catch (const std::exception &e)
    {
        std::cerr << e.what() << '\n';
    }
    return nullptr;
}

DecodeFunc GetDecode(const std::string &name)
{
    try
    {
        return DecodeFuncMap.at(name);
    }
    catch (const std::exception &e)
    {
        std::cerr << e.what() << '\n';
    }
    return nullptr;
}