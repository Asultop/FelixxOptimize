#include "Catalog.h"
#include "Icons.h"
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
  Cart cart;
  std::weak_ptr<Ticket> reviewing;
  std::string status, category = "基础", selected, filter;
  int page = 0, profile = 0, setting = 0, choice = 0;
  bool individual = false;
  eui::Signal<std::string> query, imageName;
  eui::Signal<float> appOffset{0}, detailOffset{0};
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
    s.reviewing = ticket;
    openWindow(
        DslWindowConfig{}
            .title("核对调整")
            .pageId("review")
            .logicalWindowSize(720, 510)
            .modal(false),
        [&s, ticket](eui::Ui &ui, const eui::Screen &screen) {
          background(ui, screen);
          auto &offset = ui.state<eui::Signal<float>>("offset");
          auto &error = ui.state<std::string>("error");
          const auto w = screen.width - 48,
                     h = std::max(100.f, screen.height - 121);
          label(ui, "title", s.dry ? "核对模拟调整" : "核对调整", 24, 18, w, 38,
                26, theme.text);
          label(ui, "hint",
                error.empty() ? "共 " + std::to_string(ticket->items.size()) +
                                    " 项，滚动到底部后确认。"
                              : error,
                24, 62, w, 46, 15, muted);
          std::function<void()> confirm = [&s, ticket, &error] {
            try {
              s.cart.confirm(*ticket, s.dry);
              s.status =
                  s.dry ? "模拟完成，已核对所选调整。" : "所选调整已应用。";
              if (!s.dry)
                s.scanned = false;
              closeReview();
            } catch (const std::exception &e) {
              s.status = error = e.what();
            }
          };
          components::scrollView(ui, "receipt")
              .position(24, 106)
              .size(w, h)
              .theme(theme)
              .bind(offset)
              .content([&](eui::Ui &pane, float width, float) {
                int i = 0;
                for (auto &item : ticket->items) {
                  pane.text("item" + std::to_string(i++))
                      .size(width, 40)
                      .text(item.title + "   ·   " + item.mode +
                            (item.referenceOnly.empty() ? "" : "   （仅预演）"))
                      .fontSize(16)
                      .color(theme.primary)
                      .build();
                }
                for (auto &d : ticket->changes) {
                  auto id = "op" + std::to_string(i++);
                  pane.stack(id)
                      .size(width, 92)
                      .clip()
                      .content([&] {
                        label(pane, id + "key",
                              d.target.path + "  /  " + d.target.name, 4, 3,
                              width - 8, 52, 13, muted);
                        label(pane, id + "change",
                              display(d.before) + "   →   " +
                                  display(d.target.desired),
                              4, 56, width - 8, 34, 16, theme.text);
                      })
                      .build();
                }
                pane.stack("review.actions")
                    .size(width, 52)
                    .content([&] {
                      btn(pane, "cancel", "取消", width - 190, 8, 84,
                          [] { closeReview(); });
                      btn(pane, "confirm", "确定", width - 92, 8, 90, confirm,
                          true);
                    })
                    .build();
              })
              .build();
        });
  } catch (const std::exception &e) {
    s.status = e.what();
  }
}
std::vector<std::string> split(const std::string &list) {
  std::istringstream in(list);
  std::vector<std::string> out;
  std::string val;
  while (std::getline(in, val, ','))
    out.push_back(val);
  return out;
}
void options(eui::Ui &ui, State &s, float x, float w, float h) {
  const auto &entries = catalog();
  static const auto categories = [] {
    std::set<std::string> g;
    for (auto &e : catalog())
      g.insert(e.category);
    std::vector<std::string> v{"全部"};
    v.insert(v.end(), g.begin(), g.end());
    return v;
  }();
  components::dropdown(ui, "category")
      .position(x, 112)
      .size(156, 38)
      .theme(theme)
      .itemHeight(27)
      .items(categories)
      .selected(
          int(std::find(categories.begin(), categories.end(), s.category) -
              categories.begin()))
      .onChange([&s](int i) {
        s.category = categories.at(i);
        s.selected.clear();
        s.detailOffset.set(0);
        s.page = 0;
      })
      .build();
  components::input(ui, "search")
      .position(x + 168, 112)
      .size(w - 168, 38)
      .theme(theme)
      .bind(s.query)
      .placeholder("搜索名称或服务")
      .build();
  const auto search = s.query.get();
  if (s.filter != search) {
    s.page = 0;
    s.selected.clear();
    s.filter = search;
  }
  std::vector<const Option *> matches;
  const Option *selected = nullptr;
  for (auto &e : entries)
    if ((s.category == "全部" || e.category == s.category) &&
        (search.empty() || e.id.find(search) != std::string::npos)) {
      matches.push_back(&e);
      if (e.id == s.selected)
        selected = &e;
    }
  if (!selected && !matches.empty())
    selected = matches.front();
  int limit = std::max(1, int((h - 252) / 43));
  int pages = std::max(1, int((matches.size() + limit - 1) / limit));
  s.page = std::clamp(s.page, 0, pages - 1);
  const float left = w * .44f, right = x + left + 20, rw = w - left - 20;
  for (int i = s.page * limit;
       i < std::min(int(matches.size()), (s.page + 1) * limit); ++i) {
    auto e = matches[i];
    btn(
        ui, "opt" + e->id, (s.cart.items().count(e->id) ? "✓  " : "") + e->name,
        x, 170 + (i % limit) * 43, left,
        [&s, e] {
          s.selected = e->id;
          s.detailOffset.set(0);
        },
        e == selected);
  }
  btn(
      ui, "prev", "上一页", x, h - 80, 82,
      [&s, matches, limit] {
        --s.page;
        s.selected = matches.at(s.page * limit)->id;
        s.detailOffset.set(0);
      },
      false, !s.page);
  btn(
      ui, "next", "下一页", x + 90, h - 80, 82,
      [&s, matches, limit] {
        ++s.page;
        s.selected = matches.at(s.page * limit)->id;
        s.detailOffset.set(0);
      },
      false, s.page + 1 == pages);
  label(ui, "count", std::to_string(s.page + 1) + " / " + std::to_string(pages),
        x + 182, h - 72, left - 182, 30, 14, muted);
  if (!selected) {
    label(ui, "none", "没有匹配的选项", right, 170, rw, 40, 18, muted);
    return;
  }
  auto e = selected;
  label(ui, "name", e->name, right, 170, rw, 64, 22, theme.text);
  components::scrollView(ui, "detail")
      .position(right, 240)
      .size(rw, h - 420)
      .theme(theme)
      .bind(s.detailOffset)
      .content([e](auto &pane, float width, float) {
        pane.text("paragraph")
            .width(width)
            .height(core::SizeValue::wrapContent())
            .maxWidth(width)
            .text(e->detail)
            .wrap(true)
            .fontSize(16)
            .color(theme.text)
            .build();
      })
      .build();
  auto staged = s.cart.items().find(e->id);
  if (e->modes.empty()) {
    label(ui, "reason",
          e->reason + (e->modes.empty() ? "" : "\n导出模式  " + e->modes),
          right, h - 158, rw, 96, 15, muted);
    return;
  }
  label(ui, "mode", e->reason.empty() ? "选择模式" : "仅供预演 · 选择导出模式",
        right, h - 170, rw, 26, 14, muted);
  auto modes = split(e->modes);
  std::vector<std::string> names{"请选择"};
  names.insert(names.end(), modes.begin(), modes.end());
  int index =
      staged == s.cart.items().end()
          ? 0
          : int(std::find(names.begin(), names.end(), staged->second.mode) -
                names.begin());
  components::dropdown(ui, "mode." + e->id)
      .position(right, h - 136)
      .size(rw, 36)
      .theme(theme)
      .items(names)
      .selected(index)
      .openUp(true)
      .onChange([&s, e, names](int i) {
        if (i)
          s.cart.put(choose(*e, names.at(i)));
        else
          s.cart.remove(e->id);
      })
      .build();
  if (staged != s.cart.items().end())
    btn(ui, "remove", "移出购物车", right, h - 85, rw,
        [&s, e] { s.cart.remove(e->id); });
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
} // namespace
const DslAppConfig &dslAppConfig() {
  static const auto c = DslAppConfig{}
                            .title("Felixx Optimize")
                            .logicalWindowSize(1080, 720)
                            .minWindowSize(920, 610)
                            .fps(30)
                            .iconPath("")
                            .textFont(font());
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
              {"profiles", "配置", 0, 2}})
      .selected(s.tab)
      .onChange([&s](int i) { s.tab = i; })
      .build();
  if (s.brand)
    ui.image("brand")
        .position((rail - 32) / 2, 18)
        .size(32, 32)
        .stream(s.brand)
        .build();
  static const char *names[] = {"优化", "应用", "配置"};
  static const char *desc[] = {
      "按分类浏览调整项，选择模式后加入购物车。",
      "为 Image File Execution Options 中的应用设置 CPU 与 I/O 优先级。",
      "选择配置模板或单项策略，加入本次调整。"};
  label(ui, "heading", names[s.tab], x, 24, w - 150, 40, 30, theme.text);
  label(ui, "subtitle", desc[s.tab], x, 72, w, 32, 16, muted);
  btn(
      ui, "apply", "应用 (" + std::to_string(s.cart.items().size()) + ")",
      x + w - 130, 24, 130, [&s] { review(s); }, true, s.cart.items().empty());
  if (!s.tab)
    options(ui, s, x, w, h);
  else if (s.tab == 1)
    applications(ui, s, x, w, h);
  else
    templates(ui, s, x, w, h);
  label(ui, "status", (s.dry ? "模拟模式   " : "") + s.status, x, h - 39, w, 37,
        14, muted);
}
} // namespace app
