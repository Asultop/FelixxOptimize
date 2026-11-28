#pragma once
#include "eui/image.h"
#include <string>
namespace app {
struct AppIcon {
  std::string path;
  std::shared_ptr<eui::ImageStream> pixels;
};
AppIcon lookupIcon(const std::string &basename);
std::shared_ptr<eui::ImageStream> brandIcon();
} // namespace app
