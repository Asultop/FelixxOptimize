#include "Profiles.h"
namespace felixx {
const std::vector<asul::Profile> &profiles() {
  using S = asul::Setting;
  static const std::vector<asul::Profile> profiles = {
      {"recommended",
       "单机日用：仅 HTTP 下载更新、保留下载文件、关闭 Edge 登录预加载。",
       {{S::Peers, 0}, {S::Downloads, 0}, {S::EdgeStartup, 0}}},
      gaming(),
      delivery(),
      storage(),
      browser()};
  return profiles;
}
} // namespace felixx
