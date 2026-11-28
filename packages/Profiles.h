#pragma once
#include <AsulRegistryManager/RegistryManager.h>
namespace felixx {
asul::Profile gaming();
asul::Profile delivery();
asul::Profile storage();
asul::Profile browser();
const std::vector<asul::Profile> &profiles();
} // namespace felixx
