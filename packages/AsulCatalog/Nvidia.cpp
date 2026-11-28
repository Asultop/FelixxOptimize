#include "SystemOptions.h"
#include <charconv>
#include <cstring>
#include <limits>
#include <memory>
#include <nvapi.h>
#include <stdexcept>
namespace felixx {
namespace {
void nvcheck(NvAPI_Status status) {
  if (status == NVAPI_NVIDIA_DEVICE_NOT_FOUND ||
      status == NVAPI_LIBRARY_NOT_FOUND)
    throw Unavailable("本机未检测到 NVIDIA 显示驱动");
  if (status == NVAPI_SETTING_NOT_FOUND || status == NVAPI_NOT_SUPPORTED ||
      status == NVAPI_NO_IMPLEMENTATION)
    throw Unavailable("当前 NVIDIA 驱动未提供此设置");
  if (status != NVAPI_OK) {
    NvAPI_ShortString detail{};
    NvAPI_GetErrorMessage(status, detail);
    throw std::runtime_error(std::string("NVIDIA 驱动：") + detail);
  }
}
struct DrsSession {
  NvDRSSessionHandle handle{};
  ~DrsSession() {
    if (handle)
      NvAPI_DRS_DestroySession(handle);
  }
};
} // namespace
Data nvidiaSetting(const Target &t, const Data &update) {
  static const auto initialized = NvAPI_Initialize();
  nvcheck(initialized);
  DrsSession session;
  nvcheck(NvAPI_DRS_CreateSession(&session.handle));
  nvcheck(NvAPI_DRS_LoadSettings(session.handle));
  NvDRSProfileHandle profile{};
  nvcheck(NvAPI_DRS_GetBaseProfile(session.handle, &profile));
  NVDRS_SETTING setting{};
  setting.version = NVDRS_SETTING_VER;
  auto id = std::stoul(t.name, nullptr, 16);
  auto status = NvAPI_DRS_GetSetting(session.handle, profile, id, &setting);
  bool absent = status == NVAPI_SETTING_NOT_FOUND;
  if (absent) {
    auto values = std::make_unique<NVDRS_SETTING_VALUES>();
    values->version = NVDRS_SETTING_VALUES_VER;
    NvU32 count = NVAPI_SETTING_MAX_VALUES;
    nvcheck(NvAPI_DRS_EnumAvailableSettingValues(id, &count, values.get()));
    setting.settingType = values->settingType;
    switch (setting.settingType) {
    case NVDRS_DWORD_TYPE:
      setting.u32CurrentValue = values->u32DefaultValue;
      break;
    case NVDRS_QWORD_TYPE:
      setting.u64CurrentValue = values->u64DefaultValue;
      break;
    case NVDRS_FLOAT_TYPE:
      setting.f32CurrentValue = values->f32DefaultValue;
      break;
    default:
      break;
    }
  } else
    nvcheck(status);
  const bool qword = setting.settingType == NVDRS_QWORD_TYPE;
  if (!qword && setting.settingType != NVDRS_DWORD_TYPE &&
      setting.settingType != NVDRS_FLOAT_TYPE)
    throw std::runtime_error("此驱动设置使用不支持的数据类型");
  uint64_t raw;
  if (setting.settingType == NVDRS_FLOAT_TYPE) {
    NvU32 bits;
    static_assert(sizeof(bits) == sizeof(setting.f32CurrentValue));
    std::memcpy(&bits, &setting.f32CurrentValue, sizeof(bits));
    raw = bits;
  } else {
    raw = qword ? setting.u64CurrentValue : setting.u32CurrentValue;
  }
  auto before = std::string(absent                        ? "absent/"
                            : setting.isCurrentPredefined ? "default/"
                                                          : "user/") +
                std::to_string(raw);
  if (!update)
    return before;
  if (update->rfind("absent/", 0) == 0) {
    nvcheck(NvAPI_DRS_DeleteProfileSetting(session.handle, profile, id));
  } else if (update->rfind("default/", 0) == 0) {
    nvcheck(
        NvAPI_DRS_RestoreProfileDefaultSetting(session.handle, profile, id));
  } else {
    auto n = update->rfind("user/", 0) == 0 ? update->substr(5) : *update;
    uint64_t v{};
    auto parsed = std::from_chars(n.data(), n.data() + n.size(), v);
    if (parsed.ec != std::errc{} || parsed.ptr != n.data() + n.size() ||
        (!qword && v > UINT32_MAX))
      throw std::invalid_argument("数值超出驱动设置的范围");
    NVDRS_SETTING edit{};
    edit.version = NVDRS_SETTING_VER;
    edit.settingId = id;
    edit.settingType = setting.settingType;
    if (qword)
      edit.u64CurrentValue = v;
    else if (setting.settingType == NVDRS_FLOAT_TYPE) {
      auto bits = static_cast<NvU32>(v);
      std::memcpy(&edit.f32CurrentValue, &bits, sizeof(bits));
    } else
      edit.u32CurrentValue = static_cast<NvU32>(v);
    nvcheck(NvAPI_DRS_SetSetting(session.handle, profile, &edit));
  }
  nvcheck(NvAPI_DRS_SaveSettings(session.handle));
  return before;
}
} // namespace felixx
