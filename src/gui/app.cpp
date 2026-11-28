// The selected configuration and its effect come first, the before/after rows
// second. Use the EUI light theme, 8/16/24/32 spacing and one primary action
// after preview.
#include "Profiles.h"
#include "TreeViewer.h"
#include "eui_neo.h"
#include <algorithm>
#include <filesystem>
#include <windows.h>

#include <shellapi.h>


namespace app {
namespace {
using namespace asul;
bool hasFlag(const wchar_t* flag) {
  int count = 0;
  auto args = CommandLineToArgvW(GetCommandLineW(), &count);
  if (!args)
    return std::wstring(flag)==L"--dry-run";
  bool dry = false;
  for (int i = 1; i < count; ++i)
    dry |= std::wstring(args[i]) == flag;
  LocalFree(args);
  return dry;
}
std::string systemFont() {
  wchar_t dir[MAX_PATH]{};
  if (!GetWindowsDirectoryW(dir, MAX_PATH))
    return {};
  auto root = std::filesystem::path(dir) / "Fonts";
  for (auto name : {"msyh.ttc", "simhei.ttf", "segoeui.ttf"})
    if (std::filesystem::exists(root / name))
      return (root / name).u8string();
  return {};
}
std::string labelValue(Setting s, Value v) {
  if (!v)
    return "未配置";
  for (const auto &c : describe(s).choices)
    if (c.value == *v)
      return c.label;
  return std::to_string(*v);
}
struct State {
  RegistryManager manager{windowsStore()};
  std::vector<Setting> settings = list();
  int profileIndex = 0, settingIndex = 0, choiceIndex = 0;
  bool individual = false, readOnly = hasFlag(L"--dry-run"), viewer=hasFlag(L"--viewer");
  std::vector<Change> plan;
  std::string status;
  State() { preview(); }
  void preview() {
    plan.clear();
    try {
      if (individual) {
        auto s = settings.at(settingIndex);
        Value value;
        if (choiceIndex > 0)
          value = describe(s).choices.at(choiceIndex - 1).value;
        plan = manager.run({{s, value}});
      } else
        plan = manager.run(felixx::profiles().at(profileIndex).edits);
      status = "已预览。请核对下方改动。";
    } catch (const std::exception &e) {
      status = e.what();
    }
  }
  void apply() {
    if (readOnly || plan.empty())
      return;
    try {
      manager.applyPreview(plan);
      plan.clear();
      status = "已保存本机策略。重新预览可查看当前值。";
    } catch (const std::exception &e) {
      plan.clear();
      status = e.what();
    }
  }
};
} // namespace
const DslAppConfig &dslAppConfig() {
  static const auto config = DslAppConfig{}
                                 .title("Felixx Optimize")
                                 .logicalWindowSize(936, 700)
                                 .minWindowSize(820, 670)
                                 .fps(30)
                                 .iconPath("")
                                 .textFont(systemFont());
  return config;
}
void compose(eui::Ui &ui, const eui::Screen &screen) {
  auto &state = ui.state<State>("optimizer");
  const auto theme = components::theme::light();
  const auto muted = components::theme::pageVisuals(theme).subtitleColor;
  const float width = screen.width - 64;
  auto text = [&](std::string id, std::string value, float x, float y, float w,
                  float h, float size, core::Color color) {
    ui.text(id)
        .position(x, y)
        .size(w, h)
        .text(value)
        .fontSize(size)
        .color(color)
        .maxWidth(w)
        .wrap(true)
        .build();
  };
  auto button = [&](std::string id, std::string value, float x, float y,
                    float w, bool primary, bool disabled,
                    std::function<void()> click) {
    components::button(ui, id)
        .position(x, y)
        .size(w, 38)
        .text(value)
        .theme(theme, primary)
        .disabled(disabled)
        .onClick(std::move(click))
        .build();
  };
  ui.rect("background")
      .size(screen.width, screen.height)
      .color(theme.background)
      .build();
  text("heading", "Felixx Optimize", 32, 24, width - 380, 40, 30, theme.text);
  button("profiles", "配置模板", screen.width - 384, 24, 110, false,
         !state.viewer && !state.individual, [&state] {
           state.viewer=false;
           state.individual = false;
           state.preview();
         });
  button("options", "单项设置", screen.width - 264, 24, 112, false,
         !state.viewer && state.individual, [&state] {
           state.viewer=false;
           state.individual = true;
           state.preview();
         });
  button("viewer", "注册表树", screen.width-144,24,112,false,state.viewer,[&state]{state.viewer=true;});
  if(state.viewer){composeRegistryTree(ui,screen,state.readOnly);return;}
  text("mode", state.individual ? "单项设置" : "配置模板", 32, 92, width, 28,
       19, theme.text);
  if (!state.individual) {
    std::vector<std::string> names;
    for (auto &p : felixx::profiles())
      names.push_back(p.name == "recommended" ? "推荐 · 单机日用" : p.name);
    components::dropdown(ui, "profile")
        .position(32, 132)
        .size(width, 40)
        .theme(theme)
        .items(names)
        .selected(state.profileIndex)
        .onChange([&state](int i) {
          state.profileIndex = i;
          state.preview();
        })
        .build();
    text("description", felixx::profiles().at(state.profileIndex).detail, 32,
         191, width, 66, 16, muted);
  } else {
    std::vector<std::string> names;
    for (auto s : state.settings)
      names.push_back(describe(s).displayName);
    const auto &entry = describe(state.settings.at(state.settingIndex));
    std::vector<std::string> choices = {"恢复未配置"};
    for (auto &c : entry.choices)
      choices.push_back(c.label);
    components::dropdown(ui, "setting")
        .position(32, 132)
        .size(width * 0.57f - 8, 40)
        .theme(theme)
        .items(names)
        .selected(state.settingIndex)
        .onChange([&state](int i) {
          state.settingIndex = i;
          state.choiceIndex = 0;
          state.preview();
        })
        .build();
    components::dropdown(ui, "value")
        .position(32 + width * 0.57f + 8, 132)
        .size(width * 0.43f - 8, 40)
        .theme(theme)
        .items(choices)
        .selected(state.choiceIndex)
        .onChange([&state](int i) {
          state.choiceIndex = i;
          state.preview();
        })
        .build();
    text("description", entry.detail, 32, 191, width, 66, 16, muted);
  }
  text("preview-title", "改动预览", 32, 266, width, 30, 21, theme.text);
  const float currentX = 32 + width * 0.48f, targetX = 32 + width * 0.74f;
  text("setting-col", "设置", 48, 312, width * .44f, 24, 14, muted);
  text("current-col", "当前值", currentX, 312, width * .25f, 24, 14, muted);
  text("target-col", "目标值", targetX, 312, width * .24f, 24, 14, muted);
  int row = 0;
  for (const auto &c : state.plan) {
    float y = 344.f + row * 46.f;
    auto id = std::to_string(row++);
    ui.rect("row" + id)
        .position(32, y)
        .size(width, 44)
        .color(theme.surface)
        .build();
    text("name" + id, describe(c.setting).displayName, 48, y + 10, width * .43f,
         26, 16, theme.text);
    text("from" + id, labelValue(c.setting, c.before), currentX, y + 10,
         width * .24f, 26, 16, muted);
    text("to" + id, labelValue(c.setting, c.after), targetX, y + 10,
         width * .24f, 26, 16, theme.text);
  }
  auto footer = screen.height - 104;
  text("status", state.status, 32, footer, width, 36, 15, theme.text);
  bool changed =
      std::any_of(state.plan.begin(), state.plan.end(),
                  [](const Change &c) { return c.before != c.after; });
  button("refresh", "重新预览", 32, footer + 42, 116, false, false,
         [&state] { state.preview(); });
  button("apply", state.readOnly ? "仅预演模式" : "确认应用",
         screen.width - 184, footer + 42, 152, true, state.readOnly || !changed,
         [&state] { state.apply(); });
}
} // namespace app

