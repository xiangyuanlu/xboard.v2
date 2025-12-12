XLink
=====



| 序号 | 修改时间  | 修改人 |     主要修改     | 版本 |
| :--: | :-------: | :----: | :--------------: | :--: |
|  1   | 2020-2-28 | 李卓恒 |       初版       | 2.0  |
|  2   | 2020-3-6  |  吴猛  |   补充详细设计   | 2.1  |
|  3   | 2020-3-26 |  吴猛  | 修改动态注册流程 | 2.2  |
|  4   | 2020-3-30 | 李卓恒 | 新增接口调用定义 | 2.3  |
|  5   | 2020-5-12 |  吴猛  | 修改动态注册流程 | 2.4  |



[TOC]



## 引言

### 背景

- 原有北向协议栈高度定制，且由于历史原有存在无法规避的语义缺陷
- 原有北向协议栈直接移植到边缘侧占用资源过高，无法达到边缘侧整体性能要求
- 原有设计与运行时高度耦合，例如嵌入了数据源和资源变更触发器等

### 需求

- 保证基础功能和网络性能

  功能点：

  - [上行] 资源上报
  - [上行] 事件上报

  - [上行] 数据上报
  - [下行] 接口调用（设备控制、重刷请求等）

  网络性能：

  - 3G网络基本稳定运行
  - LoRa、NB-IOT等5G时代物联网网络环境（可通过2G网络测试）
  - 支持可配置的断点续传

- 适用于低性能、低功耗的边缘侧协议

- 简洁、通用、易于维护的业务层协议

### 场景

- [x] 彩虹等现场采集单元

### 目标及定位

未来基础设施监控会越来越扁平化，即边缘侧AU直连集群化的KE云平台，复杂繁重的多层级联架构将会弱化。XLink协议的设计将会以该目标为设计方向。


## 变更

- 解决 QOS 1 消息丢失问题

xsouth_xbt_mqtt 由于返回的 QOS1 ACK 报文不符合 MQTT 协议要求，导致采集器 MQTT 客户端崩溃问题。

> 协议参考：https://docs.oasis-open.org/mqtt/mqtt/v3.1.1/os/mqtt-v3.1.1-os.html#_Toc398718023
>
> 第 2.2.2 节，If invalid flags are received, the receiver MUST close the Network


为兼容 KE，AU02 的历史版本，需要定义标识来解决兼容性问题。

本次改动 AU02 支持 QOS 1 消息，上层 KE 返回符合 MQTT 协议要求的报文，兼容性场景存在以下情况：

- [ ] KE 旧版本，返回错误 QOS 1 ACK 报文

  - 如果 AU02 升级到新版本，可能会导致 AU02 崩溃，所以该场景推导出，KE 应该告知 AU02 是哪个版本，使得 AU02 能够兼容 KE 旧版本。

- [ ] AU02 旧版本，不支持 QOS 1 消息

  - 如果 KE 升级到新版本，AU02 旧版本无法兼容，所以该场景推导出，AU02 应该告知 KE 是哪个版本，使得 KE 能够兼容 AU02 旧版本。


当前通信协议中存在以下标识：

- 注册请求，AU02 上报给 KE 的 Attributes.Version 标识

  本次改动可以将 Attributes.Version = "v2.0.0-qos1"

- 注册响应，KE 返回给 AU02 的 Version 标识

  但由于 AU02 滥用 响应体的 Version 字段，导致无法区分用法，所以需要定义一个单独的标识来解决这个问题。

  ```protobuf
  message MqttRegisterResponse {
    string 	token 		  = 1; // $ACCESS_TOKEN
    string 	system_id     = 2;
    string 	compress 	  = 3;
    string	version 	  = 4; // 版本号
    string	feature       = 5; // 特性标识
  }
  ```

  feature 字段定义：
  - "v2.0.0-qos1"：表示支持正确的 QOS 1 消息



## 总体设计

### 方案架构

- 业务层 

  XLink DSL/编解码(`json+gz`、`protobuf`)

- 应用层

  XLink

- 会话层

  MQTT

- 传输层

  TCP、KCP

### 业务上下游关系

