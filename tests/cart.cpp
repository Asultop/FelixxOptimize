#include "Catalog.h"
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
      require(!choose(e, e.modes.substr(0, e.modes.find(','))).targets.empty());
    }
  }
  require(services == 740 && addons == 7 && all.size() == 960);
  std::cout << enabled << " actionable catalog entries\n";
  const Option &hags = *std::find_if(
      all.begin(), all.end(), [](auto &e) { return e.id == "基础/HAGS"; });
  auto on = choose(hags, "ON"), off = choose(hags, "OFF");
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
