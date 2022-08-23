#pragma once

#include <string>

namespace xbrother {
namespace xboard {

struct Version {
  static const std::string kName;
  static const std::string kVersion;
  static const std::string KGitCommitHash;
  static const std::string kGitDate;
  static const std::string kGitBranch;
  static const std::string KGitCommitSubject;
};

}  // namespace xboard
}  // namespace xbrother
