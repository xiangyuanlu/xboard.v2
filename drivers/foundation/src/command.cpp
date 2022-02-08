#include "command.h"

int Command::DO(xbrother::transfer::ITransfer& transfer, const std::string& cmd) {
  request_->pack();
  transfer.Flush();
  transfer.Send((const char*)request_->buf.data(), request_->buf.size());

  int recv_len = 0;

  char buffer[512];
  response_->buf.clear();
  for (;;) {
    // TODO 此处应填写设备超时时间
    int sz = transfer.Recv(buffer, 512, recv_len == 0 ? -1 : 20);
    // if (threadRun_ == false) {
    //   break;
    // }
    // if (sz <= 0) break;

    // for (int i = 0; i < sz; i++) {
    //   cmd->response_->buf.push_back(buffer[i]);
    // }
    // int rc = cmd->response_->unpack();
    // if (rc == 0) {
    //   break;
    // }
  }

  return 0;
}