边缘侧服务 -http-> 北向出口 -XLink -> 平台侧南向入口(通用南向2.0)



## 详细设计

### DSL

#### Resource
   ```protobuf
message ResourceBundle {
    repeated bizmod.Resource resources = 10;
}
   ```
  ```protobuf
  message Resource {
      string resource_id = 1;	//测点ID
      string parent_id   = 2;	//父节点测点ID
      int64  version     = 3;	//测点版本号 (具体由cmdb定义)
      int32  deleted     = 4;	//标记删除, 0正常,1删除
      string attributes  = 5;	//属性 json字符串
  }
  ```

字段解释: https://gitlab.yanfa.xbrother.com/jk-backend/xcmdbgo

#### Value

  ```protobuf
  message ValpkgBundle {
      repeated Valpkg Valpkgs = 1;
  }
  
  message Valpkg {
      string resource_id         = 1;	//测点ID
      int64 timestamp            = 4;	//时间戳
      // labels follow "{foo=\"bar\", num=666}",
      // the value of label should format by fmt.Sprintf("%q", VALUE)
      map<string,string> labels  = 15;	//可不填
  
      double val                 = 5;	//浮点值  , 有则填
      string str                 = 6;	//字符串类型值, 有则填
      int32  status              = 3;	//值状态,  (具体常量xdevice定义)
      int32  quality             = 8;	//可不填
      reserved                   9 to 14;
  
      // Deprecated: use val or str instead
      string value               = 2;	//值
  }
  ```


#### Event

  ```protobuf
  message Event {
      string GUID                    = 1;	//唯一ID
      string resource_id             = 2;	//测点ID
      int32 type                     = 3;	//告警类型, 同Value中的status字段
      int32 level                    = 4;	//告警等级,紧急,严重,重要,次要,预警 (具体常量 xanole 定义)
      repeated EventState life_cycle = 6;	//告警生命周期
      int32 system_type              = 7;	// 10: CommonThirdParty
      string  event_kind             = 8; // 告警模型名,告警类型, schema name
      string  content                = 9; // 告警对应 schema 的内容
  }
  
  message EventState {
      int32  status      = 1;	//当前所处状态 0:恢复,1:产生,2:已确认,3:已受理,4:被cep过滤,5:被告警屏蔽
      int64  timestamp   = 2;	//告警产生时间戳
      string description = 3;	//告警内容
      string suggest     = 6;	//处理建议
      string trigger     = 4;	//告警产生者
      string value       = 5;	//触发告警的值
      int64 timestamp_ms  = 7;//毫秒支持
  }
  ```



#### ListSettingGroupsRequest

```protobuf
message ListSettingGroupsRequest {
  // 设备resource_id.
  string name = 1;
}
```



#### SettingGroup

```protobuf
// 定值组的模型
message SettingGroup {
  string name = 1;

  message Property {
    string name           = 1;
    string display_name   = 2;
    // 单位.
    string unit           = 9;
  }
  repeated Property Properties = 3;

  // 所有可选的定值组预设
  // 注意，仅返回SettingGroupPreset中的name和display_name，不包括property_values
  repeated SettingGroupPreset presets = 4;

  // ActiveSGNumber
  bool enable_preset_name = 5;
}
```



#### ListSettingGroupsResponse

```protobuf
message ListSettingGroupsResponse {
  repeated SettingGroup setting_groups = 1;
}
```



#### GetSettingGroupPresetRequest

```protobuf
message GetSettingGroupPresetRequest {
  // 设备resource_id.
  string name = 1;
  // 不填就是默认唯一的SG.
  string setting_group_name = 2;
  // SGNumber.
  string setting_group_preset_name = 3;
}
```



#### GetEnableSettingGroupPresetRequest

```protobuf
message GetEnableSettingGroupPresetRequest {
  // 设备resource_id.
  string name = 1;
  // 不填就是默认唯一的SG.
  string setting_group_name = 2;
}
```



#### GetEnableSettingGroupPresetResponse

```protobuf
message GetEnableSettingGroupPresetResponse {
  // SGNumber.
  string enable_setting_group_preset_name = 1;
  //上一次激活的时间.
  google.protobuf.Timestamp last_preset_name_time = 2;
}
```




