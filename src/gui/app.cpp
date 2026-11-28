#include "Catalog.h"
#include "Guides.h"
#include "Icons.h"
#include "OptimizationView.h"
#include "Power.h"
#include "Profiles.h"
#include "eui_neo.h"
#include <AsulRegistryManager/PerfOptions.h>
#include <algorithm>
#include <filesystem>
#include <set>
#include <windows.h>

#include <shellapi.h>
#include <sstream>
namespace app {
namespace {
using namespace felixx;
const auto theme = components::theme::light();
const auto muted = components::theme::pageVisuals(theme).subtitleColor;
bool flag(const wchar_t *name) {
  int n{};
  auto args = CommandLineToArgvW(GetCommandLineW(), &n);
  if (!args)
    return true;
  bool found = false;
  for (int i = 1; i < n; i++)
    found |= std::wstring(args[i]) == name;
  LocalFree(args);
  return found;
}
std::string font() {
  wchar_t dir[MAX_PATH]{};
  GetWindowsDirectoryW(dir, MAX_PATH);
  return (std::filesystem::path(dir) / "Fonts/msyh.ttc").u8string();
}
void label(eui::Ui &ui, const std::string &id, const std::string &value,
           float x, float y, float w, float h, float size, core::Color color) {
  ui.text(id)
      .position(x, y)
      .size(w, h)
      .maxWidth(w)
      .text(value)
      .wrap(true)
      .fontSize(size)
      .color(color)
      .build();
}
void btn(eui::Ui &ui, std::string id, std::string value, float x, float y,
         float w, std::function<void()> click, bool active = false,
         bool disabled = false) {
  components::button(ui, id)
      .position(x, y)
      .size(w, 36)
      .theme(theme, active)
      .text(value)
      .disabled(disabled)
      .onClick(std::move(click))
      .build();
}
void background(eui::Ui &ui, const eui::Screen &screen) {
  ui.rect("background")
      .size(screen.width, screen.height)
      .color(theme.background)
      .build();
}
struct ImageRow {
  std::string image, error;
  AppIcon icon;
  asul::Value values[2];
};
struct State {
  bool dry = flag(L"--dry-run");
  int tab = flag(L"--viewer") ? 1 : 0;
  int guide = 0;
  Cart cart;
  std::weak_ptr<Ticket> reviewing;
  std::string status;
  unsigned revision = 0;
  int profile = 0, setting = 0, choice = 0;
  bool individual = false;
  eui::Signal<std::string> imageName;
  eui::Signal<float> appOffset{0};
  std::vector<ImageRow> apps;
  bool scanned = false;
  std::shared_ptr<eui::ImageStream> brand = brandIcon();
  void scan() {
    scanned = true;
    try {
      auto names = asul::scanImages();
      apps.clear();
      for (auto &n : names)
        add(n);
      status = "扫描到 " + std::to_string(apps.size()) + " 个应用";
    } catch (const std::exception &e) {
      status = e.what();
    }
  }
  void add(const std::string &n) {
    asul::perfKey(n);
    auto wn = std::filesystem::u8path(n).wstring();
    for (auto &r : apps)
      if (!_wcsicmp(std::filesystem::u8path(r.image).c_str(), wn.c_str()))
        return;
    ImageRow r{n, {}, lookupIcon(n)};
    try {
      r.values[0] = asul::readPerf({n, asul::PerfField::CpuPriorityClass});
      r.values[1] = asul::readPerf({n, asul::PerfField::IoPriority});
    } catch (const std::exception &e) {
      r.error = e.what();
    }
    apps.push_back(std::move(r));
  }
};
std::string display(const Data &d) { return d.value_or("未配置"); }
Target policy(asul::Setting s, asul::Value v) {
  auto &d = asul::describe(s);
  return {"HKLM\\" + d.key, d.name, "REG",
          v ? Data{std::to_string(*v)} : Data{}};
}
// Format only the immutable values that will be checked again at confirmation.
std::vector<std::string> reviewLines(const Ticket &ticket) {
  auto snapshot = [&](const Target &target) -> Data {
    for (auto &change : ticket.changes)
      if (!_wcsicmp(std::filesystem::u8path(change.target.path).c_str(),
                    std::filesystem::u8path(target.path).c_str()) &&
          !_wcsicmp(std::filesystem::u8path(change.target.name).c_str(),
                    std::filesystem::u8path(target.name).c_str()))
        return change.before;
    throw std::out_of_range("该目标不在核对快照中");
  };
  std::vector<std::string> lines;
  auto add = [&](const std::string &title, const std::string &before,
                 const std::string &after) {
    lines.push_back(title + "：" + before + " → " + after);
  };
  for (auto &item : ticket.items) {
    auto option = std::find_if(catalog().begin(), catalog().end(),
                               [&](auto &o) { return o.id == item.id; });
    if (option != catalog().end()) {
      if (!item.referenceOnly.empty()) {
        add(item.title, "仅预演", modeLabel(*option, item.mode));
        continue;
      }
      auto before = inspect(*option, snapshot);
      auto previous = before.current;
      if (!before.error.empty())
        previous = item.targets.size() == 1
                       ? display(effective(item.targets.front(),
                                           snapshot(item.targets.front())))
                       : "自定义配置";
      auto next = option->editor == "input"
                      ? display(item.targets.front().desired)
                      : modeLabel(*option, item.mode);
      if (before.missingTasks)
        next +=
            "（跳过 " + std::to_string(before.missingTasks) + " 个未安装任务）";
      add(item.title, previous, next);
      continue;
    }
    for (auto &t : item.targets) {
      auto before = snapshot(t);
      if (t.type == "POWER" || t.type == "POWER_VALUE") {
        auto previous = display(before);
        if (t.type == "POWER") {
          for (auto &p : powerPlans())
            if (p.id == previous)
              previous = p.name;
        }
        add(item.title, previous, item.mode);
        continue;
      }
      if (item.id.rfind("ifeo/", 0) == 0) {
        auto level = [](const Data &value) -> std::string {
          if (!value)
            return "默认";
          if (*value == "1")
            return "低";
          if (*value == "2")
            return "中";
          if (*value == "3")
            return "高";
          return *value;
        };
        add(item.title, level(before), level(t.desired));
        continue;
      }
      for (auto setting : asul::list()) {
        auto &entry = asul::describe(setting);
        if (t.name != entry.name || t.path != "HKLM\\" + entry.key)
          continue;
        auto valueLabel = [&](const Data &value) {
          for (auto &choice : entry.choices)
            if (value == Data{std::to_string(choice.value)})
              return choice.label;
          return display(value);
        };
        add(entry.displayName, valueLabel(before), valueLabel(t.desired));
        break;
      }
    }
  }
  return lines;
}
HWND reviewWindow() {
  HWND result{};
  EnumWindows(
      [](HWND h, LPARAM p) -> BOOL {
        DWORD pid{};
        GetWindowThreadProcessId(h, &pid);
        if (pid != GetCurrentProcessId())
          return TRUE;
        wchar_t title[64]{};
        GetWindowTextW(h, title, 64);
        if (std::wstring(title) != L"核对调整")
          return TRUE;
        *reinterpret_cast<HWND *>(p) = h;
        return FALSE;
      },
      reinterpret_cast<LPARAM>(&result));
  return result;
}
void closeReview() {
  if (auto window = reviewWindow())
    PostMessageW(window, WM_CLOSE, 0, 0);
}
void review(State &s) {
  try {
    if (!s.reviewing.expired()) {
      if (auto h = reviewWindow())
        SetForegroundWindow(h);
      return;
    }
    auto ticket = std::make_shared<Ticket>(s.cart.review());
    auto lines = reviewLines(*ticket);
    s.reviewing = ticket;
    openWindow(
        DslWindowConfig{}
            .title("核对调整")
            .pageId("review")
            .logicalWindowSize(720, 510)
            .modal(false),
        [&s, ticket, lines = std::move(lines)](eui::Ui &ui,
                                               const eui::Screen &screen) {
          background(ui, screen);
          auto &offset = ui.state<eui::Signal<float>>("offset");
          auto &error = ui.state<std::string>("error");
          const float w = screen.width - 48, top = 89, footer = 65;
          const float h = std::max(1.f, screen.height - top - footer);
          constexpr float rowHeight = 48.f;
          const float maxOffset =
              std::max(0.f, static_cast<float>(lines.size()) * rowHeight - h);
          const bool atBottom = offset.get() >= maxOffset - .5f;
          label(ui, "title", s.dry ? "核对模拟调整" : "核对调整", 24, 18, w, 38,
                26, theme.text);
          label(ui, "hint",
                error.empty() ? "共 " + std::to_string(lines.size()) + " 项"
                              : error,
                24, 58, w, 30, 14, muted);
          std::function<void()> confirm = [&s, ticket, &error] {
            try {
              s.cart.confirm(*ticket, s.dry);
              ++s.revision;
              s.status =
                  s.dry ? "模拟完成，已核对所选调整。" : "所选调整已应用。";
              if (!s.dry)
                s.scanned = false;
              closeReview();
            } catch (const std::exception &e) {
              s.status = error = e.what();
            }
          };
          components::virtualList(ui, "receipt")
              .position(24, top)
              .size(w, h)
              .theme(theme)
              .bind(offset)
              .composeOnScrollOffsetChange(true)
              .itemCount(lines.size())
              .rowHeight(rowHeight)
              .row([&](auto &pane, const std::string &id, int64_t i,
                       float width, float) {
                constexpr float inset = 14, gap = 6;
                pane.rect(id + ".card")
                    .position(1, 1)
                    .size(width - 2, rowHeight - gap)
                    .radius(8)
                    .color(theme.surface)
                    .border(1, theme.border)
                    .build();
                pane.text(id + ".line")
                    .position(inset, 1)
                    .size(width - 2 * inset, rowHeight - gap)
                    .maxWidth(width - 2 * inset)
                    .wrap(true)
                    .verticalAlign(core::VerticalAlign::Center)
                    .fontSize(16)
                    .color(theme.text)
                    .text(lines.at(i))
                    .build();
              })
              .build();
          if (!atBottom)
            ui.rect("footer.fade")
                .position(24, top + h - 24)
                .size(w - 14, 24)
                .gradient(components::theme::withAlpha(theme.background, 0.f),
                          theme.background)
                .build();
          ui.rect("footer.bg")
              .position(0, top + h)
              .size(screen.width, footer)
              .color(theme.surface)
              .build();
          if (atBottom) {
            btn(ui, "cancel", "取消", screen.width - 212, top + h + 14, 84,
                [] { closeReview(); });
            btn(ui, "confirm", "确定", screen.width - 118, top + h + 14, 94,
                confirm, true);
          } else {
            label(ui, "footer.hint", "滚动到底部后确认", 24, top + h + 20, w,
                  28, 14, muted);
          }
        });
  } catch (const std::exception &e) {
    s.status = e.what();
  }
}
void applications(eui::Ui &ui, State &s, float x, float w, float h) {
  if (!s.scanned)
    s.scan();
  components::input(ui, "image")
      .position(x, 112)
      .size(w - 202, 38)
      .bind(s.imageName)
      .theme(theme)
      .placeholder("添加可执行文件名，例如 game.exe")
      .build();
  btn(ui, "add", "添加", x + w - 192, 112, 82, [&s] {
    try {
      s.add(s.imageName.get());
      s.imageName.set("");
    } catch (const std::exception &e) {
      s.status = e.what();
    }
  });
  btn(ui, "scan", "重新扫描", x + w - 100, 112, 100, [&s] { s.scan(); });
  if (s.apps.empty())
    label(ui, "empty", "尚未发现应用策略，可在上方添加程序名。", x, 182, w, 48,
          17, muted);
  components::scrollView(ui, "apps")
      .position(x, 166)
      .size(w, h - 238)
      .theme(theme)
      .bind(s.appOffset)
      .content([&s](auto &pane, float width, float) {
        for (auto &row : s.apps) {
          auto id = row.image;
          pane.stack(id)
              .size(width, 94)
              .clip()
              .content([&] {
                pane.rect(id + ".bg")
                    .size(width, 88)
                    .color(theme.surface)
                    .radius(8)
                    .build();
                pane.rect(id + ".tile")
                    .position(12, 22)
                    .size(32, 32)
                    .radius(6)
                    .color(theme.surfaceHover)
                    .build();
                label(pane, id + ".fallback", "EXE", 15, 31, 29, 18, 11,
                      theme.primary);
                auto icon = row.icon.pixels;
                if (icon)
                  pane.image(id + ".icon")
                      .position(12, 22)
                      .size(32, 32)
                      .stream(icon)
                      .build();
                float controls = width - 330;
                label(pane, id + ".name", row.image, 56, 12, controls - 64, 34,
                      16, theme.text);
                label(pane, id + ".path",
                      row.error.empty()
                          ? (row.icon.path.empty() ? "PATH 中未找到"
                                                   : row.icon.path)
                          : row.error,
                      56, 47, controls - 64, 38, 12, muted);
                for (int field = 0; field < 2; field++) {
                  auto f = field ? asul::PerfField::IoPriority
                                 : asul::PerfField::CpuPriorityClass;
                  auto name = asul::fieldName(f);
                  auto key = "ifeo/" + row.image + "/" + name;
                  auto it = s.cart.items().find(key);
                  Data current = row.values[field]
                                     ? Data{std::to_string(*row.values[field])}
                                     : Data{};
                  auto pending = it != s.cart.items().end();
                  auto value =
                      pending ? it->second.targets.front().desired : current;
                  float y = 6 + field * 41.f;
                  label(pane, key + ".field",
                        std::string(name) + (pending ? " *" : "") + "  " +
                            display(value),
                        controls, y + 4, 143, 36, 13, muted);
                  const char *labels[] = {"默认", "低", "中", "高"};
                  for (int level = 0; level <= 3; level++) {
                    Data v = level ? Data{std::to_string(level)} : Data{};
                    btn(
                        pane, key + std::to_string(level), labels[level],
                        controls + 145 + level * 44, y, 42,
                        [&s, key, id, f, v, current] {
                          if (v == current)
                            s.cart.remove(key);
                          else
                            s.cart.put({key,
                                        id + " · " + asul::fieldName(f),
                                        display(v),
                                        {{"HKLM\\" + asul::perfKey(id),
                                          asul::fieldName(f), "REG", v}}});
                        },
                        v == value, row.error.size() > 0);
                  }
                }
              })
              .build();
        }
      })
      .build();
}
void templates(eui::Ui &ui, State &s, float x, float w, float h) {
  btn(
      ui, "profiles", "配置模板", x, 114, 120, [&s] { s.individual = false; },
      !s.individual);
  btn(
      ui, "singles", "单项设置", x + 128, 114, 120,
      [&s] { s.individual = true; }, s.individual);
  Selection item;
  std::vector<std::string> names;
  std::string detail;
  if (!s.individual) {
    for (auto &p : profiles())
      names.push_back(p.name);
    auto &p = profiles().at(s.profile);
    item = {"profile/" + p.name, p.name, "模板", {}};
    for (auto &e : p.edits)
      item.targets.push_back(policy(e.setting, e.value));
    detail = p.detail;
  } else {
    auto settings = asul::list();
    for (auto e : settings)
      names.push_back(asul::describe(e).displayName);
    auto e = settings.at(s.setting);
    auto &d = asul::describe(e);
    detail = d.detail;
    std::vector<std::string> modes{"恢复未配置"};
    for (auto &c : d.choices)
      modes.push_back(c.label);
    components::dropdown(ui, "pickvalue")
        .position(x, 282)
        .size(w, 38)
        .theme(theme)
        .items(modes)
        .selected(s.choice)
        .onChange([&s](int i) { s.choice = i; })
        .build();
    item = {"setting/" + d.id,
            d.displayName,
            modes[s.choice],
            {policy(e, s.choice ? asul::Value{d.choices.at(s.choice - 1).value}
                                : asul::Value{})}};
  }
  components::dropdown(ui, "pickpolicy")
      .position(x, 172)
      .size(w, 38)
      .theme(theme)
      .items(names)
      .selected(s.individual ? s.setting : s.profile)
      .onChange([&s](int i) {
        if (s.individual) {
          s.setting = i;
          s.choice = 0;
        } else
          s.profile = i;
      })
      .build();
  label(ui, "description", detail, x, 230, w, 50, 16, muted);
  btn(
      ui, "stagepolicy", "加入购物车", x, 344, 150,
      [&s, item] { s.cart.put(item); }, true);
  btn(
      ui, "removepolicy", "移出", x + 162, 344, 84,
      [&s, item] { s.cart.remove(item.id); }, false,
      !s.cart.items().count(item.id));
}
void guidePage(eui::Ui &ui, State &s, float x, float w) {
  std::vector<std::string> titles;
  for (auto &g : fpsGuides)
    titles.push_back(g.title);
  components::dropdown(ui, "guide.select")
      .position(x, 118)
      .size(w, 38)
      .items(titles)
      .selected(s.guide)
      .theme(theme)
      .popupZIndex(40)
      .onChange([&s](int i) { s.guide = i; })
      .build();
  const auto &g = fpsGuides.at(s.guide);
  label(ui, "guide.scope", std::string(g.metric) + "   ·   " + g.scope, x, 181,
        w, 42, 17, muted);
  label(ui, "guide.steps.heading", "操作步骤", x, 236, w, 32, 20, theme.text);
  label(ui, "guide.steps", g.steps, x, 276, w, 74, 17, theme.text);
  label(ui, "guide.check.heading", "如何验证", x, 357, w, 32, 20, theme.text);
  label(ui, "guide.check", g.check, x, 397, w, 70, 17, theme.text);
  btn(ui, "guide.source", g.source, x, 484, w, [&s, url = g.url] {
    if (reinterpret_cast<INT_PTR>(ShellExecuteA(nullptr, "open", url, nullptr,
                                                nullptr, SW_SHOWNORMAL)) <= 32)
      s.status = "无法打开来源网页";
  });
}
struct PowerPage {
  std::vector<PowerPlan> plans;
  int selected = 0;
  unsigned revision = UINT_MAX;
  std::string error;
  std::map<std::string, std::string> values, errors, drafts;
  void loadValues() {
    values.clear();
    errors.clear();
    drafts.clear();
    if (plans.empty())
      return;
    for (auto &f : powerFields())
      for (auto supply : {"AC", "DC"}) {
        auto key = f.id + supply;
        try {
          values[key] =
              readPower(powerTarget(plans.at(selected).id, f, supply)).value();
        } catch (const std::exception &e) {
          errors[key] = e.what();
        }
      }
  }
  void reload(unsigned next) {
    auto previous = plans.empty() ? "" : plans.at(selected).id;
    revision = next;
    error.clear();
    plans.clear();
    selected = 0;
    try {
      plans = powerPlans();
      auto find = [&](auto predicate) {
        return std::find_if(plans.begin(), plans.end(), predicate);
      };
      auto i = find([&](auto &p) { return p.id == previous; });
      if (i == plans.end())
        i = find([](auto &p) { return p.active; });
      if (i != plans.end())
        selected = int(i - plans.begin());
      if (plans.empty())
        error = "未发现电源计划";
      loadValues();
    } catch (const std::exception &e) {
      error = e.what();
    }
  }
};
void powerPage(eui::Ui &ui, State &s, float x, float w) {
  auto &p = ui.state<PowerPage>("power.page");
  if (p.revision != s.revision)
    p.reload(s.revision);
  btn(ui, "power.refresh", "刷新", x + w - 78, 112, 78,
      [&p, &s] { p.reload(s.revision); });
  if (!p.error.empty()) {
    label(ui, "power.error", p.error, x, 118, w - 100, 38, 16, muted);
    return;
  }
  std::vector<std::string> names;
  for (auto &plan : p.plans)
    names.push_back(plan.name + (plan.active ? "（当前）" : ""));
  auto plan = p.plans.at(p.selected);
  components::dropdown(ui, "power.plans")
      .position(x, 112)
      .size(w - 242, 36)
      .theme(theme)
      .items(names)
      .selected(p.selected)
      .popupZIndex(30)
      .onChange([&p](int i) {
        p.selected = i;
        p.loadValues();
      })
      .build();
  auto selection = activatePlan(plan);
  auto staged = s.cart.items().find(selection.id);
  bool pending = staged != s.cart.items().end() &&
                 staged->second.targets.front().desired == plan.id;
  btn(
      ui, "power.activate", pending ? "撤销切换" : "设为活动计划", x + w - 232,
      112, 145,
      [&s, selection, pending, plan] {
        if (pending || plan.active)
          s.cart.remove(selection.id);
        else
          s.cart.put(selection);
      },
      pending, plan.active && staged == s.cart.items().end());
  const float cw = (w - 240) / 2;
  label(ui, "power.ac", "接通电源", x + 234, 179, cw, 30, 16, muted);
  label(ui, "power.dc", "使用电池", x + 240 + cw, 179, cw, 30, 16, muted);
  float y = 215;
  for (auto &f : powerFields()) {
    label(ui, "power.title." + f.id, f.title + "（" + f.unit + "）", x, y + 6,
          225, 48, 16, theme.text);
    int col = 0;
    for (auto supply : {"AC", "DC"}) {
      auto key = f.id + supply;
      auto cell = "power." + plan.id + key;
      float cx = x + 232 + col++ * (cw + 6);
      if (p.errors.count(key)) {
        label(ui, cell, p.errors.at(key), cx, y, cw, 50, 14, muted);
        continue;
      }
      auto current = p.values.at(key);
      auto target = powerTarget(plan.id, f, supply);
      auto editId = "power/" + target.path + "/" + supply;
      auto it = s.cart.items().find(editId);
      auto value = p.drafts.count(key)          ? p.drafts.at(key)
                   : it == s.cart.items().end() ? current
                                                : it->second.mode;
      components::input(ui, cell)
          .position(cx, y)
          .size(cw, 36)
          .theme(theme)
          .value(value)
          .onChange([&s, &p, plan, f, supply, key, current,
                     id = editId](const std::string &text) {
            p.drafts[key] = text;
            s.cart.remove(id);
            try {
              auto item = editPower(plan, f, supply, text);
              if (item.mode != current)
                s.cart.put(std::move(item));
              s.status.clear();
            } catch (const std::exception &e) {
              s.status = e.what();
            }
          })
          .build();
    }
    y += 60;
  }
  label(ui, "power.units", "闲置时间以秒为单位，0 表示永不。", x, y + 6, w, 40,
        15, muted);
}

} // namespace
const DslAppConfig &dslAppConfig() {
  static const auto c =
      DslAppConfig{}
          .title("Felixx Optimize")
          .logicalWindowSize(1080, 720)
          .minWindowSize(920, 610)
          .fps(30)
          .iconPath("")
          .textFont(font())
          .iconFont(
              (std::filesystem::u8path(font()).parent_path() / "segmdl2.ttf")
                  .u8string());
  return c;
}
void compose(eui::Ui &ui, const eui::Screen &screen) {
  auto &s = ui.state<State>("optimizer");
  background(ui, screen);
  const float rail = 190, x = rail + 26, w = screen.width - x - 26,
              h = screen.height;
  components::navbar(ui, "nav")
      .size(rail, h)
      .theme(theme)
      .brand("Felixx Optimize", 0)
      .subtitle("@AsulTop")
      .items({{"opt", "优化", 0, 0},
              {"apps", "应用", 0, 1},
              {"profiles", "配置", 0, 2},
              {"fps", "电竞 FPS", 0, 3},
              {"power", "电源", 0, 4}})
      .selected(s.tab)
      .onChange([&s](int i) { s.tab = i; })
      .build();
  if (s.brand)
    ui.image("brand")
        .position((rail - 32) / 2, 18)
        .size(32, 32)
        .stream(s.brand)
        .build();
  static const char *names[] = {"优化", "应用", "配置", "电竞 FPS", "电源"};
  static const char *desc[] = {
      "按分类浏览调整项，选择模式后加入购物车。",
      "为 Image File Execution Options 中的应用设置 CPU 与 I/O 优先级。",
      "选择配置模板或单项策略，加入本次调整。",
      "按游戏和硬件查找设置步骤、测量方法与官方来源。",
      "查看电源计划，分别调整接电和电池配置。"};
  label(ui, "heading", names[s.tab], x, 24, w - 150, 40, 30, theme.text);
  label(ui, "subtitle", desc[s.tab], x, 72, w, 32, 16, muted);
  btn(
      ui, "apply", "应用 (" + std::to_string(s.cart.items().size()) + ")",
      x + w - 130, 24, 130, [&s] { review(s); }, true, s.cart.items().empty());
  if (s.tab != 3) {
    const int topic = s.tab == 4 ? 6 : s.tab == 1 ? 2 : 0;
    btn(ui, "guide.link",
        s.tab == 4   ? "电源模式指南"
        : s.tab == 1 ? "窗口化游戏指南"
                     : "帧时间测量指南",
        x + w - 295, 24, 156, [&s, topic] {
          s.guide = topic;
          s.tab = 3;
        });
  }
  if (!s.tab)
    optimizationView(ui, s.cart, s.revision, s.status, x, w, h);
  else if (s.tab == 1)
    applications(ui, s, x, w, h);
  else if (s.tab == 2)
    templates(ui, s, x, w, h);
  else if (s.tab == 3)
    guidePage(ui, s, x, w);
  else
    powerPage(ui, s, x, w);
  label(ui, "status", (s.dry ? "模拟模式   " : "") + s.status, x, h - 39, w, 37,
        14, muted);
}
} // namespace app
