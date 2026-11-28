#include "Profiles.h"
#include <AsulRegistryManager/Cli.h>
int wmain(int argc, wchar_t **argv) {
  return asul::runCLI(argc, argv, felixx::profiles());
}
