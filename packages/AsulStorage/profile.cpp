#include "Profiles.h"
namespace felixx {
asul::Profile storage() {
  using S = asul::Setting;
  return {"AsulStorage",
          "空间不足时启用存储感知并清除未使用的临时文件，保留下载目录。其他清理"
          "选项沿用系统设置。",
          {{S::Downloads, 0},
           {S::Cadence, 0},
           {S::TemporaryFiles, 1},
           {S::StorageSense, 1}}};
}
} // namespace felixx
