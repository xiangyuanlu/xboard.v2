**本目录只做示例使用，提交git时请忽略此目录**

目录说明

```
X86_DEBUG
|一一config 各种配置.json
    |一一collect.json 将resource下的ip改为你xweb运行的ip
    |一一env.json 把所有/home/xbrother/projects/xboard.v2修改为你的xboard.v2项目路径
|一一dbs 数据流
    |一一queue 消息队列配置
    |一一sqlite sqlite3数据库，储存北向服务、tsdb和策略配置
    |一一tsdb 测点历史数据存储
|一一drivers 点表目录
|一一log 日志目录
|一一protocol 协议描述文件目录
```

**PS：自行添加log目录**

> 编写日期22.8.29
> 更新日期22.9.8