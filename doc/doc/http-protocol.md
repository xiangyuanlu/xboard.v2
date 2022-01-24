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
  "error_code" : "00",
  "error_msg" : "success"
}



##### **调试链接**

###### 获取设备信息

Req：http://192.168.2.233/api/v3/xboard/device/info?resource_id=0_2

Rsp：

{"resource_id":"0_2","name":"共济温湿度TH03","board_type":"2.5.14.1.1.1.2","protocol":"protocol=modbusRTU;addr=1","is_collect":1,"limit_interval":1000,"status_rule":"status_rule=1;param=5","transfer":"transfer=ComTransfer;com=/dev/ttyS10;baudrate=9600;parity=None;databits=8;stopbits=1;flow_control=None;timeout=1000"}



###### 调试

Req：http://192.168.2.233/api/v3/project/device/debug?resource_id=0_2&debug_id=1642730932

Rsp：

{
  "data" : {
    "commands" : [  ],
    "debug_id" : "1642730932",
    "resource_id" : "0_2",
    "version" : "2.0"
  },
  "error_code" : "00",
  "error_msg" : "success"
}

![1642731340563](C:\Users\ganyong\AppData\Roaming\Typora\typora-user-images\1642731340563.png)



#### AdvancedRPC接口

##### **数据抓包**

###### 获取命令测点信息

Req：http://192.168.2.233/api/v3/project/device/task/command?resource_id=0_2

Rsp：

{
  "data" : {
    "commands" : [ {
  "desc" : "读命令0",
  "id" : 0,
  "spots" : [ "温度", "湿度" ]
} ]
  },
  "error_code" : "00",
  "error_msg" : "success"
}





###### 获取设备任务

Req：http://192.168.2.233/api/v3/project/device/task?resource_id=0_2

Rsp：

无任务：

{
  "error_code" : "99",
  "error_msg" : "unknown error"
}



有任务：

{
  "data" : {
    "commands" : "0",
    "duration" : 1,
    "ip" : "192.168.2.33",
    "port" : 9999,
    "resource_id" : "0_2",
    "status" : 1
  },
  "error_code" : "00",
  "error_msg" : "success"
}



###### 开始抓包

Req：http://192.168.2.233/api/v3/project/device/task

 {"resource_id":"0_2","ip":"192.168.2.33","port":"9999","duration":"1","commands":"0","status":1}:  

Rsp：

{
  "data" : {
  },
  "error_code" : "00",
  "error_msg" : "success"
}



###### 停止抓包

Req：http://192.168.2.233/api/v3/project/device/task

 {"resource_id":"0_2","ip":"192.168.2.33","port":"9999","duration":"1","commands":"0","status":0}:  

Rsp：

{
  "data" : {
  },
  "error_code" : "00",
  "error_msg" : "success"
}



##### 点表调试

###### 获取驱动信息

Req：http://192.168.2.233/api/v3/driver/info?device_type=2.4.18.952.1.3.1

Rsp：

{"error_code":"00","error_msg":"Succeed","data":{"device_type":"2.4.18.952.1.3.1","name":"新宏博电量仪AM4H1-C","desc":"基础设施/供电配电/电量仪/新宏博/新宏博/XHB-DTZD/AM4H1-C","limit_interval":1000,"protocol":"modbusRTU","transfer":["ComTransfer","TcpTransfer"]}}



###### 获取串口列表

Req：http://192.168.2.233/api/v2/system/comlist

Rsp：

{"data":{"/dev/ttyS1":"COM1","/dev/ttyS2":"COM2","/dev/ttyS3":"COM3","/dev/ttyS4":"COM4","/dev/ttyS5":"COM5","/dev/ttyS6":"COM6","/dev/ttyS7":"COM7","/dev/ttyS8":"COM8","/dev/ttyS9":"COM9","/dev/ttyS10":"COM10","/dev/ttyS11":"COM11","/dev/ttyS12":"COM12","/dev/ttyS13":"COM13","/dev/ttyS14":"COM14","/dev/ttyS15":"COM15","/dev/ttyS16":"COM16"},"error_code":"00","error_msg":"success"}



###### 参数设置

Req：http://192.168.2.233/api/v2/driver/setting

{
  "board_type": "2.4.18.952.1.3.1",
  "transfer": "transfer=ComTransfer;com=COM7;baudrate=9600;parity=None;databits=8;stopbits=1;flow_control=None;timeout=1000",
  "protocol": "protocol=modbusRTU;addr=1",
  "limit_interval": 1000
}



