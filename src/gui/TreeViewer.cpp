// A scrollable registry hierarchy on the left and one editable DWORD on the
// right. Selection reads one value. Only an explicit confirmation submits a
// change.
#include "TreeViewer.h"
#include <AsulRegistryManager/PerfOptions.h>
#include <algorithm>
#include <filesystem>
#include <map>
#include <set>
#include <sstream>
#include <variant>
#include <windows.h>
namespace app {
namespace {
using namespace asul;
using Target = std::variant<Setting, PerfTarget>;
struct KeyLess {
  bool operator()(const std::string &left, const std::string &right) const {
    return CompareStringOrdinal(std::filesystem::u8path(left).c_str(), -1,
                                std::filesystem::u8path(right).c_str(), -1,
                                TRUE) == CSTR_LESS_THAN;
  }
};
struct Node {
  std::map<std::string, Node, KeyLess> children;
  std::optional<Target> target;
};
struct TreeViewer {
  Node root;
  std::set<std::string, KeyLess> expanded;
  std::optional<Target> selected;
  std::string selectedPath, status;
  eui::Signal<float> offset{0};
  eui::Signal<std::string> image;
  Value current, desired;
  bool readable = false;
  const std::string base = "计算机\\HKEY_LOCAL_MACHINE\\";
  TreeViewer() { refresh(); }
  void insert(const std::string &path, Target target, bool reveal = false) {
    std::istringstream in(path);
    std::string part, full;
    auto *node = &root;
    while (std::getline(in, part, '\\')) {
      if (reveal && !full.empty())
        expanded.insert(full);
      full += (full.empty() ? "" : "\\") + part;
      node = &node->children[part];
    }
    node->target = std::move(target);
  }
  void addImage(const std::string &name, bool reveal) {
    auto path = base + perfKey(name);
    for (auto field : {PerfField::CpuPriorityClass, PerfField::IoPriority})
      insert(path + "\\" + fieldName(field), PerfTarget{name, field}, reveal);
  }
  void refresh() {
    root = {};
    selected.reset();
    readable = false;
    offset.set(0);
    for (auto s : list()) {
      const auto &e = describe(s);
      insert(base + e.key + "\\" + e.name, s);
    }
    try {
      auto images = scanImages();
      for (const auto &name : images)
        addImage(name, false);
      status = "扫描到 " + std::to_string(images.size()) + " 个程序项";
    } catch (const std::exception &e) {
      status = e.what();
    }
    expanded.insert("计算机");
    expanded.insert("计算机\\HKEY_LOCAL_MACHINE");
    expanded.insert(base + "SOFTWARE");
  }
  void select(Target t, const std::string &path) {
    selected = t;
    selectedPath = path;
    readable = false;
    try {
      if (auto s = std::get_if<Setting>(&t))
        current = RegistryManager(windowsStore()).get(*s);
      else
        current = readPerf(std::get<PerfTarget>(t));
      desired = current;
      readable = true;
      status.clear();
    } catch (const std::exception &e) {
      status = e.what();
    }
  }
  void stageImage() {
    try {
      auto name = image.get();
      addImage(name, true);
      select(PerfTarget{name, PerfField::CpuPriorityClass},
             base + perfKey(name) + "\\CpuPriorityClass");
    } catch (const std::exception &e) {
      status = e.what();
    }
  }
  void save(bool readOnly) {
    if (readOnly || !readable || !selected || desired == current)
      return;
    try {
      if (auto s = std::get_if<Setting>(&*selected))
        RegistryManager(windowsStore()).applyPreview({{*s, current, desired}});
      else
        applyPerf({std::get<PerfTarget>(*selected), current, desired});
      current = desired;
      status = "已保存";
    } catch (const std::exception &e) {
      readable = false;
      status = e.what();
    }
  }
  void rows(eui::Ui &ui, const Node &parent, const std::string &prefix,
            int depth, float width) {
    auto theme = components::theme::light();
    for (const auto &[label, node] : parent.children) {
      auto path = prefix.empty() ? label : prefix + "\\" + label;
      bool open = expanded.count(path) > 0;
      bool active = node.target && selected && !KeyLess{}(selectedPath, path) &&
                    !KeyLess{}(path, selectedPath);
      auto key = "tree." + path;
      float inset = 8.f + depth * 10.f;
      ui.stack(key)
          .size(width, 30)
          .content([&] {
            ui.rect(key + ".row")
                .size(width, 30)
                .color(active ? theme.surfaceActive : theme.surface)
                .onClick([this, path, target = node.target] {
                  if (target)
                    select(*target, path);
                  else if (!expanded.erase(path))
                    expanded.insert(path);
                })
                .build();
            ui.text(key + ".label")
                .position(inset, 5)
                .size(width - inset, 24)
                .text((node.target ? "   "
                       : open      ? "▾  "
                                   : "▸  ") +
                      label)
                .fontSize(14)
                .color(theme.text)
                .build();
          })
          .build();
      if (open && !node.children.empty())
        rows(ui, node, path, depth + 1, width);
    }
  }
};
} // namespace
void composeRegistryTree(eui::Ui &ui, const eui::Screen &screen,
                         bool readOnly) {
  auto &tree = ui.state<TreeViewer>("registry.viewer");
  auto theme = components::theme::light();
  float left = (screen.width - 72) * .49f, right = left + 48,
        w = screen.width - right - 24;
  auto text = [&](std::string id, std::string label, float x, float y,
                  float width, float height, float size) {
    ui.text("viewer." + id)
        .position(x, y)
        .size(width, height)
        .text(label)
        .maxWidth(width)
        .wrap(true)
        .fontSize(size)
        .color(theme.text)
        .build();
  };
  text("title", "注册表树", 24, 92, left, 32, 22);
  components::button(ui, "tree.scan")
      .position(24, 136)
      .size(106, 36)
      .text("重新扫描")
      .theme(theme, false)
      .onClick([&tree] { tree.refresh(); })
      .build();
  components::input(ui, "tree.image")
      .position(142, 136)
      .size(screen.width - 292, 36)
      .theme(theme)
      .bind(tree.image)
      .placeholder("程序文件名，例如 example.exe")
      .build();
  components::button(ui, "tree.add")
      .position(screen.width - 138, 136)
      .size(114, 36)
      .text("添加程序项")
      .theme(theme, false)
      .onClick([&tree] { tree.stageImage(); })
      .build();
  components::scrollView(ui, "tree.scroll")
      .position(24, 190)
      .size(left, screen.height - 268)
      .theme(theme)
      .bind(tree.offset)
      .content([&tree](auto &pane, float width, float) {
        tree.rows(pane, tree.root, "", 0, width);
      })
      .build();
  if (!tree.selected)
    text("empty", "展开左侧键，选择要查看或修改的值。", right, 200, w, 90, 16);
  else {
    const std::vector<Choice> *choices;
    std::string title, detail;
    if (auto s = std::get_if<Setting>(&*tree.selected)) {
      const auto &e = describe(*s);
      choices = &e.choices;
      title = e.displayName;
      detail = e.detail;
    } else {
      auto field = std::get<PerfTarget>(*tree.selected).field;
      choices = &perfChoices(field);
      title = fieldName(field);
      detail = field == PerfField::CpuPriorityClass
                   ? "新进程的 CPU 调度优先级。实时优先级可能使桌面失去响应。"
                   : "新进程的磁盘 I/O 调度优先级。";
    }
    text("name", title, right, 192, w, 34, 21);
    text("path", tree.selectedPath, right, 230, w, 100, 14);
    text("detail", detail, right, 334, w, 64, 15);
    if (tree.readable) {
      auto show = [&](Value v) {
        if (!v)
          return std::string("未配置");
        for (const auto &c : *choices)
          if (c.value == *v)
            return std::to_string(*v) + " · " + c.label;
        return std::to_string(*v);
      };
      text("current", "当前值    " + show(tree.current), right, 406, w, 30, 16);
      std::vector<std::string> labels = {"恢复未配置"};
      std::vector<Value> values = {std::nullopt};
      for (const auto &c : *choices) {
        labels.push_back(show(c.value));
        values.push_back(c.value);
      }
      int index = 0;
      if (auto it = std::find(values.begin(), values.end(), tree.desired);
          it != values.end())
        index = static_cast<int>(it - values.begin());
      else {
        index = static_cast<int>(values.size());
        labels.push_back(show(tree.desired) + " · 已有值");
        values.push_back(tree.desired);
      }
      text("target", "目标值", right, 447, w, 24, 15);
      components::dropdown(ui, "tree.desired")
          .position(right, 476)
          .size(w, 36)
          .items(labels)
          .openUp(true)
          .theme(theme)
          .selected(index)
          .onChange([&tree, values](int i) { tree.desired = values.at(i); })
          .build();
      components::button(ui, "tree.apply")
          .position(right, screen.height - 124)
          .size(w, 38)
          .theme(theme)
          .text(readOnly ? "仅预演模式" : "确认应用")
          .disabled(readOnly || tree.desired == tree.current)
          .onClick([&tree, readOnly] { tree.save(readOnly); })
          .build();
    }
  }
  text("status", tree.status, 24, screen.height - 65, screen.width - 48, 55,
       14);
}
} // namespace app
