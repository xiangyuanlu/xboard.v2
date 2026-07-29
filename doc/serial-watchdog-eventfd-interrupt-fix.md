# 串口采集线程看门狗 eventfd 唤醒修复

## 1. 背景

`feature/V3R4/serial-watchdog` 在 `fix_hsy_nats_add_concurrency_count`（已含“系统时间跳变导致采集线程冻结”的时间戳/单调时钟修复）基础上，新增了进程级单例看门狗 `CollectThreadWatchdogCenter`，用于检测并恢复卡死的串口采集线程，详见 [communication-thread-watchdog-singleton-design.md](communication-thread-watchdog-singleton-design.md)。

看门狗检测部分工作正常（按 `execnum_` 心跳判断停滞），但**恢复手段存在功能缺陷**。

## 2. 问题

看门狗检测到线程停滞后，调用 `transfer->Close()`（`ComTransfer::Close()` -> `WzSerialPort::close()`）试图打断阻塞：

```cpp
void WzSerialPort::close() {
  if (pHandle >= 0) { ::close(pHandle); pHandle = -1; }
  if (eventfd_ != -1) { ::close(eventfd_); eventfd_ = -1; }
}
```

但存在两个问题：

1. **close() 无法唤醒已阻塞的 poll**：在 Linux 上，从看门狗线程 `close()` 一个正被采集线程 `poll()` 阻塞的 fd，并不会让该 `poll()` 返回（内核保留底层 file description，直到 poll 自身超时返回）。采集线程实际待在 `WzSerialPort::receive()` 内的 `poll`（监听 `eventfd_` 或 `pHandle`）上，而 `eventfd_` 从创建到关闭全程无人写入，因此唯一的“出口”只有 poll 超时。
2. **fd 复用竞态**：跨线程 `close()` 采集线程正在使用的 fd，存在 fd 号被其它线程复用后误操作的风险。

结果：对真正卡死的线程，看门狗的 `CloseStalledTransfer` 救不回来，`WatchdogScan` 二次检测只会打印 `skip unsafe forced restart` 并放弃（设计上不强杀线程）。

## 3. 修复方案

串口 fd 以 `O_RDWR | O_NOCTTY | O_NONBLOCK` 打开，`read()` 不阻塞，**唯一阻塞点是 `poll()`**。因此用 **eventfd 主动唤醒** 即可安全、可靠地打断阻塞，无需关闭 fd：

1. `WzSerialPort` 新增 `interrupt()`：向 `eventfd_` 写入一次（eventfd 自带计数语义且线程安全，可被看门狗线程并发调用）。
2. 三个阻塞点统一把 `eventfd_` 纳入 poll 集合，被唤醒后排空计数（`drainEventfd()`）并按“无数据”返回：
   - `poll()`（`send` 写等待）：命中 eventfd 返回 `false`；
   - `pollv1()`（`receive` 读等待）：命中 eventfd 返回 `0`；
   - `receive(nullptr, ...)`（命令间等待）：命中 eventfd 后排空计数。
3. `ComTransfer::Reset("cancel")` 原为空操作，改为调用 `port_.interrupt()`。这样既驱动看门狗，也让既有的 `ResetActiveTransfers("cancel")`（停止采集/缩容场景）真正生效。
4. `SchedulerWorker::CloseStalledTransfer()` 由 `transfer->Close()` 改为 `transfer->Reset("cancel")`（安全唤醒，不关 fd）。`WatchdogScan` 二次仍未恢复时，不再放弃，而是按冷却周期幂等地重发唤醒。

### 恢复路径

```text
看门狗发现 execnum_ 30s 未推进
  -> CloseStalledTransfer -> Reset("cancel") -> WzSerialPort::interrupt() 写 eventfd
  -> 采集线程的 poll 立即返回 -> receive 返回 0/false -> Do() 收包循环 sz<=0 干净 break
  -> 命令本轮失败 -> Exec 返回 -> Work 主循环继续 -> execnum_ 推进
  -> 下次扫描 curExec != prevExec，看门狗判定已恢复
```

真正的 fd 关闭仍交由 transfer 析构（`~ComTransfer` -> `Close()`）完成，不在采集线程运行期间跨线程关闭。

## 4. 改动文件

| 文件 | 改动 |
| --- | --- |
| `pkg/iotransfer/serial/WzSerialPort.h` | 新增 `interrupt()`、`drainEventfd()` 声明 |
| `pkg/iotransfer/serial/WzSerialPort.cpp` | 实现 `interrupt()`/`drainEventfd()`；`poll()`/`pollv1()`/`receive(nullptr,...)` 纳入 eventfd 并处理唤醒；去除每次收包的误导性 Error 日志 |
| `pkg/iotransfer/serial/com_transfer.cpp` | `Reset("cancel")` 接到 `port_.interrupt()` |
| `drivers/foundation/src/scheduler_worker.cpp` | `CloseStalledTransfer` 改为唤醒而非 close；`WatchdogScan` 二次卡死改为幂等重发唤醒 |

仅作用于 `transfer=ComTransfer`（串口）；ITransfer 接口未变，对 TCP/UDP/虚拟等其它 transfer 零影响。

## 5. 影响与兼容性

- 正常采集路径：`eventfd_` 无人写入时，poll 集合多一个永不就绪的 fd，行为与原先一致。
- 唤醒一次只导致对应 poll 提前返回一次（已排空计数），不会忙循环。
- 停止采集/并发缩容/析构等既有 `cancel` 路径现在能即时唤醒线程，关闭/退出更快（原来要等 poll 超时）。

## 6. 验证建议

仓库内无该模块的自动化单元测试（`drivers/foundation` 无 test 目录，现有 driver test 为依赖真机的 `dlopen` 集成程序）。建议在 Linux 目标上：

1. 编译通过本次改动的 4 个文件。
2. 人为制造卡死（如将串口 `timeout_` 配置很大或临时阻塞串口），观察日志出现 `interrupt transfer` / `recv poll interrupted by watchdog`，且约 30s 后该线程 `execnum_` 恢复推进、测点不再停留旧值。

## 7. 已知遗留（非本次范围）

- `interrupt()` 读取 `eventfd_` 无同步，若采集线程自身在错误路径 `close()` 后 fd 被复用，极窄窗口内可能写到错误 fd；彻底解决需将 fd 生命周期原子化（更大重构）。本次已消除“看门狗 close 采集线程在用 fd”这一主竞态。
- 看门狗仅覆盖串口；TCP/UDP 采集线程暂无停滞自愈。
- `SchedulerWorker` 内 `std::array<..., 1000>` 系列成员内存偏大（注释自述上限 64），建议后续按实际上限收缩或改用 `vector`。
