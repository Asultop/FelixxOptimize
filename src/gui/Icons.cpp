#include <windows.h>

#include "Icons.h"
#include <filesystem>
#include <shellapi.h>
#include <sstream>
namespace app {
namespace {
// Render onto two backgrounds to recover alpha even for legacy mask icons.
std::shared_ptr<eui::ImageStream> render(HICON icon) {
  if (!icon)
    return {};
  constexpr int side = 32, bytes = side * side * 4;
  BITMAPINFO info{};
  auto &h = info.bmiHeader;
  h.biSize = sizeof(h);
  h.biWidth = side;
  h.biHeight = -side;
  h.biPlanes = 1;
  h.biBitCount = 32;
  HDC dc = CreateCompatibleDC(nullptr);
  void *bits{};
  auto bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
  std::shared_ptr<eui::ImageStream> stream;
  if (dc && bitmap) {
    auto prev = SelectObject(dc, bitmap);
    auto p = static_cast<unsigned char *>(bits);
    memset(p, 0, bytes);
    DrawIconEx(dc, 0, 0, icon, side, side, 0, nullptr, DI_NORMAL);
    GdiFlush();
    auto rgba = std::make_shared<std::vector<uint8_t>>(p, p + bytes);
    memset(p, 255, bytes);
    DrawIconEx(dc, 0, 0, icon, side, side, 0, nullptr, DI_NORMAL);
    GdiFlush();
    for (int i = 0; i < bytes; i += 4) {
      int a = std::clamp(255 - int(p[i]) + (*rgba)[i], 0, 255);
      (*rgba)[i + 3] = uint8_t(a);
      for (int c = 0; c < 3 && a; c++)
        (*rgba)[i + c] = uint8_t(std::min(255, int((*rgba)[i + c]) * 255 / a));
    }
    stream = std::make_shared<eui::ImageStream>();
    stream->submit(
        {rgba, side, side, side * 4, core::render::ImagePixelFormat::BGRA8, 1});
    SelectObject(dc, prev);
  }
  if (bitmap)
    DeleteObject(bitmap);
  if (dc)
    DeleteDC(dc);
  return stream;
}
} // namespace
std::shared_ptr<eui::ImageStream> brandIcon() {
  return render(LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(101)));
}
AppIcon lookupIcon(const std::string &basename) {
  namespace fs = std::filesystem;
  auto file = fs::u8path(basename);
  if (file.has_parent_path())
    return {};
  auto size = GetEnvironmentVariableW(L"PATH", nullptr, 0);
  std::wstring env(size, L'\0');
  if (!size || GetEnvironmentVariableW(L"PATH", env.data(), size) >= size)
    return {};
  env.resize(size - 1);
  std::wistringstream paths(env);
  std::wstring entry;
  while (std::getline(paths, entry, L';')) {
    if (entry.size() > 1 && entry.front() == L'"' && entry.back() == L'"')
      entry = entry.substr(1, entry.size() - 2);
    fs::path dir(entry);
    if (!dir.is_absolute())
      continue;
    std::error_code ec;
    auto path = dir / file;
    if (!fs::is_regular_file(path, ec))
      continue;
    HICON shellIcon{};
    ExtractIconExW(path.c_str(), 0, nullptr, &shellIcon, 1);
    if (!shellIcon) {
      SHFILEINFOW info{};
      if (SHGetFileInfoW(path.c_str(), 0, &info, sizeof(info),
                         SHGFI_ICON | SHGFI_SMALLICON))
        shellIcon = info.hIcon;
    }
    auto img = render(shellIcon);
    if (shellIcon)
      DestroyIcon(shellIcon);
    return {path.u8string(), img};
  }
  return {};
}
} // namespace app
