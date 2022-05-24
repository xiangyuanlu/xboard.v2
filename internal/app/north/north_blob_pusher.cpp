#include "north_blob_pusher.h"

namespace xbrother {
namespace xboard {
NorthBlobPusher::NorthBlobPusher() {
}

NorthBlobPusher::NorthBlobPusher(NorthApp * northApp) : northApp_(northApp) {

}

NorthBlobPusher::~NorthBlobPusher() {

}

int NorthBlobPusher::Open(BlobInfo &info) {
    info_ = info;
    return northApp_->Open(info);
}

int NorthBlobPusher::Write(void *buf, int len) {
    return northApp_->Write(info_, buf, len);
}

int NorthBlobPusher::Close() {
    return northApp_->Close(info_);
}
}
}