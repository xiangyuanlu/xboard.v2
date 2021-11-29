//
// Created by chenjiachuan on 2019/6/6.
//

#ifndef XBOARD2_STRINGS_H
#define XBOARD2_STRINGS_H

#include <string>
#include <vector>
#include "Poco/NumberParser.h"
#include "Poco/NumericString.h"

namespace xbrother{
    namespace util{
       std::vector<std::string> Split(const std::string &splitChar,const std::string &splitValue);

        template <typename  T>
        T HStoi(const std::string& param);

        template <>
        inline uint8_t HStoi<uint8_t >(const std::string& param){
            uint32_t  value;
            if(Poco::NumberParser::tryParseHex(param,value)){
                return (uint8_t)value;
            }
            return 0;
        }

        template <>
        inline uint16_t HStoi<uint16_t >(const std::string& param){
            uint32_t  value;
            if(Poco::NumberParser::tryParseHex(param,value)){
                return (uint16_t)value;
            }
            return 0;
        }
        template <>
        inline uint32_t HStoi<uint32_t >(const std::string& param){
            uint32_t value;
            if(Poco::NumberParser::tryParseHex(param,value)){
                return value;
            }
            return 0;
        }

        template <>
        inline uint64_t HStoi<uint64_t >(const std::string& param){
            uint64_t value;
            if(Poco::NumberParser::tryParseHex64(param,value)){
                return value;
            }
            return 0;
        }

        template <>
        inline int8_t HStoi<int8_t >(const std::string& param){
            int32_t  value;
            if(Poco::strToInt(param.c_str(),value,Poco::NumberParser::NUM_BASE_HEX)){
                return (int8_t)value;
            }
            return 0;
        }

        template <>
        inline int16_t HStoi<int16_t >(const std::string& param){
            int32_t  value;
            if(Poco::strToInt(param.c_str(),value,Poco::NumberParser::NUM_BASE_HEX)){
                return (int16_t)value;
            }
            return 0;
        }

        template <>
        inline int32_t HStoi<int32_t >(const std::string& param){
            int32_t  value;
            if(Poco::strToInt(param.c_str(),value,Poco::NumberParser::NUM_BASE_HEX)){
                return value;
            }
            return 0;
        }

        template <>
        inline int64_t HStoi<int64_t >(const std::string& param){
            int64_t value;
            if(Poco::strToInt(param.c_str(),value,Poco::NumberParser::NUM_BASE_HEX)){
                return value;
            }
            return 0;
        }

        template <>
        inline float HStoi<float >(const std::string& param){
            float value;
            if(Poco::strToInt(param.c_str(),value,Poco::NumberParser::NUM_BASE_HEX)){
                return value;
            }
            return 0;
        }

        template <>
        inline double HStoi<double >(const std::string& param){
            double value;
            if(Poco::strToInt(param.c_str(),value,Poco::NumberParser::NUM_BASE_HEX)){
                return value;
            }
            return 0;
        }

       template <typename  T>
       T Stoi(const std::string& param);

        template <>
        inline uint8_t Stoi<uint8_t >(const std::string& param){
            uint32_t  value;
            if(Poco::NumberParser::tryParseUnsigned(param,value)){
                return (uint8_t)value;
            }
            return 0;
        }

        template <>
        inline uint16_t Stoi<uint16_t >(const std::string& param){
            uint32_t  value;
            if(Poco::NumberParser::tryParseUnsigned(param,value)){
                return (uint16_t)value;
            }
            return 0;
        }
        template <>
        inline uint32_t Stoi<uint32_t >(const std::string& param){
            uint32_t value;
            if(Poco::NumberParser::tryParseUnsigned(param,value)){
                return value;
            }
            return 0;
        }

        template <>
        inline uint64_t Stoi<uint64_t >(const std::string& param){
            uint64_t value;
            if(Poco::NumberParser::tryParseUnsigned64(param,value)){
                return value;
            }
            return 0;
        }

        template <>
        inline int8_t Stoi<int8_t >(const std::string& param){
            int32_t  value;
            if(Poco::NumberParser::tryParse(param,value)){
                return (int8_t)value;
            }
            return 0;
        }

        template <>
        inline int16_t Stoi<int16_t >(const std::string& param){
            int32_t  value;
            if(Poco::NumberParser::tryParse(param,value)){
                return (int16_t)value;
            }
            return 0;
        }

        template <>
        inline int32_t Stoi<int32_t >(const std::string& param){
            int32_t  value;
            if(Poco::NumberParser::tryParse(param,value)){
                return value;
            }
            return 0;
        }

        template <>
        inline int64_t Stoi<int64_t >(const std::string& param){
            int64_t value;
            if(Poco::NumberParser::tryParse64(param,value)){
                return value;
            }
            return 0;
        }

        template <>
        inline float Stoi<float >(const std::string& param){
            float value;
            if(Poco::strToFloat(param,value)){
                return value;
            }
            return 0;
        }

        template <>
        inline double Stoi<double >(const std::string& param){
            double value;
            if(Poco::NumberParser::tryParseFloat(param,value)){
                return value;
            }
            return 0;
        }
    }
}
#endif //XBOARD2_STRINGS_H
