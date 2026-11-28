#include "Profiles.h"
namespace felixx {
asul::Profile delivery() {
  using S = asul::Setting;
  return {"AsulDelivery",
          "单机更新仅使用 HTTP，限制更新缓存至 5 GB，最多保留三天。",
          {{S::Peers, 0}, {S::CacheSize, 5}, {S::CacheAge, 259200}}};
}
} // namespace felixx
