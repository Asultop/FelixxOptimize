#include <windows.h>

#include "SystemOptions.h"
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <objbase.h>
#include <powrprof.h>
#include <stdexcept>
#include <taskschd.h>
#include <wrl/client.h>
namespace felixx {
namespace {
void check(DWORD status) {
  if (status)
    throw std::runtime_error("系统选项不可用 (Windows " +
                             std::to_string(status) + ")");
}
struct ServiceHandle {
  SC_HANDLE handle;
  ~ServiceHandle() {
    if (handle)
      CloseServiceHandle(handle);
  }
};
Data service(const Target &t, const Data &change) {
  ServiceHandle scm{OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT)};
  if (!scm.handle)
    check(GetLastError());
  auto name = std::filesystem::u8path(t.name).wstring();
  ServiceHandle svc{OpenServiceW(scm.handle, name.c_str(),
                                 SERVICE_QUERY_CONFIG |
                                     (change ? SERVICE_CHANGE_CONFIG : 0))};
  if (!svc.handle) {
    const auto err = GetLastError();
    if (err == ERROR_SERVICE_DOES_NOT_EXIST)
      throw Unavailable("本机未安装此服务");
    if (!change && err == ERROR_ACCESS_DENIED) {
      // SCM can deny configuration queries even when the startup DWORD is
      // readable.
      DWORD value{}, bytes = sizeof(value);
      auto key = L"SYSTEM\\CurrentControlSet\\Services\\" + name;
      auto result = RegGetValueW(HKEY_LOCAL_MACHINE, key.c_str(), L"Start",
                                 RRF_RT_REG_DWORD | RRF_SUBKEY_WOW6464KEY,
                                 nullptr, &value, &bytes);
      if (result == ERROR_SUCCESS)
        return std::to_string(value);
    }
    if (!change && err == ERROR_ACCESS_DENIED)
      throw ReadDenied("缺少服务读取权限：" + t.name);
    check(err);
  }
  DWORD size = 0;
  QueryServiceConfigW(svc.handle, nullptr, 0, &size);
  if (!size)
    check(GetLastError());
  std::vector<unsigned char> storage(size);
  auto cfg = reinterpret_cast<QUERY_SERVICE_CONFIGW *>(storage.data());
  if (!QueryServiceConfigW(svc.handle, cfg, size, &size))
    check(GetLastError());
  if (change && (!(cfg->dwServiceType & SERVICE_WIN32) ||
                 cfg->dwStartType < SERVICE_AUTO_START))
    throw std::runtime_error("该服务的启动类型由系统管理");
  if (change) {
    auto v = std::stoul(*change);
    if (v < 2 || v > 4)
      throw std::invalid_argument("无效启动类型");
    if (!ChangeServiceConfigW(svc.handle, SERVICE_NO_CHANGE, v,
                              SERVICE_NO_CHANGE, nullptr, nullptr, nullptr,
                              nullptr, nullptr, nullptr, nullptr))
      check(GetLastError());
  }
  return std::to_string(cfg->dwStartType);
}
struct ComApartment {
  HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  ~ComApartment() {
    if (SUCCEEDED(hr))
      CoUninitialize();
  }
};
void com(HRESULT h) {
  if (FAILED(h))
    check(static_cast<DWORD>(h));
}
struct Str {
  BSTR ptr;
  explicit Str(const std::wstring &s) : ptr(SysAllocString(s.c_str())) {}
  ~Str() { SysFreeString(ptr); }
};
Data task(const Target &t, const Data &change) {
  ComApartment apartment;
  if (apartment.hr != RPC_E_CHANGED_MODE)
    com(apartment.hr);
  using Microsoft::WRL::ComPtr;
  ComPtr<ITaskService> scheduler;
  com(CoCreateInstance(CLSID_TaskScheduler, nullptr, CLSCTX_INPROC_SERVER,
                       IID_PPV_ARGS(&scheduler)));
  VARIANT empty{};
  com(scheduler->Connect(empty, empty, empty, empty));
  auto path = std::filesystem::u8path(t.name);
  Str folder(path.parent_path().wstring()), name(path.filename().wstring());
  ComPtr<ITaskFolder> f;
  auto hr = scheduler->GetFolder(folder.ptr, &f);
  ComPtr<IRegisteredTask> item;
  if (SUCCEEDED(hr))
    hr = f->GetTask(name.ptr, &item);
  if (!change && (hr == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND) ||
                  hr == HRESULT_FROM_WIN32(ERROR_PATH_NOT_FOUND)))
    return {};
  if (!change && hr == E_ACCESSDENIED)
    throw ReadDenied("缺少计划任务读取权限：" + t.name);
  com(hr);
  VARIANT_BOOL enabled{};
  hr = item->get_Enabled(&enabled);
  if (!change && hr == E_ACCESSDENIED)
    throw ReadDenied("缺少计划任务读取权限：" + t.name);
  com(hr);
  if (change)
    com(item->put_Enabled(*change == "Enable" ? VARIANT_TRUE : VARIANT_FALSE));
  return enabled ? "Enable" : "Disable";
}
} // namespace
Data nvidiaSetting(const Target &, const Data &);
bool isSystemOption(const Target &t) {
  return t.type == "NVDRS" || t.type == "POWER" ||
         (t.type == "SERVICE" || t.type == "RESTORE_SERVICE") ||
         t.type == "TASK";
}
Data readSystemOption(const Target &t) {
  if (t.type == "NVDRS")
    return nvidiaSetting(t, {});
  if ((t.type == "SERVICE" || t.type == "RESTORE_SERVICE"))
    return service(t, {});
  if (t.type == "TASK")
    return task(t, {});
  GUID *g{};
  check(PowerGetActiveScheme(nullptr, &g));
  wchar_t str[40]{};
  StringFromGUID2(*g, str, 40);
  LocalFree(g);
  auto text = std::filesystem::path(str).u8string();
  std::transform(text.begin(), text.end(), text.begin(),
                 [](unsigned char ch) { return char(std::tolower(ch)); });
  return text;
}
void writeSystemOption(const Target &t, const Data &value) {
  if (t.type == "NVDRS") {
    nvidiaSetting(t, value);
    return;
  }
  if (!value)
    throw std::invalid_argument("缺少系统选项目标值");
  if ((t.type == "SERVICE" || t.type == "RESTORE_SERVICE")) {
    service(t, value);
    return;
  }
  if (t.type == "TASK") {
    task(t, value);
    return;
  }
  GUID g{};
  com(CLSIDFromString(std::filesystem::u8path(*value).c_str(), &g));
  check(PowerSetActiveScheme(nullptr, &g));
}
} // namespace felixx
