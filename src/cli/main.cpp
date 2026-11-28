#include "Profiles.h"
#include <AsulRegistryManager/Cli.h>
int main(int argc, char **argv) {
  return asul::runCLI(argc, argv, felixx::profiles());
}