Rsp：

{
  "data" : {
    "board_type" : "2.4.18.952.1.3.1",
    "commands" : [ {
  "desc" : "读命令0",
  "id" : 0,
  "spots" : [ "电压互感器变比", "第一路电流互感器变比", "第二路电流互感器变比", "第三路电流互感器变比", "第四路电流互感器变比" ]
}, {
  "desc" : "读命令1",
  "id" : 1,
  "spots" : [ "电表工作状态", "当前时间 MM", "当前时间 YY", "当前时间 DD", "当前时间 hh", "当前时间 mm", "当前时间 ss", "频率", "A 相电压", "B 相电压", "C 相电压", "第一路 A 相电流", "第一路 B 相电流", "第一路 C 相电流", "第一路总视在功率", "第一路 A 相视在功率", "第一路 B 相视在功率", "第一路 C 相视在功率", "第一路总有功功率", "第一路 A 相有功功率", "第一路 B 相有功功率", "第一路 C 相有功功率", "第一路总无功功率", "第一路 A 相无功功率", "第一路 B 相无功功率", "第一路 C 相无功功率", "第一路组合有功总电能", "第一路正向有功总电能", "第一路反向有功总电能", "第一路组合无功 1 总电能", "第一路组合无功 2 总电能", "第一路总功率因素", "第一路 A 相功率因素", "第一路 B 相功率因素", "第一路 C 相功率因素", "第二路 A 相电流", "第二路 B 相电流", "第二路 C 相电流", "第二路总视在功率", "第二路 A 相视在功率", "第二路 B 相视在功率", "第二路 C 相视在功率", "第二路总有功功率", "第二路 A 相有功功率", "第二路 B 相有功功率", "第二路 C 相有功功率", "第二路总无功功率", "第二路 A 相无功功率", "第二路 B 相无功功率", "第二路 C 相无功功率", "第二路组合有功总电能", "第二路正向有功总电能", "第二路反向有功总电能", "第二路组合无功 1 总电能", "第二路组合无功 2 总电能", "第二路总功率因素", "第二路 A 相功率因素", "第二路 B 相功率因素", "第二路 C 相功率因素", "第三路 A 相电流", "第三路 B 相电流", "第三路 C 相电流", "第三路总视在功率", "第三路 A 相视在功率", "第三路 B 相视在功率", "第三路 C 相视在功率", "第三路总有功功率", "第三路 A 相有功功率", "第三路 B 相有功功率", "第三路 C 相有功功率", "第三路总无功功率", "第三路 A 相无功功率", "第三路 B 相无功功率", "第三路 C 相无功功率", "第三路组合有功总电能", "第三路正向有功总电能", "第三路反向有功总电能", "第三路组合无功 1 总电能", "第三路组合无功 2 总电能", "第三路总功率因素", "第三路 A 相功率因素", "第三路 B 相功率因素", "第三路 C 相功率因素", "第四路 A 相电流", "第四路 B 相电流", "第四路 C 相电流", "第四路总视在功率", "第四路 A 相视在功率" ]
}, {
  "desc" : "读命令2",
  "id" : 2,
  "spots" : [ "第四路 B 相视在功率", "第四路 C 相视在功率", "第四路总有功功率", "第四路 A 相有功功率", "第四路 B 相有功功率", "第四路 C 相有功功率", "第四路总无功功率", "第四路 A 相无功功率", "第四路 B 相无功功率", "第四路 C 相无功功率", "第四路组合有功总电能", "第四路正向有功总电能", "第四路反向有功总电能", "第四路组合无功 1 总电能", "第四路组合无功 2 总电能", "第四路总功率因素", "第四路 A 相功率因素", "第四路 B 相功率因素", "第四路 C 相功率因素", "AB 线电压", "BC 线电压", "CA 线电压", "油机组合有功总电能", "油机正向有功总电能", "油机反向有功总电能", "油机组合无功 1 总电能", "油机组合无功2 总电能" ]
}, {
  "desc" : "读命令3",
  "id" : 3,
  "spots" : [ "第四路电流相序出错", "第三路电流相序出错", "第二路电流相序出错", "第一路电流相序出错", "第四路电压相序出错", "第三路电压相序出错", "第二路电压相序出错", "第一路电压相序出错", "瞬时数据存储区异常", "冻结数据存储区异常", "参数存储区异常", "第四路电参量计量异常", "第三路电参量计量异常", "第二路电参量计量异常", "第一路电参量计量异常", "保留", "A 相失压", "保留", "保留", "C 相失流", "B 相失流", "A 相失流", "C 相失压", "B 相失压", "保留", "保留", "保留", "保留", "电表电能溢出", "电表配置恢复出错", "电表校正失败", "电池电压不足" ]
}, {
  "desc" : "读命令4",
  "id" : 4,
  "spots" : [ "第一路A 相组合有功总电能", "第一路A 相正向有功总电能", "第一路A 相反向有功总电能", "第一路A 相组合无功 1 总电能", "第一路A 相组合无功 2 总电能", "第一路B 相组合有功总电能", "第一路B 相正向有功总电能", "第一路B 相反向有功总电能", "第一路B 相组合无功 1 总电能", "第一路B 相组合无功 2 总电能", "第一路C 相组合有功总电能", "第一路C 相正向有功总电能", "第一路C 相反向有功总电能", "第一路C 相组合无功 1 总电能", "第一路C 相组合无功 2 总电能", "第二路A 相组合有功总电能", "第二路A 相正向有功总电能", "第二路A 相反向有功总电能", "第二路A 相组合无功 1 总电能", "第二路A 相组合无功 2 总电能", "第二路B 相组合有功总电能", "第二路B 相正向有功总电能", "第二路B 相反向有功总电能", "第二路B 相组合无功 1 总电能", "第二路B 相组合无功 2 总电能", "第二路C 相组合有功总电能", "第二路C 相正向有功总电能", "第二路C 相反向有功总电能", "第二路C 相组合无功 1 总电能", "第二路C 相组合无功 2 总电能", "第三路A 相组合有功总电能", "第三路A 相正向有功总电能", "第三路A 相反向有功总电能", "第三路A 相组合无功 1 总电能", "第三路A 相组合无功 2 总电能", "第三路B 相组合有功总电能", "第三路B 相正向有功总电能", "第三路B 相反向有功总电能", "第三路B 相组合无功 1 总电能", "第三路B 相组合无功 2 总电能", "第三路C 相组合有功总电能", "第三路C 相正向有功总电能", "第三路C 相反向有功总电能", "第三路C 相组合无功 1 总电能", "第三路C 相组合无功 2 总电能", "第四路A 相组合有功总电能", "第四路A 相正向有功总电能", "第四路A 相反向有功总电能", "第四路A 相组合无功 1 总电能", "第四路A 相组合无功 2 总电能" ]
}, {
  "desc" : "读命令5",
  "id" : 5,
  "spots" : [ "第四路B 相组合有功总电能", "第四路B 相正向有功总电能", "第四路B 相反向有功总电能", "第四路B 相组合无功 1 总电能", "第四路B 相组合无功 2 总电能", "第四路C 相组合有功总电能", "第四路C 相正向有功总电能", "第四路C 相反向有功总电能", "第四路C 相组合无功 1 总电能", "第四路C 相组合无功 2 总电能" ]
} ],
    "debug_id" : "d_14"
  },
  "error_code" : "00",
  "error_msg" : "success"
}



###### 开始调试

Req：http://192.168.2.233/api/v2/driver/debug

{
  "debug_id": "d_15",
  "commands": "1",
  "status": 1
}

Rsp：

{
  "data" : {
  },
  "error_code" : "00",
  "error_msg" : "success"
}



Req：http://192.168.2.233/api/v2/driver/debug?debug_id=d_15

Rsp：

{
  "data" : {
    "debug_id" : "d_15",
    "debug_info" : [  ],
    "end" : false
  },
  "error_code" : "00",
  "error_msg" : "success"
}



Req：http://192.168.2.233/api/v2/driver/debug?debug_id=d_15

Rsp：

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
  "error_code" : "00",
  "error_msg" : "success"
}

。。。。。。

Req：http://192.168.2.233/api/v2/driver/debug?debug_id=d_15

Rsp：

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
  "error_code" : "00",
  "error_msg" : "success"
}



###### 停止调试

Req：http://192.168.2.233/api/v2/driver/debug

{
  "debug_id": "d_15",
  "commands": "1",
  "status": 0
}

Rsp：

{
  "data" : {
  },
  "error_code" : "00",
  "error_msg" : "success"
}