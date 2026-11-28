#pragma once
#include <functional>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>
namespace felixx {
struct Option {
  std::string id, category, name, detail, modes, reason, editor, summary, icon,
      function, labels, driverId, subcategory, internalName;
};
const std::vector<Option> &catalog();
using Data = std::optional<std::string>;
struct Target {
  std::string path, name, type;
  Data desired;
};
struct Delta {
  Target target;
  Data before;
  bool missingTask() const { return target.type == "TASK" && !before; }
};
struct Selection {
  std::string id, title, mode;
  std::vector<Target> targets;
  unsigned revision{};
  std::string referenceOnly;
};
struct Ticket {
  std::vector<Selection> items;
  std::vector<Delta> changes;
};
Selection choose(const Option &, const std::string &mode);
// A component absent from this Windows installation or graphics driver.
struct Unavailable : std::runtime_error {
  using std::runtime_error::runtime_error;
};
struct ReadDenied : std::runtime_error {
  using std::runtime_error::runtime_error;
};
struct OptionState {
  std::string current, raw, error;
  unsigned missingTasks = 0;
  std::vector<std::string> matching;
};
using Reader = std::function<Data(const Target &)>;
Data readTarget(const Target &);
OptionState inspect(const Option &, Reader reader = readTarget);
std::vector<std::string> modesOf(const Option &);
std::string modeLabel(const Option &, const std::string &mode);
Data effective(const Target &, Data);
class Cart {
public:
  void put(Selection item);
  void remove(const std::string &id);
  const std::map<std::string, Selection> &items() const { return items_; }
  Ticket review(Reader reader = readTarget) const;
  void confirm(const Ticket &, bool simulate);

private:
  unsigned revision_{};
  std::map<std::string, Selection> items_;
};
} // namespace felixx
