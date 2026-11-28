#include "Catalog.h"
#include "Guides.h"
#include "Power.h"
#include "Profiles.h"
#include <AsulRegistryManager/Cli.h>
#include <algorithm>
#include <filesystem>
#include <iostream>
#include <sstream>
#include <windows.h>
namespace {
std::string quote(const std::string &s) {
  std::ostringstream o;
  o << '"';
  const char hex[] = "0123456789abcdef";
  for (unsigned char c : s) {
    if (c == '"' || c == '\\')
      o << '\\' << c;
    else if (c < 32)
      o << "\\u00" << hex[c / 16] << hex[c % 16];
    else
      o << c;
  }
  o << '"';
  return o.str();
}
std::string value(const felixx::Data &d) { return d ? quote(*d) : "null"; }
void print(const std::string &text) {
  DWORD mode;
  auto out = GetStdHandle(STD_OUTPUT_HANDLE);
  if (GetConsoleMode(out, &mode)) {
    auto w = std::filesystem::u8path(text).wstring();
    DWORD n;
    WriteConsoleW(out, w.c_str(), DWORD(w.size()), &n, nullptr);
  } else
    std::cout << text;
}
} // namespace
int wmain(int argc, wchar_t **argv) {
  std::vector<std::string> args;
  for (int i = 1; i < argc; i++)
    args.push_back(std::filesystem::path(argv[i]).u8string());
  if (std::find(args.begin(), args.end(), "--guides") == args.end() &&
      std::find(args.begin(), args.end(), "--power") == args.end() &&
      std::find(args.begin(), args.end(), "--catalog") == args.end() &&
      std::find(args.begin(), args.end(), "--option") == args.end() &&
      std::find(args.begin(), args.end(), "--inspect") == args.end())
    return asul::runCLI(argc, argv, felixx::profiles());
  bool json = false, dry = false;
  for (size_t i = 1; i < args.size(); ++i)
    if (args[i - 1] == "--format" && args[i] == "json")
      json = true;
  try {
    std::vector<std::string> pos;
    bool format = false;
    for (size_t i = 0; i < args.size(); i++) {
      if (args[i] == "--dry-run") {
        dry = true;
        continue;
      }
      if (args[i] == "--format") {
        if (format || ++i == args.size() ||
            (args[i] != "json" && args[i] != "text"))
          throw std::invalid_argument("Expected --format text|json");
        format = true;
        continue;
      }
      pos.push_back(args[i]);
    }
    std::vector<std::string> rows;
    if (pos.size() == 1 && pos[0] == "--guides") {
      for (auto &g : felixx::fpsGuides)
        rows.push_back(
            json ? "{\"id\":" + quote(g.id) + ",\"title\":" + quote(g.title) +
                       ",\"metric\":" + quote(g.metric) + ",\"scope\":" +
                       quote(g.scope) + ",\"steps\":" + quote(g.steps) +
                       ",\"check\":" + quote(g.check) + ",\"source\":" +
                       quote(g.source) + ",\"url\":" + quote(g.url) + "}"
                 : std::string(g.title) + "\n" + g.scope + "\n" + g.steps +
                       "\n" + g.check + "\n" + g.url);
    } else if (!pos.empty() && pos[0] == "--power") {
      auto plans = felixx::powerPlans();
      if (pos.size() == 1) {
        for (auto &p : plans)
          rows.push_back(
              json ? "{\"id\":" + quote(p.id) + ",\"name\":" + quote(p.name) +
                         ",\"active\":" + (p.active ? "true}" : "false}")
                   : p.id + "  " + p.name + (p.active ? " *" : ""));
      } else {
        if (pos.size() < 3)
          throw std::invalid_argument(
              "Expected --power inspect|activate|set PLAN");
        auto plan = std::find_if(plans.begin(), plans.end(), [&](auto &p) {
          return (pos[2] == "active" && p.active) || p.id == pos[2];
        });
        if (plan == plans.end())
          throw std::invalid_argument("Unknown power plan");
        if (pos[1] == "inspect" && pos.size() == 3) {
          for (auto &f : felixx::powerFields())
            for (auto supply : {"AC", "DC"}) {
              auto t = felixx::powerTarget(plan->id, f, supply);
              felixx::Data current;
              std::string error;
              try {
                current = felixx::readPower(t);
              } catch (const std::exception &e) {
                error = e.what();
              }
              rows.push_back(json ? "{\"field\":" + quote(f.id) +
                                        ",\"title\":" + quote(f.title) +
                                        ",\"supply\":" + quote(supply) +
                                        ",\"unit\":" + quote(f.unit) +
                                        ",\"value\":" + value(current) +
                                        ",\"error\":" + quote(error) + "}"
                                  : f.id + " " + supply + "  " +
                                        current.value_or(error) + " " + f.unit);
            }
        } else {
          felixx::Cart cart;
          if (pos[1] == "activate" && pos.size() == 3)
            cart.put(felixx::activatePlan(*plan));
          else if (pos[1] == "set" && pos.size() == 6) {
            auto &fields = felixx::powerFields();
            auto field = std::find_if(fields.begin(), fields.end(),
                                      [&](auto &f) { return f.id == pos[3]; });
            if (field == fields.end())
              throw std::invalid_argument("Unknown power field");
            cart.put(felixx::editPower(*plan, *field, pos[4], pos[5]));
          } else
            throw std::invalid_argument(
                "Expected --power inspect|activate PLAN or --power set PLAN "
                "FIELD AC|DC VALUE");
          auto ticket = cart.review();
          for (auto &c : ticket.changes)
            rows.push_back(
                json ? "{\"plan\":" + quote(plan->id) +
                           ",\"path\":" + quote(c.target.path) +
                           ",\"name\":" + quote(c.target.name) +
                           ",\"before\":" + value(c.before) +
                           ",\"after\":" + value(c.target.desired) + "}"
                     : c.target.path + " / " + c.target.name + "  " +
                           value(c.before) + " -> " + value(c.target.desired));
          cart.confirm(ticket, dry);
        }
      }
    } else if (pos.size() == 1 && pos[0] == "--catalog") {
      for (auto &e : felixx::catalog())
        rows.push_back(json ? "{\"id\":" + quote(e.id) +
                                  ",\"displayName\":" + quote(e.name) +
                                  ",\"detail\":" + quote(e.detail) +
                                  ",\"category\":" + quote(e.category) +
                                  ",\"subcategory\":" + quote(e.subcategory) +
                                  ",\"internalName\":" + quote(e.internalName) +
                                  ",\"editor\":" + quote(e.editor) +
                                  ",\"function\":" + quote(e.function) +
                                  ",\"summary\":" + quote(e.summary) +
                                  ",\"choiceLabels\":" + quote(e.labels) +
                                  ",\"modes\":" + quote(e.modes) +
                                  ",\"reason\":" + quote(e.reason) + "}"
                            : e.id + "  " + e.modes + "  " + e.reason);
    } else if ((pos.size() == 1 || pos.size() == 2) && pos[0] == "--inspect") {
      for (const auto &option : felixx::catalog()) {
        if (pos.size() == 2 && option.id != pos[1])
          continue;
        auto state = felixx::inspect(option);
        rows.push_back(
            json ? "{\"id\":" + quote(option.id) +
                       ",\"current\":" + quote(state.current) + ",\"error\":" +
                       quote(state.error) + ",\"missingTasks\":" +
                       std::to_string(state.missingTasks) + "}"
                 : option.id + "  " + state.current +
                       (state.error.empty() || state.error == state.current
                            ? ""
                            : "  " + state.error));
      }
      if (rows.empty())
        throw std::invalid_argument("Unknown catalog id");
    } else if (pos.size() == 3 && pos[0] == "--option") {
      auto &list = felixx::catalog();
      auto it = std::find_if(list.begin(), list.end(),
                             [&](auto &e) { return e.id == pos[1]; });
      if (it == list.end())
        throw std::invalid_argument("Unknown catalog id");
      felixx::Cart cart;
      cart.put(felixx::choose(*it, pos[2]));
      auto t = cart.review();
      if (!t.items.front().referenceOnly.empty())
        rows.push_back(
            json ? "{\"executable\":false,\"reason\":" + quote(it->reason) + "}"
                 : it->reason);
      for (auto &c : t.changes) {
        if (c.missingTask()) {
          rows.push_back(json ? "{\"name\":" + quote(c.target.name) +
                                    ",\"executable\":false,\"reason\":"
                                    "\"本机未安装计划任务\"}"
                              : c.target.name + "  未安装，跳过");
          continue;
        }
        rows.push_back(json ? "{\"path\":" + quote(c.target.path) +
                                  ",\"name\":" + quote(c.target.name) +
                                  ",\"before\":" + value(c.before) +
                                  ",\"after\":" + value(c.target.desired) + "}"
                            : c.target.path + " / " + c.target.name + "  " +
                                  value(c.before) + " -> " +
                                  value(c.target.desired));
      }
      cart.confirm(t, dry);
    } else
      throw std::invalid_argument(
          "Expected --catalog, --inspect [ID] or --option ID MODE [--dry-run] "
          "[--format json]");
    std::ostringstream out;
    if (json)
      out << "{\"ok\":true,\"dryRun\":" << (dry ? "true" : "false")
          << ",\"items\":[";
    for (size_t i = 0; i < rows.size(); i++) {
      if (i)
        out << (json ? "," : "\n");
      out << rows[i];
    }
    if (json)
      out << "]}";
    print(out.str() + "\n");
    return 0;
  } catch (const std::exception &e) {
    print(
        (json ? "{\"ok\":false,\"error\":" + quote(e.what()) + "}" : e.what()) +
        std::string("\n"));
    return 1;
  }
}
