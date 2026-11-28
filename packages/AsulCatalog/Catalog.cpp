#include <windows.h>

#include "Catalog.h"
#include "SystemOptions.h"
#include "Power.h"
#include <algorithm>
#include <charconv>
#include <filesystem>
#include <ktmw32.h>
#include <set>
#include <stdexcept>
namespace felixx {
const std::vector<Option> &catalog() {
  static const std::vector<Option> data = {
#include "options.inc"
#include "optimizer_options.inc"
  };
  return data;
}
Selection choose(const Option &opt, const std::string &mode) {
  struct Op {
    const char *id, *mode, *path, *value, *type, *data;
  };
  static const Op ops[] = {
#include "operations.inc"
#include "optimizer_operations.inc"
  };
  static const auto index = [] {
    std::map<std::pair<std::string, std::string>, std::vector<const Op *>>
        result;
    for (auto &op : ops)
      result[{op.id, op.mode}].push_back(&op);
    return result;
  }();
  Selection item{opt.id, opt.name, mode, {}};
  if (!opt.reason.empty() && !mode.empty() &&
      mode.find(',') == std::string::npos &&
      ("," + opt.modes + ",").find("," + mode + ",") != std::string::npos) {
    item.referenceOnly = opt.reason;
    return item;
  }
  auto match = index.find({opt.id, mode});
  if (match != index.end())
    for (auto row : match->second) {
      auto &op = *row;
      item.targets.push_back(
          {op.path, op.value, op.type,
           std::string(op.data) == "~" ? Data{} : Data{op.data}});
    }
  if (item.targets.empty() && opt.editor == "input" &&
      mode.rfind("VALUE=", 0) == 0) {
    std::string digits = mode.substr(6);
    int base = 10;
    if (digits.rfind("0x", 0) == 0 || digits.rfind("0X", 0) == 0) {
      digits.erase(0, 2);
      base = 16;
    }
    uint64_t n{};
    auto r =
        std::from_chars(digits.data(), digits.data() + digits.size(), n, base);
    if (digits.empty() || r.ec != std::errc{} ||
        r.ptr != digits.data() + digits.size() || n > UINT32_MAX)
      throw std::invalid_argument(
          "请输入 32 位无符号整数（十进制或 0x 十六进制）");
    if (!opt.driverId.empty())
      item.targets.push_back(
          {"NVIDIA DRS", opt.driverId, "NVDRS", std::to_string(n)});
    else {
      auto defaults = choose(opt, "DEFAULT");
      if (defaults.targets.size() != 1 || defaults.targets[0].type != "REG")
        throw std::invalid_argument("该项不支持自定义数值");
      item.targets = defaults.targets;
      item.targets[0].desired = std::to_string(n);
    }
  }
  if (item.targets.empty())
    throw std::invalid_argument("此条目或模式没有可应用的操作");
  return item;
}
namespace {
std::wstring wide(const std::string &s) {
  return std::filesystem::u8path(s).wstring();
}
struct Key {
  HKEY h{};
  ~Key() {
    if (h)
      RegCloseKey(h);
  }
};
struct Tx {
  HANDLE h = CreateTransaction(nullptr, nullptr, 0, 0, 0, 0, nullptr);
  ~Tx() {
    if (h != INVALID_HANDLE_VALUE)
      CloseHandle(h);
  }
};
void check(LONG code) {
  if (code)
    throw std::runtime_error(
        "Windows 错误 " + std::to_string(code) +
        (code == ERROR_ACCESS_DENIED ? "（需要写入权限）" : ""));
}
bool missing(LONG code) {
  return code == ERROR_FILE_NOT_FOUND || code == ERROR_PATH_NOT_FOUND;
}
HKEY hive(const Target &t) {
  if (t.path.rfind("HKLM\\", 0) == 0)
    return HKEY_LOCAL_MACHINE;
  if (t.path.rfind("HKCU\\", 0) == 0)
    return HKEY_CURRENT_USER;
  throw std::invalid_argument("未知注册表根");
}
Data read(const Target &t, HANDLE tx) {
  Key key;
  auto path = wide(t.path.substr(5)), name = wide(t.name);
  auto access = KEY_QUERY_VALUE | KEY_WOW64_64KEY;
  auto code = tx ? RegOpenKeyTransactedW(hive(t), path.c_str(), 0, access,
                                         &key.h, tx, nullptr)
                 : RegOpenKeyExW(hive(t), path.c_str(), 0, access, &key.h);
  if (missing(code))
    return {};
  if (code == ERROR_ACCESS_DENIED)
    throw ReadDenied("缺少注册表读取权限：" + t.path);
  check(code);
  DWORD type = 0, size = 0;
  code = RegQueryValueExW(key.h, name.c_str(), nullptr, &type, nullptr, &size);
  if (missing(code))
    return {};
  check(code);
  if (t.type == "REG" && type == REG_DWORD && size >= 1 &&
      size <= sizeof(DWORD)) {
    // Some existing DWM values have type REG_DWORD but a one-byte payload.
    // The Windows DWORD representation is little endian. Zero-extend short
    // values.
    DWORD v{};
    check(RegQueryValueExW(key.h, name.c_str(), nullptr, &type,
                           reinterpret_cast<BYTE *>(&v), &size));
    return std::to_string(v);
  }
  if (t.type == "REG_BINARY" && type == REG_BINARY && size <= 65536) {
    std::vector<BYTE> v(size);
    check(
        RegQueryValueExW(key.h, name.c_str(), nullptr, &type, v.data(), &size));
    std::string hex;
    for (auto byte : v) {
      hex += "0123456789abcdef"[byte / 16];
      hex += "0123456789abcdef"[byte % 16];
    }
    return hex;
  }
  if (t.type == "REG_SZ" && type == REG_SZ && size % 2 == 0 && size <= 65536) {
    std::wstring v(size / 2 + 1, 0);
    check(RegQueryValueExW(key.h, name.c_str(), nullptr, &type,
                           reinterpret_cast<BYTE *>(v.data()), &size));
    while (!v.empty() && !v.back())
      v.pop_back();
    return std::filesystem::path(v).u8string();
  }
  throw std::runtime_error("注册表值类型不匹配：" + t.name);
}
void write(const Target &t, HANDLE tx) {
  Key key;
  auto path = wide(t.path.substr(5)), name = wide(t.name);
  check(RegCreateKeyTransactedW(hive(t), path.c_str(), 0, nullptr, 0,
                                KEY_SET_VALUE | KEY_WOW64_64KEY, nullptr,
                                &key.h, nullptr, tx, nullptr));
  if (!t.desired) {
    check(RegDeleteValueW(key.h, name.c_str()));
    return;
  }
  if (t.type == "REG") {
    DWORD v = std::stoul(*t.desired);
    check(RegSetValueExW(key.h, name.c_str(), 0, REG_DWORD,
                         reinterpret_cast<BYTE *>(&v), 4));
  } else if (t.type == "REG_BINARY") {
    std::vector<BYTE> v;
    for (size_t i = 0; i < t.desired->size(); i += 2)
      v.push_back(
          static_cast<BYTE>(std::stoul(t.desired->substr(i, 2), nullptr, 16)));
    check(RegSetValueExW(key.h, name.c_str(), 0, REG_BINARY, v.data(),
                         DWORD(v.size())));
  } else {
    auto v = wide(*t.desired);
    check(RegSetValueExW(key.h, name.c_str(), 0, REG_SZ,
                         reinterpret_cast<const BYTE *>(v.c_str()),
                         DWORD(2 * (v.size() + 1))));
  }
}
struct Less {
  bool operator()(const std::wstring &a, const std::wstring &b) const {
    return CompareStringOrdinal(a.data(), int(a.size()), b.data(),
                                int(b.size()), TRUE) == CSTR_LESS_THAN;
  }
};
} // namespace
Data readTarget(const Target &t) {
  return isSystemOption(t) ? readSystemOption(t) : read(t, nullptr);
}
void Cart::put(Selection s) {
  s.revision = ++revision_;
  items_.insert_or_assign(s.id, s);
}
void Cart::remove(const std::string &id) { items_.erase(id); }
Ticket Cart::review(Reader reader) const {
  Ticket t;
  std::map<std::wstring, Target, Less> unique;
  for (auto &pair : items_) {
    t.items.push_back(pair.second);
    for (auto &op : pair.second.targets) {
      auto id = wide(op.path) + L"\n" + wide(op.name);
      auto [it, added] = unique.emplace(id, op);
      if (!added &&
          (it->second.desired != op.desired || it->second.type != op.type))
        throw std::runtime_error("选项冲突，请调整购物车：" + op.name);
    }
  }
  std::set<std::wstring, Less> missingTasks;
  for (auto &pair : unique) {
    Delta delta{pair.second, reader(pair.second)};
    if (delta.missingTask())
      missingTasks.insert(pair.first);
    t.changes.push_back(std::move(delta));
  }
  for (auto &item : t.items)
    if (!item.targets.empty() &&
        std::all_of(item.targets.begin(), item.targets.end(), [&](auto &op) {
          return op.type == "TASK" &&
                 missingTasks.count(wide(op.path) + L"\n" + wide(op.name));
        }))
      throw Unavailable(item.title + "：本机未安装对应计划任务");
  return t;
}
void Cart::confirm(const Ticket &t, bool simulate) {
  if (!simulate)
    for (const auto &item : t.items)
      if (!item.referenceOnly.empty())
        throw std::runtime_error("请先移出仅供预演的选项：" + item.title);
  // Keep the review snapshot immutable. Skip applying a superseded snapshot.
  for (auto &item : t.items) {
    auto it = items_.find(item.id);
    if (it == items_.end() || it->second.revision != item.revision)
      throw std::runtime_error("已核对的选项发生变更，请重新打开核对窗口。");
  }
  for (auto &d : t.changes)
    if (readTarget(d.target) != d.before)
      throw std::runtime_error("当前值发生变更，请重新核对：" + d.target.name);
  if (!simulate) {
    Tx tx;
    if (tx.h == INVALID_HANDLE_VALUE)
      check(GetLastError());
    std::vector<const Delta *> applied;
    applied.reserve(t.changes.size());
    try {
      for (auto &d : t.changes) {
        if (isSystemOption(d.target))
          continue;
        if (read(d.target, tx.h) != d.before)
          throw std::runtime_error("策略已改变：" + d.target.name);
        if (d.before != d.target.desired)
          write(d.target, tx.h);
      }
      for (auto &d : t.changes) {
        if (d.missingTask() || !isSystemOption(d.target) ||
            effective(d.target, d.before) == d.target.desired)
          continue;
        if (readSystemOption(d.target) != d.before)
          throw std::runtime_error("系统选项已改变：" + d.target.name);
        writeSystemOption(d.target, d.target.desired);
        applied.push_back(&d);
      }
      refreshActivePower(applied);
      if (!CommitTransaction(tx.h))
        check(GetLastError());
    } catch (const std::exception &e) {
      std::string message = e.what();
      for (auto it = applied.rbegin(); it != applied.rend(); ++it) {
        auto &d = **it;
        try {
          if (effective(d.target, readSystemOption(d.target)) !=
              d.target.desired)
            throw std::runtime_error("值已改变");
          writeSystemOption(d.target, d.before);
        } catch (const std::exception &ex) {
          message += "；回滚失败：" + d.target.name + " " + ex.what();
        }
      }
      try { refreshActivePower(applied); }
      catch (const std::exception &ex) { message += std::string("；重新加载电源计划失败：") + ex.what(); }
      throw std::runtime_error(message);
    }
  }
  for (auto &item : t.items)
    items_.erase(item.id);
}
} // namespace felixx
