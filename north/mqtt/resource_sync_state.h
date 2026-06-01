#pragma once

#include <map>
#include <mutex>
#include <string>

#include "internal/pkg/proto/north/north.pb.h"

namespace xbrother {
namespace xboard {

class ResourceSyncState {
 public:
  using ResourceBundle = internal::pkg::proto::north::ResourceBundle;

  bool Init(const std::string& path);
  bool IsReady() const;
  bool Reset();

  bool BuildDiff(const ResourceBundle& current, ResourceBundle* diff) const;
  bool ReplaceSnapshot(const ResourceBundle& snapshot);
  bool ApplyUploadedResources(const ResourceBundle& resources);

 private:
  struct Entry {
    std::string fingerprint;
  };

  static std::string Fingerprint(const internal::pkg::proto::north::Resource& resource);
  bool LoadLocked();
  bool SaveLocked() const;

  std::string m_path;
  bool m_initialized = false;
  std::map<std::string, Entry> m_entries;
  mutable std::mutex m_mutex;
};

}  // namespace xboard
}  // namespace xbrother
