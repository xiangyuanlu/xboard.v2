#### 外部接口

##### **测试链接**

Req：http://192.168.2.233/api/v3/project/device/test?resource_id=0_20

Rsp：

{
  "data" : [ {
  "err_code" : 0,
  "err_msg" : "正常",
  "operate" : "打开端口"
}, {
  "err_code" : 303,
  "err_msg" : "操作失败",
  "operate" : "收发命令"
} ],
  "error_code" :0,
  "error_msg" : "success"
}

int TestConnection(const std::string &board_id, std::vector<int> &error_codes);



#### 统一AdvancedRPC接口

##### 公共

###### 获取命令测点信息

url：board/commands

params: {}

result：

{
  "data" : {
    "commands" : [ {
  "desc" : "读命令0",
  "id" : 0,
  "spots" : [ "温度", "湿度" ]
} ]
  },
  "error_code" : 0,
  "error_msg" : "success"
}



##### **数据抓包**

###### 获取抓包任务

url：capture/status

params: {}

result：

{
  "data" : {
    "commands" : 0,
    "duration" : 1,
    "ip" : "192.168.2.33",
    "port" : 9999,
    "resource_id" : "0_2",
    "status" : 1
  },
  "error_code" : 0,
  "error_msg" : "success"
}



###### 开始抓包

url：capture/start

params1: //远程抓包

 {

​	"type":0,       //0:远程抓包, 1:本地抓包

​	"resource_id":"0_2",

​	"ip":"192.168.2.33",

​	"port":"9999",

​	"duration":"1",

​	"commands":"0",

}:  

params2: //本地抓包

{

"type":1,       //0:远程抓包, 1:本地抓包

  "resource_id": "0_108",
  "file_size": 10,
  "commands": "0",
}

result：

{
  "data" : {
  },
  "error_code" : 0,
  "error_msg" : "success"
}



###### 停止抓包

url：capture/stop

params:

{"resource_id":"0_2"}

result：

{
  "data" : {
  },
  "error_code" :0,
  "error_msg" : "success"
}



##### 调试

###### 开始调试

url：debug/start

params:

{
  "debug_id": "d_15",
  "commands": 1,
}

result：

{
  "data" : {

​	"debug_id": "d_15",

  },
  "error_code" : 0,
  "error_msg" : "success"
}



###### 获取调试信息

url：debug/info

params:

{
  "debug_id": "d_15",
}

result：

{
  "data" : {
    "debug_id" : "d_15",
    "debug_info" : [  ],
    "end" : false
  },
  "error_code" : 0,
  "error_msg" : "success"
}



url：debug/info

params:

{
  "debug_id": "d_15",
}

result：

{
  "data" : {
    "debug_id" : "d_15",
    "debug_info" : [ {
  "content" : [ "2022-01-21 10:38:24 send: 01 03 00 06 00 05 65 C8 " ],
  "error_msg" : "301  transfer send error",
  "has_error" : true,
  "is_tip" : false
} ],
    "end" : false
  },
  "error_code" : 0,
  "error_msg" : "success"
}

。。。。。。

url：debug/info

params:

{
  "debug_id": "d_15",
}

result：

{
  "data" : {
    "debug_id" : "d_15",
    "debug_info" : [ {
  "content" : [ "2022-01-21 10:38:31 send: 01 03 10 00 00 64 40 E1 " ],
  "error_msg" : "301  transfer send error",
  "has_error" : true,
  "is_tip" : false
} ],
    "end" : true
  },
  "error_code" :0,
  "error_msg" : "success"
}



###### 停止调试

url：debug/stop

params:

{
  "debug_id": "d_15",
}

result：

{
  "data" : {
  },
  "error_code" : 0,
  "error_msg" : "success"
}