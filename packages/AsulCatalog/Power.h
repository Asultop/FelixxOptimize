#pragma once
#include "Catalog.h"
#include <cstdint>
namespace felixx {
struct PowerPlan {
  std::string id, name;
  bool active;
};
struct PowerField {
  std::string id, title, unit;
  uint32_t maximum;
};
std::vector<PowerPlan> powerPlans();
const std::vector<PowerField> &powerFields();
Selection activatePlan(const PowerPlan &);
Target powerTarget(const std::string &plan, const PowerField &,
                   const std::string &supply);
Selection editPower(const PowerPlan &, const PowerField &,
                    const std::string &supply, const std::string &value);
Data readPower(const Target &);
void writePower(const Target &, const Data &);
void refreshActivePower(const std::vector<const Delta *> &applied);
} // namespace felixx
