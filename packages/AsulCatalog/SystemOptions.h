#pragma once
#include "Catalog.h"
namespace felixx {
bool isSystemOption(const Target &);
Data readSystemOption(const Target &);
void writeSystemOption(const Target &, const Data &);
} // namespace felixx
