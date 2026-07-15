#include "resource_sync_state.h"

#include <cstdio>
#include <iomanip>
#include <sstream>
#include <utility>

#include <nlohmann/json.hpp>

#include "north/util/file_util.h"
#include "pkg/util/log/log.h"

namespace xbrother {
namespace xboard {

namespace {

std::string DirName(const std::string& path) {
  auto pos = path.find_last_of('/');
  if (pos == std::string::npos) {
    return ".";
  }
  if (pos == 0) {
    return "/";
  }
  return path.substr(0, pos);
}

std::string Hex64(uint64_t value) {
  std::ostringstream oss;
  oss << std::hex << std::setw(16) << std::setfill('0') << value;
  return oss.str();
}

}  // namespace

bool ResourceSyncState::Init(const std::string& path) {
  std::lock_guard<std::mutex> lock(m_mutex);
  m_path = path;
  m_initialized = false;
  m_entries.clear();

  if (m_path.empty()) {
    Error("ResourceSyncState init failed: empty path");
    return false;
  }

  mkdir(DirName(m_path));
  return LoadLocked();
}

bool ResourceSyncState::IsReady() const {
  std::lock_guard<std::mutex> lock(m_mutex);
  return m_initialized;
}

bool ResourceSyncState::Reset() {
  std::lock_guard<std::mutex> lock(m_mutex);
  m_initialized = false;
  m_entries.clear();
  if (CanAccess(m_path)) {
    RemoveFile(m_path);
  }
  return true;
}

bool ResourceSyncState::BuildDiff(const ResourceBundle& current, ResourceBundle* diff) const {
  if (diff == nullptr) {
    return false;
  }

  std::lock_guard<std::mutex> lock(m_mutex);
  diff->Clear();

  std::map<std::string, Entry> currentEntries;
  for (const auto& resource : current.resources()) {
    if (resource.resource_id().empty()) {
      continue;
    }
    Entry entry{Fingerprint(resource)};
    currentEntries[resource.resource_id()] = entry;

    auto old = m_entries.find(resource.resource_id());
    if (!m_initialized || old == m_entries.end() || old->second.fingerprint != entry.fingerprint) {
      *diff->add_resources() = resource;
    }
  }

  if (m_initialized) {
    for (const auto& old : m_entries) {
      if (currentEntries.find(old.first) != currentEntries.end()) {
        continue;
      }
      auto* deleted = diff->add_resources();
      deleted->set_resource_id(old.first);
      deleted->set_deleted(1);
    }
  }

  return true;
}

bool ResourceSyncState::ReplaceSnapshot(const ResourceBundle& snapshot) {
  std::lock_guard<std::mutex> lock(m_mutex);
  m_entries.clear();
  for (const auto& resource : snapshot.resources()) {
    if (resource.resource_id().empty() || resource.deleted() != 0) {
      continue;
    }
    m_entries[resource.resource_id()] = Entry{Fingerprint(resource)};
  }
  m_initialized = true;
  return SaveLocked();
}

bool ResourceSyncState::ApplyUploadedResources(const ResourceBundle& resources) {
  std::lock_guard<std::mutex> lock(m_mutex);
  for (const auto& resource : resources.resources()) {
    if (resource.resource_id().empty()) {
      continue;
    }
    if (resource.deleted() != 0) {
      m_entries.erase(resource.resource_id());
    } else {
      m_entries[resource.resource_id()] = Entry{Fingerprint(resource)};
    }
  }
  m_initialized = true;
  return SaveLocked();
}

std::string ResourceSyncState::Fingerprint(const internal::pkg::proto::north::Resource& resource) {
  std::string data;
  data.reserve(resource.resource_id().size() + resource.parent_id().size() + resource.attributes().size() + 64);
  data.append(resource.resource_id());
  data.push_back('\0');
  data.append(resource.parent_id());
  data.push_back('\0');
  data.append(std::to_string(resource.version()));
  data.push_back('\0');
  data.append(std::to_string(resource.deleted()));
  data.push_back('\0');
  data.append(resource.attributes());

  uint64_t hash = 1469598103934665603ULL;
  for (unsigned char ch : data) {
    hash ^= ch;
    hash *= 1099511628211ULL;
  }
  return Hex64(hash);
}

bool ResourceSyncState::LoadLocked() {
  if (!CanAccess(m_path)) {
    return true;
  }

  std::string content;
  if (!ReadFile(m_path, content)) {
    Error("ResourceSyncState read failed: {}", m_path);
    return false;
  }

  try {
    auto data = nlohmann::json::parse(content);
    m_initialized = data.value("initialized", false);
    m_entries.clear();
    if (data.contains("resources") && data["resources"].is_object()) {
      for (auto it = data["resources"].begin(); it != data["resources"].end(); ++it) {
        if (!it.value().is_object()) {
          continue;
        }
        m_entries[it.key()] = Entry{it.value().value("fingerprint", "")};
      }
    }
    return true;
  } catch (const std::exception& e) {
    Error("ResourceSyncState parse failed: {}, err:{}", m_path, e.what());
    m_initialized = false;
    m_entries.clear();
    return false;
  }
}

bool ResourceSyncState::SaveLocked() const {
  if (m_path.empty()) {
    return false;
  }

  nlohmann::json data;
  data["initialized"] = m_initialized;
  data["resources"] = nlohmann::json::object();
  for (const auto& entry : m_entries) {
    data["resources"][entry.first] = {{"fingerprint", entry.second.fingerprint}};
  }

  std::string tmpPath = m_path + ".tmp";
  if (!WriteFile(tmpPath, data.dump())) {
    Error("ResourceSyncState write failed: {}", tmpPath);
    return false;
  }

  if (rename(tmpPath.c_str(), m_path.c_str()) != 0) {
    Error("ResourceSyncState rename failed: {} -> {}", tmpPath, m_path);
    return false;
  }
  return true;
}

}  // namespace xboard
}  // namespace xbrother
