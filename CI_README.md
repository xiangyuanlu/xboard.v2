# xboard.v2 CI 构建说明

本文说明 `feature/V3R4/collect_main` 上的 xboard.v2 XPK 自动构建、工具来源、
缓存和发布流程。

## 1. 触发条件

CI 只在推送 xboard 发布 Tag 时触发，普通分支 push 不会构建。

支持以下 Tag 格式：

```text
2.4.140
V300R004C101B018
xboard-v2.4.140
```

`xboard-v` 只作为 Tag 前缀，传给 `make` 和 `xpk` 的版本会去掉此前缀。其他两种
格式直接使用完整 Tag 作为版本。

示例：

```bash
git fetch origin feature/V3R4/collect_main
git tag -a 2.4.140 origin/feature/V3R4/collect_main -m "xboard 2.4.140"
git push origin 2.4.140
```

AU02、驱动和北向插件 Tag 不符合 xboard 发布 Tag 格式，不会触发本流水线。

## 2. 构建命令

CI 读取 `KE_BUILD_XPK/ci.txt`，当前只允许：

```bash
make build -e
```

实际执行时由 CI 增加以下参数：

```bash
make build -e \
  PLATFORM=all \
  PACKAGES_MODEL=release \
  TAG_VERSION="<Tag 版本>" \
  XPK_BIN=/bin/true
```

该命令在 Runner 上构建 ARM32、ARM64 和 AMD64 三个平台。编译完成后，CI 将
`KE_BUILD_XPK` 同步到专用打包环境，使用校验通过的 `xpk` 生成各平台压缩包、
MD5 文件和 `xboard.xpk`，再将输出拉回 Runner 发布。

## 3. SDK 和工具来源

CI 使用与人工构建环境一致并经过测试编译的两个 SDK：

```text
arm-buildroot-linux-gnueabihf_sdk-buildroot.tgz
SHA256: 2b91cbcf059a267a60a36b336f478121007e9a6b7b418a96a515eeb5cc02e315

aarch64--glibc--stable-2020.08-1.tgz
SHA256: 8810fd3dc6270ee26f0514da6d6e4f32fdd217fa7e9dd358124ec20b10331109
```

SDK 从研发公共文件服务器的 `develop/compiler_tool/cpp/` 目录下载。每次准备
环境时都会检查 SHA256，并分别执行一次最小 C 程序交叉编译测试。

`xpk` 和 `gopub` 的下载地址及 SHA256 在 `.gitlab-ci.yml` 中配置。CI 使用
`xpk --help` 检查打包工具可执行后才开始编译。

## 4. 缓存规则

只缓存 SDK、`xpk` 和 `gopub`：

```text
/opt/xboard-ci-toolchains
```

Runner 无权写入该目录时，使用：

```text
.ci-cache/toolchains
```

缓存丢失、文件损坏或 SHA256 不一致时会自动重新下载。构建产生的
`KE_BUILD_XPK/output` 不进入 GitLab cache，也不作为 GitLab artifacts 保存。

## 5. 发布流程

1. 根据 Tag 检出 xboard.v2 源码。
2. 下载或复用 SDK 缓存，并检查编译器。
3. 下载或复用经过 SHA256 校验的 `xpk` 和 `gopub`。
4. 在 Runner 上执行 `make build -e`，只完成三平台编译和打包目录准备。
5. 使用 Runner 持久化的专用 SSH 密钥，把 `KE_BUILD_XPK` 同步到
   `XBOARD_PACK_HOST:XBOARD_PACK_DIR`。
6. 在专用打包环境执行 `make pack`，并把 `output` 拉回 Runner。
7. 使用 `gopub` 发布 `output` 中的 `.tgz`、`.md5` 和 `.xpk` 文件。
8. 从发布服务检查 MD5 文件内容和其他文件的大小。
9. 无论 Job 成功或失败，删除 Runner 工作目录中的 `KE_BUILD_XPK/output`。

发布目录由以下变量配置：

```text
XBOARD_PUBLISH_DIR
XBOARD_PUBLISH_URL
XBOARD_PACK_HOST
XBOARD_PACK_DIR
XBOARD_PACK_IDENTITY_FILE
```

流水线只保留一周的文本报告：

```text
ci-output/xboard/
```

其中包括 SDK/工具校验信息、构建日志、输出文件清单、SHA256 清单和发布地址。

## 6. 常见问题

### 推送分支后没有流水线

这是正常行为。xboard XPK CI 只由符合格式的 Git Tag 触发。

### SDK 重复下载

检查 `ci-output/xboard/toolchains.txt`。如果持久缓存目录不可写，CI 会使用
GitLab 项目缓存。

### 构建失败

检查 Job 日志和：

```text
ci-output/xboard/build.log
ci-output/xboard/toolchains.txt
ci-output/xboard/tools.txt
```

### 发布失败

检查：

```text
ci-output/xboard/publish.txt
ci-output/xboard/SHA256SUMS
```
