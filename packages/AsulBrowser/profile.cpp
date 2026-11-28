#include "Profiles.h"
namespace felixx {
asul::Profile browser() {
  using S = asul::Setting;
  return {"AsulBrowser",
          "关闭 Edge 启动增强和窗口关闭后的后台应用，可能推迟扩展通知。",
          {{S::EdgeStartup, 0}, {S::EdgeBackground, 0}}};
}
} // namespace felixx
