#include "Catalog.h"
#include <algorithm>
#include <sstream>
namespace felixx {
namespace {
std::vector<std::string> split(const std::string &text, char delimiter) {
  std::istringstream stream(text);
  std::string word;
  std::vector<std::string> result;
  while (std::getline(stream, word, delimiter))
    result.push_back(word);
  return result;
}
} // namespace
std::vector<std::string> modesOf(const Option &o) {
  return split(o.modes, ',');
}
std::string modeLabel(const Option &o, const std::string &mode) {
  if (!o.labels.empty()) {
    auto modes = modesOf(o), labels = split(o.labels, '\n');
    auto i = std::find(modes.begin(), modes.end(), mode) - modes.begin();
    if (i < labels.size())
      return labels[i];
  }
  static const std::map<std::string, std::string> names = {
      {"ON", "开启"},     {"OFF", "关闭"},      {"DEFAULT", "默认"},
      {"BEST", "最佳"},   {"OPTIMAL", "优化"},  {"AUTO", "自动"},
      {"MANUAL", "手动"}, {"DISABLED", "禁用"}, {"ACTIVATE", "启用此方案"},
      {"SELECT", "清理"}};
  auto it = names.find(mode);
  return it == names.end() ? mode : it->second;
}
Data effective(const Target &t, Data value) {
  if (t.type == "NVDRS" && value) {
    auto pos = value->find('/');
    if (pos != std::string::npos)
      return value->substr(pos + 1);
  }
  return value;
}
OptionState inspect(const Option &o, Reader reader) {
  OptionState state;
  std::map<std::pair<std::string, std::string>, Data> current;
  auto probe = [&](const Target &t) {
    auto [it, fresh] = current.try_emplace({t.path, t.name});
    if (fresh) {
      it->second = effective(t, reader(t));
      if (t.type == "TASK" && !it->second)
        ++state.missingTasks;
    }
    return it->second;
  };
  try {
    if (!o.reason.empty()) {
      struct Probe {
        const char *id, *path, *name, *type;
      };
      static const Probe probes[] = {
#include "probes.inc"
      };
      for (auto &p : probes)
        if (o.id == p.id)
          probe({p.path, p.name, p.type, {}});
      if (o.category == "服务")
        probe({"Windows 服务", o.name, "SERVICE", {}});
    } else {
      auto modes = modesOf(o);
      if (modes.empty() && o.editor == "input")
        modes = {"VALUE=0"};
      for (auto &m : modes) {
        auto plan = choose(o, m);
        bool matches = true, present = false;
        for (auto &t : plan.targets) {
          auto value = probe(t);
          if (t.type == "TASK" && !value)
            continue;
          present = true;
          if (value != t.desired)
            matches = false;
        }
        if (present && matches)
          state.matching.push_back(m);
      }
    }
    if (state.missingTasks && state.missingTasks == current.size())
      throw Unavailable("本机未安装此计划任务");
    if (current.size() == 1)
      state.raw = current.begin()->second.value_or("");
    if (o.editor == "input" && !current.empty())
      state.current = state.raw.empty() ? "未配置" : state.raw;
    else if (!state.matching.empty()) {
      // Controls and the current-value label must agree when modes are aliases.
      const char *preferred = o.editor == "toggle" ? "ON" : "DEFAULT";
      if (o.editor == "toggle" &&
          std::find(state.matching.begin(), state.matching.end(), preferred) ==
              state.matching.end())
        preferred = "OFF";
      auto i =
          std::find(state.matching.begin(), state.matching.end(), preferred);
      if (i != state.matching.end())
        std::rotate(state.matching.begin(), i, i + 1);

      state.current = modeLabel(o, state.matching.front());
    } else if (current.size() == 1) {
      state.current = current.begin()->second.value_or("未配置");
      if (o.category == "服务") {
        static const std::map<std::string, std::string> serviceModes = {
            {"0", "引导启动"},
            {"1", "系统启动"},
            {"2", "自动"},
            {"3", "手动"},
            {"4", "禁用"}};
        auto i = serviceModes.find(state.raw);
        if (i != serviceModes.end())
          state.current = i->second;
      }
    } else if (current.empty())
      state.current = o.category == "清理" ? "按需执行" : o.reason;
    else {
      bool missing = std::all_of(current.begin(), current.end(),
                                 [](auto &v) { return !v.second; });
      state.current = missing ? "未配置" : "混合配置";
    }
  } catch (const Unavailable &e) {
    state.error = state.current = e.what();
  } catch (const ReadDenied &e) {
    state.error = e.what();
    state.current = "读取权限不足";
  } catch (const std::exception &e) {
    state.error = e.what();
    state.current = "无法读取";
  }
  return state;
}
} // namespace felixx