#### BeginUpdateSettingGroupPresetRequest

```protobuf
message BeginUpdateSettingGroupPresetRequest {
  // 设备resource_id.
  string name = 1;
  // 不填就是默认唯一的SG.
  string setting_group_name = 2;

  SettingGroupPreset setting_group_preset = 3;
}
```



#### BeginUpdateSettingGroupPresetResponse

```protobuf
message BeginUpdateSettingGroupPresetResponse {
  // 会话标识.
  string token = 1;
}
```



#### CommitUpdateSettingGroupPresetRequest

```protobuf
message CommitUpdateSettingGroupPresetRequest {
  // 设备resource_id.
  string name = 1;
  // 不填就是默认唯一的SG.
  string setting_group_name = 2;

  // 会话标识.
  string token = 3;
}
```



#### EnableSettingGroupPresetRequest

```protobuf
message EnableSettingGroupPresetRequest {
  // 设备resource_id.
  string name = 1;
  // 不填就是默认唯一的SG.
  string setting_group_name = 2;
  // SGNumber.
  string setting_group_preset_name = 3;
}
```



#### BatchEnableSubstitutesRequest

```protobuf
message BatchEnableSimulationsRequest {
  repeated string resource_ids   = 1;
}
```



#### BatchDisableSimulationsRequest

```protobuf
message BatchDisableSimulationsRequest {
  repeated string resource_ids   = 1;
}
```



#### BatchUpdateSimulationsRequest

```protobuf
message BatchUpdateSimulationsRequest {
  repeated Substitute substitutes = 1;
}
```



#### BatchUpdateSimulationsResponse

```protobuf
message BatchUpdateSimulationsResponse {
  repeated Substitute substitutes = 1;
}
```



#### Simulation

```protobuf
message Simulation {
  // @RoutingKey
  string resource_id   = 1;
  bool   val_is_nan    = 2; // for json only
  double val           = 3;
  bool   is_str        = 4;
  string str           = 5;
  // quality 取值为 2的0-8次方. 0: 未指定 1: Overflow 2:OutOfRange 3:BadReference 4:Oscillatory 5:Failure 6:OldData 7:Inconsistent 8:Inaccurate.
  int32  quality       = 6;
  // 模拟数据来源.
  string simulation    = 7;
  // 截至时间.
  google.protobuf.Timestamp deadline = 8;
}
```



#### BatchEnableSubstitutesRequest	

```protobuf
message BatchEnableSubstitutesRequest {
  repeated string resource_ids   = 1;
}
```



#### BatchDisableSubstitutesRequest

```protobuf
message BatchDisableSubstitutesRequest {
  repeated string resource_ids   = 1;
}
```



#### Substitute

```protobuf
message Substitute {
  string resource_id   = 1;
  bool   val_is_nan    = 2; // for json only
  double val           = 3;
  bool   is_str        = 4;
  string str           = 5;
  // quality 取值为 2的0-8次方. 0: 未指定 1: Overflow 2:OutOfRange 3:BadReference 4:Oscillatory 5:Failure 6:OldData 7:Inconsistent 8:Inaccurate.
  int32  quality       = 6;
  // 截至时间.
  google.protobuf.Timestamp deadline = 8;
}
```



#### BatchUpdateSubstitutesRequest

```protobuf
message BatchUpdateSubstitutesRequest {
  repeated Substitute substitutes = 1;
}
```



#### BatchUpdateSubstitutesResponse

```protobuf
message BatchUpdateSubstitutesResponse {
  repeated Substitute substitutes = 1;
}
```



#### ListSetpointsRequest

```protobuf
//获取参数值列表
message ListSetpointsRequest {
  //设备resource_id
  string  name   = 1;
}
```



#### ListSetpointsResponse

```protobuf
message ListSetpointsResponse {
  // 属性：测点、测点名称、单位
  message Property {
    string name           = 1;
    string display_name   = 2;
    string unit           = 3;
    string value_type     = 4;
  }
  repeated Property   properties = 1;
  // 参数值列表
  repeated Setpoint   setpoints  = 2;
}
```




