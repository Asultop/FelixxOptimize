#include "Catalog.h"
#include "Power.h"
#include <algorithm>
#include <iostream>
#include <set>
#include <stdexcept>
using namespace felixx;
void require(bool ok) {
  if (!ok)
    throw std::runtime_error("Unexpected cart state");
}
int main() {
  const auto &all = catalog();
  std::set<std::string> ids;
  int services = 0, addons = 0, enabled = 0;
  for (auto &e : all) {
    require(ids.insert(e.id).second);
    services += e.category == "服务";
    addons += e.category == "PRO 功能";
    if (e.reason.empty()) {
      enabled++;
      require(!choose(e, e.modes.empty() ? "VALUE=0"
                                         : e.modes.substr(0, e.modes.find(',')))
                   .targets.empty());
    }
  }
  require(services == 740 && addons == 7 && all.size() == 1102);
  std::cout << enabled << " actionable catalog entries\n";
  const Option &hags = *std::find_if(
      all.begin(), all.end(), [](auto &e) { return e.id == "基础/HAGS"; });
  auto on = choose(hags, "ON"), off = choose(hags, "OFF");
  auto option = [&](const std::string &id) -> const Option & {
    auto i = std::find_if(all.begin(), all.end(),
                          [&](auto &o) { return o.id == id; });
    require(i != all.end());
    return *i;
  };
  require(hags.subcategory == "游戏与图形" && hags.internalName == "HAGS");
  const auto &game = option("Optimizer/EnableGamingMode");
  Cart overlapping;
  overlapping.put(choose(game, "ON"));
  overlapping.put(choose(hags, "ON"));
  auto fixture = [](const Target &) -> Data { return {}; };
  require(overlapping.review(fixture).changes.size() == 4);
  overlapping.put(choose(hags, "OFF"));
  bool collision = false;
  try {
    overlapping.review(fixture);
  } catch (const std::runtime_error &) {
    collision = true;
  }
  require(collision);
  const std::string balanced = "{381b4222-f694-41f0-9685-ff5bb260df2e}";
  PowerPlan plan{balanced, "平衡", true};
  auto active = activatePlan(plan).targets.front();
  auto old = choose(option("电源管理/平衡"), "ACTIVATE").targets.front();
  require(active.path == old.path && active.name == old.name &&
          active.desired == old.desired);
  Cart supplies;
  for (auto supply : {"AC", "DC"})
    supplies.put(editPower(plan, powerFields().front(), supply, "75"));
  require(supplies.review(fixture).changes.size() == 2);
  for (auto invalid : {"", "-1", "101", "3x", "4294967296"}) {
    bool rejected = false;
    try {
      editPower(plan, powerFields().front(), "AC", invalid);
    } catch (const std::invalid_argument &) {
      rejected = true;
    }
    require(rejected);
  }
  int grouped = 0, fileCleaners = 0, customCleaners = 0;
  for (const auto &entry : all) {
    grouped += entry.category != "Optimizer" && !entry.subcategory.empty();
    if (entry.category != "清理")
      continue;
    require(!choose(entry, "SELECT").referenceOnly.empty());
    if (entry.function.find("\n目录\n") != std::string::npos)
      ++fileCleaners;
    else
      ++customCleaners;
    if (entry.internalName == "TempFiles") {
      require(entry.function.find("最短文件年龄（天）：1") !=
              std::string::npos);
      require(entry.function.find("排除：%TEMP%") != std::string::npos);
    }
  }
  require(grouped == 311 && fileCleaners == 21 && customCleaners == 3);
  auto &ntfs = option("注册表/NTFS最后访问更新时间");
  require(choose(ntfs, "OFF").targets.at(0).desired == Data{"2147483649"});
  require(choose(ntfs, "ON").targets.at(0).desired == Data{"2147483650"});
  auto &hdd = option("任务/与 HDD 相关的任务");
  auto selection = choose(hdd, "OFF");
  std::string present = selection.targets.front().name;
  Reader partial = [&](const Target &t) -> Data {
    return t.name == present ? Data{"Enable"} : Data{};
  };
  auto partialState = inspect(hdd, partial);
  require(partialState.error.empty() &&
          partialState.missingTasks + 1 == selection.targets.size());
  require(std::find(partialState.matching.begin(), partialState.matching.end(),
                    "ON") != partialState.matching.end());
  Cart taskCart;
  taskCart.put(selection);
  auto taskTicket = taskCart.review(partial);
  require(std::count_if(taskTicket.changes.begin(), taskTicket.changes.end(),
                        [](auto &d) { return !d.missingTask(); }) == 1);
  auto absentTask = [](const Target &) -> Data { return {}; };
  require(!inspect(hdd, absentTask).error.empty());
  bool unavailable = false;
  try {
    taskCart.review(absentTask);
  } catch (const Unavailable &) {
    unavailable = true;
  }
  require(unavailable);
  auto onState = inspect(hags, [](const Target &) -> Data { return "2"; });
  require(onState.current == "开启" && onState.matching.front() == "ON");
  auto missing = inspect(hags, [](const Target &) -> Data { return {}; });
  require(missing.current == "未配置" && missing.matching.empty());
  auto failed = inspect(
      hags, [](const Target &) -> Data { throw std::runtime_error("denied"); });
  require(!failed.error.empty());
  auto &input = option("占位/KeyboardDataQueueSize");
  require(input.editor == "input" &&
          choose(input, "VALUE=0x64").targets.front().desired == Data{"100"});
  for (auto bad : {"VALUE=-1", "VALUE=4294967296", "VALUE=1xyz", "VALUE="}) {
    bool rejected = false;
    try {
      choose(input, bad);
    } catch (const std::invalid_argument &) {
      rejected = true;
    }
    require(rejected);
  }
  auto &delay = option("自定义/上下文菜单出现的延迟");
  require(choose(delay, "DEFAULT").targets.at(0).desired == Data{"400"});
  auto &gpu = option("NVIDIA/CUDA - 强制P2状态");
  require(gpu.editor == "toggle" && inspect(gpu, [](const Target &) -> Data {
                                      return "default/0";
                                    }).current == "关闭");
  require(option("NVIDIA/RTX HDR - 中灰色").editor == "input");
  require(!option("基础/OneDrive").summary.empty());
  for (auto &o : all)
    require(!o.name.empty() && !o.detail.empty() && !o.function.empty());
  Cart c;
  c.put(on);
  auto first = c.review();
  require(first.changes.size() == 1 &&
          first.changes[0].target.desired == Data{"2"});
  c.put(off);
  bool stale = false;
  try {
    c.confirm(first, true);
  } catch (const std::exception &) {
    stale = true;
  }
  require(stale);
  auto current = c.review();
  auto unrelated = on;
  unrelated.id = "other";
  c.put(unrelated);
  bool conflict = false;
  try {
    c.review();
  } catch (const std::exception &) {
    conflict = true;
  }
  require(conflict);
  c.confirm(current, true);
  require(c.items().size() == 1 && c.items().count("other"));
  c.remove("other");
  require(c.items().empty());
  return 0;
}
