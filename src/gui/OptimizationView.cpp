#include "OptimizationView.h"
#include <algorithm>
#include <sstream>
namespace app {
namespace {
using namespace felixx;
const auto colors = components::theme::light();
const auto muted = components::theme::pageVisuals(colors).subtitleColor;
const std::vector<std::string> groups = {
    "基础",   "Optimizer", "自定义", "注册表", "电源管理",     "NVIDIA",
    "清理",   "服务",   "任务",   "应用程序移除", "遥测",
    "安全性", "中断",   "BIOS",   "占位",         "PRO 功能"};
struct Browser {
  std::string category = "基础", lastQuery;
  int subgroup = 0;
  unsigned revision = 0;
  std::map<std::string, OptionState> cache;
  std::map<std::string, std::string> drafts;
  eui::Signal<float> categoryScroll{0}, offset{0}, menuScroll{0};
  eui::Signal<std::string> search;
  const Option *picker{};
  float pickerY = 0;
  void refresh() {
    cache.clear();
    drafts.clear();
    picker = nullptr;
  }
};
void text(eui::Ui &ui, const std::string &id, const std::string &s, float x,
          float y, float w, float h, float size, core::Color color) {
  ui.text(id)
      .position(x, y)
      .size(w, h)
      .text(s)
      .fontSize(size)
      .maxWidth(w)
      .wrap(true)
      .color(color)
      .build();
}
unsigned glyph(const Option &o) {
  static const std::map<std::string, unsigned> icons = {
      {"基础", 0xE713},
      {"NVIDIA", 0xE7F4},
      {"Optimizer", 0xE9E9},
      {"自定义", 0xE771},
      {"注册表", 0xE943},
      {"电源管理", 0xE945},
      {"服务", 0xE90F},
      {"清理", 0xE74D},
      {"任务", 0xE823},
      {"安全性", 0xEA18},
      {"遥测", 0xE774},
      {"应用程序移除", 0xE74D},
      {"BIOS", 0xE950},
      {"中断", 0xE945},
      {"占位", 0xE90F},
      {"PRO 功能", 0xE753},
      {"Web", 0xE774},
      {"KeyboardOutline", 0xE765},
      {"CloudOff", 0xE753},
      {"ExpansionCardVariant", 0xE7F4},
      {"BatteryCharging", 0xE83E},
      {"Mouse", 0xE962}};
  auto i = icons.find(o.icon);
  return i == icons.end() ? icons.at(o.category) : i->second;
}
std::string folded(std::string s) {
  for (char &c : s)
    if (c >= 'A' && c <= 'Z')
      c += 32;
  return s;
}
void showDetail(const Option &o, OptionState current) {
  openWindow(DslWindowConfig{}
                 .title(o.name)
                 .pageId("option.detail")
                 .logicalWindowSize(600, 410)
                 .modal(false),
             [&o, current](eui::Ui &ui, const eui::Screen &screen) {
               ui.rect("bg")
                   .size(screen.width, screen.height)
                   .color(colors.surface)
                   .build();
               auto &offset = ui.state<eui::Signal<float>>("detailOffset");
               components::scrollView(ui, "detail")
                   .position(22, 18)
                   .size(screen.width - 44, screen.height - 36)
                   .bind(offset)
                   .content([&](auto &pane, float w, float) {
                     for (auto &line :
                          std::vector<std::pair<std::string, std::string>>{
                              {"title", o.name},
                              {"group", o.subcategory},
                              {"body", o.detail},
                              {"function", o.function},
                              {"local", "本机：" + (current.error.empty()
                                                        ? current.current
                                                        : current.error)},
                              {"tasks",
                               current.missingTasks
                                   ? "本机缺少 " +
                                         std::to_string(current.missingTasks) +
                                         " 个任务"
                                   : ""},
                              {"reason", o.reason}})
                       if (!line.second.empty())
                         pane.text(line.first)
                             .width(w)
                             .height(core::SizeValue::wrapContent())
                             .maxWidth(w)
                             .wrap(true)
                             .text(line.second)
                             .color(colors.text)
                             .fontSize(line.first == "title" ? 23 : 15)
                             .build();
                   })
                   .gap(16)
                   .build();
             });
}
void selectMode(Cart &cart, const Option &o, const std::string &mode,
                const OptionState &current) {
  if (std::find(current.matching.begin(), current.matching.end(), mode) !=
          current.matching.end() ||
      mode.empty())
    cart.remove(o.id);
  else
    cart.put(choose(o, mode));
}
void row(eui::Ui &ui, Browser &b, Cart &cart, const Option &o, float w, float y,
         float listHeight, std::string &status) {
  auto found = b.cache.find(o.id);
  if (found == b.cache.end())
    found = b.cache.emplace(o.id, inspect(o)).first;
  const auto &local = found->second;
  auto staged = cart.items().find(o.id);
  bool pending = staged != cart.items().end();
  auto modes = modesOf(o);
  const auto control = std::min(190.f, w * .34f), cx = w - control - 14;
  auto id = "option." + o.id;
  ui.rect(id + ".card").size(w, 118).radius(9).color(colors.surface).build();
  ui.rect(id + ".tile")
      .position(12, 14)
      .size(32, 32)
      .radius(7)
      .color(colors.surfaceHover)
      .build();
  ui.text(id + ".icon")
      .position(19, 20)
      .size(24, 25)
      .icon(glyph(o))
      .fontSize(19)
      .color(colors.primary)
      .build();
  ui.stack(id + ".info")
      .position(53, 9)
      .size(cx - 62, 102)
      .clip()
      .onClick([&o, local] { showDetail(o, local); })
      .content([&] {
        text(ui, id + ".title", o.name, 0, 0, cx - 62, 38, 17, colors.text);
        text(ui, id + ".summary", o.summary.empty() ? o.detail : o.summary, 0,
             40, cx - 62, 60, 14, muted);
      })
      .build();
  bool usable = local.error.empty();
  const auto &controlState = local.current;
  if (o.editor == "input" && usable) {
    auto i = b.drafts.find(o.id);
    auto val =
        i != b.drafts.end()
            ? i->second
            : (pending ? staged->second.targets.front().desired.value_or("")
                       : local.raw);
    components::input(ui, id + ".value")
        .position(cx, 44)
        .size(control, 34)
        .theme(colors)
        .value(val)
        .placeholder(local.raw.empty() ? "未配置" : "输入数值")
        .onChange(
            [&b, &cart, &o, &status, raw = local.raw](const std::string &v) {
              b.drafts[o.id] = v;
              cart.remove(o.id);
              if (v.empty())
                return;
              try {
                auto plan = choose(o, "VALUE=" + v);
                if (plan.targets.front().desired != Data{raw})
                  cart.put(std::move(plan));
                status.clear();
              } catch (const std::exception &e) {
                status = e.what();
              }
            })
        .build();
  } else if (o.editor == "toggle" || o.editor == "action") {
    bool action = o.editor == "action";
    bool checked = pending
                       ? staged->second.mode == (action ? "SELECT" : "ON")
                       : std::find(local.matching.begin(), local.matching.end(),
                                   "ON") != local.matching.end();
    components::toggleSwitch(ui, id + ".switch")
        .position(cx, 42)
        .size(control, 38)
        .theme(colors)
        .checked(checked)
        .disabled(!usable)
        .accessibleName(o.name)
        .text(action ? (checked ? "已选择预演" : "选择预演")
                     : (!pending && local.matching.empty()
                            ? controlState
                            : (checked ? "开启" : "关闭")))
        .onChange([&cart, &o, local, action](bool v) {
          selectMode(cart, o, action ? (v ? "SELECT" : "") : (v ? "ON" : "OFF"),
                     local);
        })
        .build();
  } else if (!modes.empty() && o.editor != "input") {
    auto current = pending ? staged->second.mode
                           : (local.matching.empty() ? std::string{}
                                                     : local.matching.front());
    if (modes.size() <= 5) {
      std::vector<std::string> labels;
      const int offset = current.empty() ? 1 : 0;
      if (offset)
        labels.push_back(controlState);
      int selected = 0;
      for (auto &m : modes) {
        labels.push_back(modeLabel(o, m));
        if (m == current)
          selected = int(labels.size()) - 1;
      }
      components::dropdown(ui, id + ".combo")
          .position(cx, 43)
          .size(control, 36)
          .items(labels)
          .accessibleName(o.name)
          .itemHeight(26)
          .openUp(y + 100 + labels.size() * 27 > listHeight && y > 150)
          .selected(selected)
          .disabled(!usable)
          .theme(colors)
          .onChange([&cart, &o, local, modes, offset](int i) {
            selectMode(cart, o, i >= offset ? modes.at(i - offset) : "", local);
          })
          .build();
    } else {
      // The SDK popup lays out all options at full height. For long lists keep
      // its combobox field and route opening to the scrollable popup below.
      components::dropdown(ui, id + ".choices")
          .position(cx, 43)
          .size(control, 36)
          .theme(colors)
          .accessibleName(o.name)
          .placeholder(current.empty() ? controlState : modeLabel(o, current))
          .disabled(!usable)
          .onOpenChange([&b, &o, y](bool open) {
            b.picker = open ? &o : nullptr;
            b.pickerY = y;
            b.menuScroll.set(0);
          })
          .build();
    }
  } else {
    // Reference entries and failed reads retain a read-only value field.
    ui.stack(id + ".readonly")
        .position(cx, 44)
        .size(control, 34)
        .disabled(true)
        .content([&] {
          components::input(ui, id + ".display")
              .size(control, 34)
              .theme(colors)
              .value(local.error.empty() ? local.current : local.error)
              .build();
        })
        .build();
  }
  if (pending || b.drafts.count(o.id))
    components::button(ui, id + ".undo")
        .position(cx, 83)
        .size(control, 28)
        .text(pending ? "撤销此项更改" : "放弃输入")
        .theme(colors, false)
        .onClick([&b, &cart, &o] {
          cart.remove(o.id);
          b.drafts.erase(o.id);
        })
        .build();
}
} // namespace
void optimizationView(eui::Ui &ui, felixx::Cart &cart, unsigned revision,
                      std::string &status, float x, float w, float h) {
  auto &b = ui.state<Browser>("options.browser");
  if (b.revision != revision) {
    b.refresh();
    b.revision = revision;
  }
  const float top = 118, rail = 112, left = x + rail + 14,
              width = w - rail - 14, available = h - top - 54;
  components::scrollView(ui, "categories")
      .position(x, top)
      .size(rail, available)
      .scrollbarWidth(3)
      .scrollbarGap(2)
      .bind(b.categoryScroll)
      .gap(4)
      .content([&](auto &p, float dw, float) {
        for (auto &cat : groups) {
          components::button(p, "group." + cat)
              .size(dw, 34)
              .theme(colors, b.category == cat)
              .text(cat)
              .onClick([&b, cat] {
                if (b.category == cat)
                  return;
                b.category = cat;
                b.search.set("");
                b.subgroup = 0;
                b.offset.set(0);
                b.picker = nullptr;
              })
              .build();
        }
      })
      .build();
  std::vector<std::string> subgroups;
  bool ungrouped = false;
  for (const auto &option : catalog()) {
    if (option.category != b.category)
      continue;
    if (option.subcategory.empty())
      ungrouped = true;
    else if (std::find(subgroups.begin(), subgroups.end(),
                       option.subcategory) == subgroups.end())
      subgroups.push_back(option.subcategory);
  }
  std::sort(subgroups.begin(), subgroups.end());
  const bool hasGroups = !subgroups.empty();
  if (ungrouped)
    subgroups.push_back("");
  const float groupWidth =
      hasGroups ? std::min(210.f, width * .32f) + 8.f : 0.f;
  if (hasGroups) {
    std::vector<std::string> labels{"全部子分类"};
    for (auto &subgroup : subgroups)
      labels.push_back(subgroup.empty() ? "未分组" : subgroup);
    components::dropdown(ui, "options.subgroups." + b.category)
        .position(left, top)
        .size(groupWidth - 8, 34)
        .theme(colors)
        .items(labels)
        .selected(b.subgroup)
        .itemHeight(26)
        .zIndex(12)
        .accessibleName("子分类")
        .onChange([&b](int index) {
          b.subgroup = index;
          b.offset.set(0);
          b.picker = nullptr;
        })
        .build();
  }
  components::input(ui, "options.search")
      .position(left + groupWidth, top)
      .size(width - groupWidth - 106, 34)
      .bind(b.search)
      .theme(colors)
      .placeholder("搜索当前分类")
      .build();
  components::button(ui, "options.refresh")
      .position(left + width - 98, top)
      .size(98, 34)
      .theme(colors, false)
      .text("重新读取")
      .onClick([&b] { b.refresh(); })
      .build();
  auto query = folded(b.search.get());
  if (query != b.lastQuery) {
    b.lastQuery = query;
    b.offset.set(0);
    b.picker = nullptr;
  }
  std::vector<const Option *> visible;
  for (auto &o : catalog()) {
    if (o.category != b.category ||
        (b.subgroup > 0 && o.subcategory != subgroups.at(b.subgroup - 1)))
      continue;
    if (query.empty() || folded(o.name).find(query) != std::string::npos ||
        folded(o.internalName).find(query) != std::string::npos ||
        folded(o.summary).find(query) != std::string::npos ||
        folded(o.driverId).find(query) != std::string::npos ||
        folded(o.subcategory).find(query) != std::string::npos)
      visible.push_back(&o);
  }
  const auto height = available - 45;
  const auto listId =
      "rows." + b.category + "." + std::to_string(b.subgroup) + "." + query;
  if (visible.empty())
    text(ui, "empty", "没有匹配的条目", left, top + 64, width, 40, 16, muted);
  components::virtualList(ui, listId)
      .position(left, top + 45)
      .size(width, height)
      .theme(colors)
      .rowHeight(126)
      .itemCount(visible.size())
      .overscanViewports(.15f)
      .bind(b.offset)
      .row([&](auto &pane, const std::string &, int64_t i, float rw, float) {
        row(pane, b, cart, *visible.at(i), rw, float(i) * 126 - b.offset.get(),
            height, status);
      })
      .build();
  if (auto o = b.picker) {
    auto modes = modesOf(*o);
    auto py =
        std::clamp(top + 45 + b.pickerY + 82, top, std::max(top, h - 285));
    float mw = std::min(320.f, width);
    ui.rect("choices.dismiss")
        .size(x + w, h)
        .color({0, 0, 0, 0})
        .zIndex(90)
        .onClick([&b] { b.picker = nullptr; })
        .build();
    ui.rect("choices.bg")
        .position(x + w - mw, py)
        .size(mw, 238)
        .radius(8)
        .color(colors.surface)
        .zIndex(91)
        .build();
    components::virtualList(ui, "choices." + o->id)
        .position(x + w - mw + 5, py + 4)
        .size(mw - 10, 230)
        .itemCount(modes.size())
        .rowHeight(34)
        .bind(b.menuScroll)
        .zIndex(92)
        .row([&](auto &pane, const std::string &key, int64_t i, float rw,
                 float) {
          auto m = modes.at(i);
          components::button(pane, key + ".value")
              .size(rw, 31)
              .theme(colors, false)
              .text(modeLabel(*o, m))
              .onClick([&b, &cart, o, m] {
                selectMode(cart, *o, m, b.cache.at(o->id));
                b.picker = nullptr;
              })
              .build();
        })
        .build();
  }
}
} // namespace app
