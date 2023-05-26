#pragma once

#include <mutex>
#include <string>
#include <vector>

//服务配置(页面参数
struct SoapServerOption {
  std::string address;                 // URL路径
  std::string port;                    //端口
  std::vector<std::string> whiteList;  //白名单
  std::string inputTemplate;           //请求/输入报文模板
  std::string outputTemplate;          //回复/输出报文模板
  std::mutex mtx;
  SoapServerOption() : address("/services/SUService"), port("8080"), whiteList({"0.0.0.0"}) {}
};