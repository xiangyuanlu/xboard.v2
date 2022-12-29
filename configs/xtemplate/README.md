# 目录结构

```python
./
 |- drivers/ (用于存放设备点表文件)
 |   |- 2_3_1_1_1_16_1.xlsx (板载IO点表文件)
 |   |- 2_5_14_1_1_1_2.xlsx (共济温湿度点表文件)
 |
 |- protocol/ (用于存放协议描述文件)
 |   |- lecs.json (电总协议描述文件)
 |   |- modbusASCII.json (modbus ASCII协议描述文件)
 |   |- modbusRTU.json (modbus RTU协议描述文件)
 |   |- modbusTCP.json (modbus TCP协议描述文件)
 |   |- rainbowC02.json (彩虹C02板载IO协议描述文件)
 |   |- santak.json (山特协议描述文件)
 |
 |- plugins/ (动态生成，插件存放目录，内置插件在打包时放进来)
 |   |- libtransfer.so (通信器插件)
 |   |- libmodbus_agent.so (modbus协议代理插件)
 |
 |- cmdb/ (动态生成，用于存放工程配置数据)
 |   |- cmdb.db (动态生成，存放驱动列表和设备列表)
 |   |- json_drivers/ (动态生成，用于存放驱动点表json化后的json文件)
 |
 |- crond/ (动态生成，定时任务配置目录)
 |   |- root (动态生成，定时任务配置文件)
 |
 |- xbroker/ (动态生成，北向配置保存目录)
 | 
 |- auth.json (用于保存账号密码信息)
 |- com_io_select.json (用于保存串口与IO口工作模式)
 |- config_sys_com.json (用于保存串口与实际设备名称的映射)
 |- config_ui.json (用于定义界面元素渲染方式)
 |- config_ui.xml (用于生成config_ui.json)
 |- xml_to_json.py (用于将config_ui.xml转成config_ui.json)
 |- set_network.sh (用于修改网络之后生效)
 |- sync_time.sh (用于定时同步时间)
 |- agents.json (用于保存插件索引，插件名<--->插件文件 对应关系的索引)
 |- protocols.json (协议描述文件索引，协议名<--->插件名 对应关系的索引)
 
```

