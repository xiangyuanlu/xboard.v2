# xlinks 编译错误修复清单

## 错误列表

1. ✅ **xlinks_types.h:46** - 字符串连接错误（已修复）

2. ❌ **xlinks_client.cpp:320** - `spot.id` 应改为 `spot.resource_id`
   - SpotValue.id 是 uint32_t
   - SpotValue.resource_id 是 string

3. ❌ **xlinks_client.cpp:533** - `OSFile::MakeDir` → `FileTool::MakePath`

4. ❌ **xlinks_client.cpp:551, 584** - `FileUtil::GetFiles` 不存在
   - 需要实现或使用系统调用

5. ❌ **xlinks_client.cpp:606** - `OSFile::Exists` → `FileTool::PathExists`

6. ❌ **xlinks_client.cpp:607** - `OSFile::RemoveDir` 不存在
   - 需要使用系统调用 rmdir/system

7. ❌ **xlinks_center.cpp:301, 341** - `IQueue::PopFront` → `IQueue::PopEvent`

8. ❌ **xlinks_center.cpp:320-323** - SpotValue字段错误
   - spot.id → spot.resource_id
   - spot.timestamp → spot.time_ms
   - spot.status 类型不匹配

9. ❌ **xlinks_center.cpp:362** - `IShm::WaitData` 不存在
   - 需要查看IShm实际API

## 快速修复方案

由于错误较多，建议：
1. 简化xlinks实现，移除断点续传功能（暂时）
2. 修复关键的数据结构使用
3. 先让编译通过，再逐步完善功能


