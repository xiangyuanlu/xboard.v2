file(REMOVE_RECURSE
  "../../../internal/pkg/proto/collect/collect.pb.cc"
  "../../../internal/pkg/proto/collect/collect.pb.h"
  "../../../internal/pkg/proto/common/common.pb.cc"
  "../../../internal/pkg/proto/common/common.pb.h"
  "../../../internal/pkg/proto/north/north.pb.cc"
  "../../../internal/pkg/proto/north/north.pb.h"
  "../../../internal/pkg/proto/strategy/strategy.pb.cc"
  "../../../internal/pkg/proto/strategy/strategy.pb.h"
  "../../../internal/pkg/proto/tsdb/tsdb.pb.cc"
  "../../../internal/pkg/proto/tsdb/tsdb.pb.h"
  "CMakeFiles/generate_pkg_proto"
)

# Per-language clean rules from dependency scanning.
foreach(lang )
  include(CMakeFiles/generate_pkg_proto.dir/cmake_clean_${lang}.cmake OPTIONAL)
endforeach()
