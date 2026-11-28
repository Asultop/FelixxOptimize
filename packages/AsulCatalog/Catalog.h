#pragma once
#include <map>
#include <optional>
#include <string>
#include <vector>
namespace felixx {
struct Option {
  std::string id, category, name, detail, modes, reason;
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
class Cart {
public:
  void put(Selection item);
  void remove(const std::string &id);
  const std::map<std::string, Selection> &items() const { return items_; }
  Ticket review() const;
  void confirm(const Ticket &, bool simulate);

private:
  unsigned revision_{};
  std::map<std::string, Selection> items_;
};
Data readTarget(const Target &);
} // namespace felixx
