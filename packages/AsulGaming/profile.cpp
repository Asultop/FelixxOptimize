#include "Profiles.h"
namespace felixx {
asul::Profile gaming() {
  using S = asul::Setting;
  return {
      "AsulGaming",
      "无需录屏时禁止 Windows 游戏录制。此机器策略由 Windows 10 桌面版执行。",
      {{S::Capture, 0}}};
}
} // namespace felixx
