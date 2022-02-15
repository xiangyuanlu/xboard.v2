#include <command_executor.h>

int PingpongCommandExecutor::Exec(ICommand& cmd, ITransfer& transfer) {
  Command& command = dynamic_cast<Command&>(cmd);

  command.request_->pack();
  command.response_->buf.clear();
  transfer.Flush();
  transfer.Send((const char*)command.request_->buf.data(), command.request_->buf.size());

  int recv_len = 0;

  char buffer[512];
  command.response_->buf.clear();
  for (;;) {
    int sz = transfer.Recv(buffer, 512, recv_len == 0 ? -1 : 20);  //第一次接收超时按照Transfer设置的Timeout，受到数据后超时按20ms
    if (sz <= 0) {
      break;
    }
    for (int i = 0; i < sz; ++i) {
      command.response_->buf.push_back(buffer[i]);
    }
    if (command.response_->unpack() > 0) {  //解包成功
      break;
    }
  }

  // 开始计算测点数值

  return 0;
}