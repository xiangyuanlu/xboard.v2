# xlinks 脚本工具

**版本**: v1.0  
**最后更新**: 2025-10-16  

---

## 📁 脚本分类

### 打包工具

| 脚本 | 说明 | 用途 |
|------|------|------|
| [packer_xlinks.sh](打包工具/packer_xlinks.sh) | xlinks 插件打包脚本 | 将编译好的 .so 文件和配置文件打包成 tar 包 |

---

## 🚀 使用说明

### 打包插件

**位置**: `打包工具/packer_xlinks.sh`

**功能**: 
- 打包 xlinks 插件为 tar 格式
- 自动包含配置文件（mainfest.json, uiSchema.json, config.json）
- 创建 armv5 目录结构
- 更新打包日期

**使用方法**:
```bash
cd /home/xbrother/project-new/au02/xboard.v2/north/xlinks/scripts/打包工具
./packer_xlinks.sh
```

或使用标准 packer.sh（推荐）:
```bash
cd /home/xbrother/project-new/au02/xboard.v2/north
./packer.sh xlinks armv5
```

**输出**:
- 包名: `xlinks_1.0.0.tar`
- 位置: `/home/xbrother/project-new/au02/xboard.v2/dist/package/xlinks/`
- 结构:
  ```
  xlinks_1.0.0.tar
  └── armv5/
      ├── libxlinks_northor.so
      ├── mainfest.json
      ├── uiSchema.json
      └── config.json
  ```

---

## ⚠️ 注意事项

1. **打包前确保已编译**
   ```bash
   cd /home/xbrother/project-new/au02/xboard.v2/build
   make xlinks_northor
   ```

2. **检查 .so 文件**
   ```bash
   ls -lh /home/xbrother/project-new/au02/xboard.v2/dist/package/xlinks/libxlinks_northor.so
   ```

3. **验证包内容**
   ```bash
   tar -tvf xlinks_1.0.0.tar
   ```

---

## 🔧 自定义打包

如果需要修改打包内容，编辑 `打包工具/packer_xlinks.sh`：

```bash
# 修改包含的配置文件
cp configs/mainfest.json $targetPwd/
cp configs/uiSchema.json $targetPwd/
cp configs/config.json $targetPwd/
cp configs/example.json $targetPwd/  # 添加 example.json

# 修改版本号提取方式
version=$(cat mainfest.json | grep version | awk -F "\"" '{print $4}')
```

---

## 📚 相关文档

- [清理兼容模式-完成总结.md](../doc/开发编译/清理兼容模式-完成总结.md) - 打包内容说明
- [标准 packer.sh](../../packer.sh) - 通用打包脚本

---

## 🗑️ 历史清理

**2025-10-16**: 清理过时脚本
- ❌ 删除 `部署工具/` - 部署问题已修复
- ❌ 删除 `测试工具/` - 测试脚本已过时
- ❌ 删除 `调试工具/` - 调试问题已修复
- ✅ 保留 `打包工具/packer_xlinks.sh` - 仍然有用

---

## 💡 提示

- 推荐使用标准 `packer.sh` 而非自定义脚本
- 打包前检查编译时间戳，确保使用最新代码
- 上传到设备前验证包完整性

---

**维护**: 开发团队  
**版本**: 1.0  
**更新**: 2025-10-16