#### BatchUpdateSetpointsRequest

```protobuf
//设置参数值列表
message BatchUpdateSetpointsRequest {
  // 设备resource_id.
  string  name  = 1;
  // 参数值列表数据
  repeated Setpoint  setpoints  = 2;
}
```



#### BatchUpdateSetpointsResponse

```protobuf
message BatchUpdateSetpointsResponse {
  message Result {
    string        name      = 1;
    // 如果控制出错，或充填到这里.
    google.rpc.Status error = 2;
    // 如果是Setpoint，那返回的应该是它自身.
    // 如果存在observedBy关系，应该返回observedBy对端对象的值.
    string value            = 3;
  }
  // 如果results中没有的resource_id，则意味着是未知状态，当下层是老版本时会出现.
  repeated Result results   = 1;
}
```






#### 其他约定

|   字段   |                解释                |
| :------: | :--------------------------------: |
| DeviceID | 俗称北向连接的GUID，默认应为设备SN |
|          |                                    |
|          |                                    |
|          |                                    |
|          |                                    |



### 编解码
~~~
#### protobuf

默认使用，可不追加`?encoding=gzip&content-type=proto`


#### json

需要在topic后面追加`?encoding=gzip&content-type=json`

~~~

### 压缩方式

通过注册接口返回给下层 [`动态注册`](#动态注册), 该返回体不压缩

```protobuf
   message RegisterResponse {
       string token     = 1; // $ACCESS_TOKEN
       string system_id = 2;	//上层的子系统ID
       string compress  = 3;	//数据压缩方式
   }
```
####identity

#### ~~~zstd~~~

#### ~~~snappy~~~

#### ~~~gzip~~~



### 应用层

#### 动态注册

##### mqtt方式

边缘侧服务初始化XLink时需要执行动态注册以获得`$ACCESS_TOKEN`。`ACCESS_TOKEN`可以持久化并在程序意外重启后直接使用。仅当后续业务接口连接时返回`0x04`（`Bad user name or password`）时需要重新获取。

1. 设备发送CONNECT报文，请求建立连接：

   |    键    |                 值                  |
   | :------: | :---------------------------------: |
   | ClientID |            `${DeviceID}`            |
   | Username |             `register`              |
   | Password | [`RootAttributes`](#RootAttributes) |
   **注意ClientID=RootAttributes.device_id**
   
#### RootAttributes

   ```protobuf
   message RootAttributes {
       string device_id     = 1;	//唯一标示符,用着topic通信,不要出现mqtt协议无法识别的字符
       string name          = 2;	//设备名称
       int32  system_type   = 3;	//可不填
       string system_name   = 5;	//可不填
       string addr          = 4;	//ip地址
       string hardware_info = 10;	//硬件名称
       string version 	     = 22;  //标识版本,是否使用协商压缩算法api(兼容旧版本情况)
   }
   ```

   

2. 建立连接后，订阅topic：`mrpc/response/${DeviceID}/xbt.v2.SouthCtrl/Register`，等待获取`$ACCESS_TOKEN`：

   ```protobuf
   message RegisterResponse {
       string token     = 1; // $ACCESS_TOKEN
       string system_id = 2;	//上层的子系统ID
       string compress  = 3;	//数据压缩方式
   }
   ```

   

3. 边缘侧收到`$ACCESS_TOKEN`后，保存`$ACCESS_TOKEN`，并断开当前MQTT连接。边缘侧可以通过发送DISCONNECT报文或直接断开TCP连接，断开当前连接

   

4. 边缘侧使用`$ACCESS_TOKEN`作为CONNECT报文的`Username`，再次发起MQTT连接请求，进行后续消息通信。

##### http方式

1. 设备发起HTTP请求报文，请求注册：

   |    键    |                 值                  |
   | :------: | :---------------------------------: |
   | Method |            `POST`            |
   | Body | [`RootAttributes`](#RootAttributes) |
   

http返回值:
```protobuf
   message RegisterResponse {
       string token     = 1; // $ACCESS_TOKEN
       string system_id = 2;	//上层的子系统ID
       string compress  = 3;	//数据压缩方式
   }
```
2. 边缘侧使用`$ACCESS_TOKEN`作为CONNECT报文的`Username`，发起MQTT连接请求，进行后续消息通信。



#### 已废弃

~~~注意连接时需要设置遗嘱（`LWT`）：~~~

|    键    |              值               |
| :------: | :---------------------------: |
|  Topic   | `xlink/v1/${DeviceID}/health` |
|   Qos    |               1               |
| Retained |            `true`             |
| Payload  |         `NOT_SERVING`         |

   ```protobuf
   enum ServingStatus {
       UNKNOWN         = 0;
       SERVING         = 1;
       NOT_SERVING     = 2;
       SERVICE_UNKNOWN = 3;
   }
   ```

  ~~~ 连接后应先清除遗嘱状态，即向遗嘱topic推送一条`SERVING`消息。~~~





#### 资源上报

|    键    |                        值                         |
| :------: | :-----------------------------------------------: |
|  Topic   | `xlink/v1/${DeviceID}/bizmod.UpSide/PushResource` |
|   Qos    |                         1                         |
| Retained |                      `false`                      |
| Payload  |              [`Resource`](#Resource)              |


#### 资源全量重推标识(仅推送一次)
|    键    |                        值                         |
| :------: | :-----------------------------------------------: |
|  Topic   | `xlink/v1/${DeviceID}/bizmod.UpSide/PushResource/Xdr-Resource-Full-Dose` |
|   Qos    |                         1                         |
| Retained |                      `false`                      |
| Payload  |              [`Resource`](#Resource)              |


##### 资源推送结束(2种方式)
1.默认1分钟没收到后续来包则认为推送结束
2.向以下topic推送一条空消息(仅推送一次)
|        键        |                值                 |
| :--------------: | :-------------------------------: |
| Topic | `xlink/v1/${DeviceID}/bizmod.UpSide/PushResource/EOF`   |
|   Qos    |                         0                         |
| Retained |                      `false`                      |
| Payload  |              `Empty`              |



#### 实时数据上报

|    键    |                       值                       |
| :------: | :--------------------------------------------: |
|  Topic   | `xlink/v1/${DeviceID}/bizmod.UpSide/PushValue` |
|   Qos    |                       1                        |
| Retained |                    `false`                     |
| Payload  |            [`ValpkgBundle`](#Value)            |



#### 实时数据上报（可信链路）

|    键    |                           值                           |
| :------: | :----------------------------------------------------: |
|  Topic   | `xlink/v1/${DeviceID}/bizmod.UpSide/PushValueReliably` |
|   Qos    |                           1                            |
| Retained |                         `true`                         |
| Payload  |                [`ValpkgBundle`](#Value)                |





#### 历史数据上报

|    键    |                       值                       |
| :------: | :--------------------------------------------: |
|  Topic   | `xlink/v1/${DeviceID}/bizmod.UpSide/PushHistoryValue` |
|   Qos    |                       1                        |
| Retained |                    `false`                     |
| Payload  |            [`ValpkgBundle`](#Value)            |


#### 事件上报

|    键    |                       值                       |
| :------: | :--------------------------------------------: |
|  Topic   | `xlink/v1/${DeviceID}/bizmod.UpSide/PushEvent` |
|   Qos    |                       2                        |
| Retained |                    `false`                     |
| Payload  |            [`Event`](#Event)            |


#### 

暂无。


### 下行接口
#### 接口调用(mRPC)

##### 消息结构
- 请求

  |    键    |                          值                           |
  | :------: | :---------------------------------------------------: |
  |  Topic   | `mrpc/request/${DeviceID}/${FullMethod}/${MessageID}` |
  |   Qos    |                           0                           |
  | Retained |                        `false`                        |
  | Payload  |                  protobuf编码的body                   |



- 返回

  |    键    |                              值                              |
  | :------: | :----------------------------------------------------------: |
  |  Topic   | `mrpc/response/${DeviceID}/${FullMethod}/${MessageID}/${Code}` |
  |   Qos    |                              0                               |
  | Retained |                           `false`                            |
  | Payload  |                      protobuf编码的body                      |



###### 1.批量测点控制

|        键        |               值               |
| :--------------: | :----------------------------: |
| `${FullMethod}`  |   `bizmod.DownSide/SetValue/EOF`   |
|  `${MessageID}`  | 随机生成，请求与返回需保持一致 |
|    `${Code}`     |              `OK`              |
| Request Payload  |       [`Valpkg`](#Value)       |
| Response Payload |            `Empty`             |



###### 2.资源全量重刷

|        键        |                值                 |
| :--------------: | :-------------------------------: |
| `${FullMethod}`  |   `bizmod.DownSide/GetResource`   |
|  `${MessageID}`  |  随机生成，请求与返回需保持一致   |
|    `${Code}`     |               `OK`                |
| Request Payload  | [`GetResourceRequest`](#Resource) |
| Response Payload |              `Empty`              |



###### 3.执行命令

|        键        |               值               |
| :--------------: | :----------------------------: |
| `${FullMethod}`  | `bizmod.DownSide/ExecCommand`  |
|  `${MessageID}`  | 随机生成，请求与返回需保持一致 |
|    `${Code}`     |              `OK`              |
| Request Payload  |            `[]byte`            |
| Response Payload |            `[]byte`            |





###### 4.获取全部定值组定义

|        键        |                            值                             |
| :--------------: | :-------------------------------------------------------: |
| `${FullMethod}`  |            `bizmod.DownSide/ListSettingGroups`            |
|  `${MessageID}`  |              随机生成，请求与返回需保持一致               |
|    `${Code}`     |                           `OK`                            |
| Request Payload  |  [`ListSettingGroupsRequest`](#ListSettingGroupsRequest)  |
| Response Payload | [`ListSettingGroupsResponse`](#ListSettingGroupsResponse) |



###### 5.获取某个定值组的预设

|        键        |                              值                              |
| :--------------: | :----------------------------------------------------------: |
| `${FullMethod}`  |           `bizmod.DownSide/GetSettingGroupPreset`            |
|  `${MessageID}`  |                随机生成，请求与返回需保持一致                |
|    `${Code}`     |                             `OK`                             |
| Request Payload  | [`GetSettingGroupPresetRequest`](#GetSettingGroupPresetRequest) |
| Response Payload |         [`SettingGroupPreset`](#SettingGroupPreset)          |



###### 6.定值组下装

|        键        |                              值                              |
| :--------------: | :----------------------------------------------------------: |
| `${FullMethod}`  |       `bizmod.DownSide/BeginUpdateSettingGroupPreset`        |
|  `${MessageID}`  |                随机生成，请求与返回需保持一致                |
|    `${Code}`     |                             `OK`                             |
| Request Payload  | [`BeginUpdateSettingGroupPresetRequest`](#BeginUpdateSettingGroupPresetRequest) |
| Response Payload | [`BeginUpdateSettingGroupPresetResponse`](#BeginUpdateSettingGroupPresetResponse) |





###### 7.定值组整定

|        键        |                              值                              |
| :--------------: | :----------------------------------------------------------: |
| `${FullMethod}`  |       `bizmod.DownSide/CommitUpdateSettingGroupPreset`       |
|  `${MessageID}`  |                随机生成，请求与返回需保持一致                |
|    `${Code}`     |                             `OK`                             |
| Request Payload  | [`CommitUpdateSettingGroupPresetRequest`](#CommitUpdateSettingGroupPresetRequest) |
| Response Payload |                           `Empty`                            |





###### 8.定值组激活

|        键        |                              值                              |
| :--------------: | :----------------------------------------------------------: |
| `${FullMethod}`  |          `bizmod.DownSide/EnableSettingGroupPreset`          |
|  `${MessageID}`  |                随机生成，请求与返回需保持一致                |
|    `${Code}`     |                             `OK`                             |
| Request Payload  | [`EnableSettingGroupPresetRequest`](#EnableSettingGroupPresetRequest) |
| Response Payload |                           `Empty`                            |





###### 9.启动取代

|        键        |                              值                              |
| :--------------: | :----------------------------------------------------------: |
| `${FullMethod}`  |           `bizmod.DownSide/BatchEnableSubstitutes`           |
|  `${MessageID}`  |                随机生成，请求与返回需保持一致                |
|    `${Code}`     |                             `OK`                             |
| Request Payload  | [`BatchEnableSubstitutesRequest`](#BatchEnableSubstitutesRequest) |
| Response Payload |                           `Empty`                            |



###### 10.禁用取代

|        键        |                              值                              |
| :--------------: | :----------------------------------------------------------: |
| `${FullMethod}`  |          `bizmod.DownSide/BatchDisableSubstitutes`           |
|  `${MessageID}`  |                随机生成，请求与返回需保持一致                |
|    `${Code}`     |                             `OK`                             |
| Request Payload  | [`BatchDisableSubstitutesRequest`](#BatchDisableSubstitutesRequest) |
| Response Payload |                           `Empty`                            |





###### 11.更新取代配置

|        键        |                              值                              |
| :--------------: | :----------------------------------------------------------: |
| `${FullMethod}`  |           `bizmod.DownSide/BatchUpdateSubstitutes`           |
|  `${MessageID}`  |                随机生成，请求与返回需保持一致                |
|    `${Code}`     |                             `OK`                             |
| Request Payload  | [`BatchUpdateSubstitutesRequest`](#BatchUpdateSubstitutesRequest) |
| Response Payload | [`BatchUpdateSubstitutesResponse`](#BatchUpdateSubstitutesResponse) |



###### 12.获取参数组

|        键        |                        值                         |
| :--------------: | :-----------------------------------------------: |
| `${FullMethod}`  |          `bizmod.DownSide/ListSetpoints`          |
|  `${MessageID}`  |          随机生成，请求与返回需保持一致           |
|    `${Code}`     |                       `OK`                        |
| Request Payload  |  [`ListSetpointsRequest`](#ListSetpointsRequest)  |
| Response Payload | [`ListSetpointsResponse`](#ListSetpointsResponse) |



###### 13.更新参数组

|        键        |                              值                              |
| :--------------: | :----------------------------------------------------------: |
| `${FullMethod}`  |            `bizmod.DownSide/BatchUpdateSetpoints`            |
|  `${MessageID}`  |                随机生成，请求与返回需保持一致                |
|    `${Code}`     |                             `OK`                             |
| Request Payload  | [`BatchUpdateSetpointsRequest`](#BatchUpdateSetpointsRequest) |
| Response Payload | [`BatchUpdateSetpointsResponse`](#BatchUpdateSetpointsResponse) |



###### 14.启动模拟

|        键        |                              值                              |
| :--------------: | :----------------------------------------------------------: |
| `${FullMethod}`  |           `bizmod.DownSide/BatchEnableSimulation`            |
|  `${MessageID}`  |                随机生成，请求与返回需保持一致                |
|    `${Code}`     |                             `OK`                             |
| Request Payload  | [`BatchEnableSimulationsRequest`](#BatchEnableSimulationsRequest) |
| Response Payload |                           `Empty`                            |



###### 15.禁用模拟

|        键        |                              值                              |
| :--------------: | :----------------------------------------------------------: |
| `${FullMethod}`  |           `bizmod.DownSide/BatchDisableSimulation`           |
|  `${MessageID}`  |                随机生成，请求与返回需保持一致                |
|    `${Code}`     |                             `OK`                             |
| Request Payload  | [`BatchDisableSimulationsRequest`](#BatchDisableSimulationsRequest) |
| Response Payload |                           `Empty`                            |



###### 16.更新模拟配置

|        键        |                              值                              |
| :--------------: | :----------------------------------------------------------: |
| `${FullMethod}`  |           `bizmod.DownSide/BatchUpdateSimulation`            |
|  `${MessageID}`  |                随机生成，请求与返回需保持一致                |
|    `${Code}`     |                             `OK`                             |
| Request Payload  | [`BatchUpdateSimulationsRequest`](#BatchUpdateSimulationsRequest) |
| Response Payload | [`BatchUpdateSimulationsResponse`](#BatchUpdateSimulationsResponse) |





### 会话层

#### MQTT



### 传输层

#### TCP

MQTT默认使用tcp/tls



#### ~~~KCP~~~
