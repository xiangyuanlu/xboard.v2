#pragma once

#include "pkg/boarddef/blob_info.h"
#include "north_app.h"

namespace xbrother {
namespace xboard {
class NorthBlobPusher : public IBlobPusher {
public:
    NorthBlobPusher();

    NorthBlobPusher(NorthApp * northApp);

    ~NorthBlobPusher();

    int Open(BlobInfo &info) override;

    int Write(void *buf, int len) override;

    int Close() override;

private:
    NorthApp * northApp_;
    BlobInfo info_;
};

}
}
