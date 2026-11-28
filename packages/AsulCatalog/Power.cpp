#include "Power.h"
#include <AsulPowerSettingsApi/PowerSettingsManager.h>
#include <algorithm>
#include <cctype>
#include <charconv>
namespace felixx {
namespace {
using namespace asul;
struct Definition {
  PowerField field;
  Guid group, setting;
};
const Definition definitions[] = {
    {{"cpu-maximum", "最高处理器状态", "%", 100},
     PowerSubgroupGuids::PROCESSOR,
     PowerSettingGuids::MAX_PROCESSOR_STATE},
    {{"display-idle", "闲置后关闭显示器", "秒", UINT32_MAX},
     PowerSubgroupGuids::DISPLAY,
     PowerSettingGuids::TURNOFF_DISPLAY},
    {{"sleep-idle", "闲置后进入睡眠", "秒", UINT32_MAX},
     PowerSubgroupGuids::SLEEP,
     PowerSettingGuids::SLEEP_AFTER},
    {{"hibernate-idle", "闲置后进入休眠", "秒", UINT32_MAX},
     PowerSubgroupGuids::SLEEP,
     PowerSettingGuids::HIBERNATE_AFTER}};
void checked(std::error_code ec) {
  if (ec)
    throw std::runtime_error("无法访问电源配置（Windows " +
                             std::to_string(ec.value()) + "）");
}
Guid guid(const std::string &text) {
  bool ok;
  auto result = Guid::fromString(text, ok);
  if (!ok)
    throw std::invalid_argument("无效的电源计划 GUID");
  return result;
}
std::string id(Guid g) {
  auto text = g.toString();
  std::transform(text.begin(), text.end(), text.begin(),
                 [](unsigned char c) { return char(std::tolower(c)); });
  return text;
}
const Definition &definition(const std::string &name) {
  for (auto &d : definitions)
    if (d.field.id == name)
      return d;
  throw std::invalid_argument("未知电源设置");
}
uint32_t number(const std::string &text, const PowerField &field) {
  uint32_t n{};
  auto end = text.data() + text.size();
  auto parsed = std::from_chars(text.data(), end, n);
  if (parsed.ec != std::errc{} || parsed.ptr != end || n > field.maximum)
    throw std::invalid_argument("请输入 0 至 " + std::to_string(field.maximum) +
                                " 的整数");
  return n;
}
struct Address {
  Guid plan;
  const Definition &setting;
  bool ac;
};
Address address(const Target &t) {
  if (t.name != "AC" && t.name != "DC")
    throw std::invalid_argument("请选择 AC 或 DC");
  auto sep = t.path.find('/');
  if (sep == std::string::npos)
    throw std::invalid_argument("缺少电源设置");
  return {guid(t.path.substr(0, sep)), definition(t.path.substr(sep + 1)),
          t.name == "AC"};
}
} // namespace
std::vector<PowerPlan> powerPlans() {
  asul::PowerSettingsManager sdk;
  std::error_code ec;
  auto active = sdk.getActiveScheme(ec);
  checked(ec);
  auto schemes = sdk.enumerateSchemes(ec);
  checked(ec);
  std::vector<PowerPlan> plans;
  for (auto &p : schemes)
    plans.push_back(
        {id(p.guid), p.name.empty() ? id(p.guid) : p.name, p.guid == active});
  return plans;
}
const std::vector<PowerField> &powerFields() {
  static const auto fields = [] {
    std::vector<PowerField> result;
    for (auto &d : definitions)
      result.push_back(d.field);
    return result;
  }();
  return fields;
}
Selection activatePlan(const PowerPlan &p) {
  return {"power/active",
          "活动电源计划",
          p.name,
          {{"Windows 电源管理", "活动方案", "POWER", id(guid(p.id))}}};
}
Target powerTarget(const std::string &plan, const PowerField &f,
                   const std::string &supply) {
  Target t{id(guid(plan)) + "/" + f.id, supply, "POWER_VALUE", {}};
  address(t);
  return t;
}
Selection editPower(const PowerPlan &p, const PowerField &f,
                    const std::string &supply, const std::string &value) {
  auto t = powerTarget(p.id, f, supply);
  t.desired = std::to_string(number(value, f));
  return {"power/" + t.path + "/" + supply,
          p.name + " · " + f.title + "（" + (supply == "AC" ? "接电" : "电池") +
              "，" + f.unit + "）",
          *t.desired,
          {t}};
}
Data readPower(const Target &t) {
  asul::PowerSettingsManager sdk;
  std::error_code ec;
  if (t.type == "POWER") {
    auto g = sdk.getActiveScheme(ec);
    checked(ec);
    return id(g);
  }
  auto a = address(t);
  uint32_t value{};
  if (a.ac)
    sdk.readACValueIndex(a.plan, a.setting.group, a.setting.setting, value, ec);
  else
    sdk.readDCValueIndex(a.plan, a.setting.group, a.setting.setting, value, ec);
  checked(ec);
  return std::to_string(value);
}
void writePower(const Target &t, const Data &value) {
  if (!value)
    throw std::invalid_argument("缺少电源设置值");
  asul::PowerSettingsManager sdk;
  std::error_code ec;
  if (t.type == "POWER")
    sdk.setActiveScheme(guid(*value), ec);
  else {
    auto a = address(t);
    auto n = number(*value, a.setting.field);
    if (a.ac)
      sdk.writeACValueIndex(a.plan, a.setting.group, a.setting.setting, n, ec);
    else
      sdk.writeDCValueIndex(a.plan, a.setting.group, a.setting.setting, n, ec);
  }
  checked(ec);
}
void refreshActivePower(const std::vector<const Delta *> &applied) {
  if (std::none_of(applied.begin(), applied.end(),
                   [](auto d) { return d->target.type == "POWER_VALUE"; }))
    return;
  asul::PowerSettingsManager sdk;
  std::error_code ec;
  auto active = sdk.getActiveScheme(ec);
  checked(ec);
  for (auto d : applied)
    if (d->target.type == "POWER_VALUE" && address(d->target).plan == active) {
      sdk.setActiveScheme(active, ec);
      checked(ec);
      return;
    }
}
} // namespace felixx
