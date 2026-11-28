foreach(package IN ITEMS AsulGaming AsulDelivery AsulStorage AsulBrowser)
  add_library(${package} STATIC ${package}/profile.cpp)
  target_link_libraries(${package} PUBLIC Asul::RegistryManager)
  target_include_directories(${package} PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
endforeach()
add_library(AsulProfiles STATIC profiles.cpp)
target_link_libraries(AsulProfiles PUBLIC AsulGaming AsulDelivery AsulStorage AsulBrowser)
# Use just the upstream SDK subdirectory. Its standalone tests include real system writes.
FetchContent_Declare(power_sdk GIT_REPOSITORY https://github.com/AsulTop/AsulPowerSettingsAPI.git
  GIT_TAG 9080517a41dd6e57a10f98eb28704ac285c2742f SOURCE_SUBDIR src/sdk)
FetchContent_MakeAvailable(power_sdk)
target_include_directories(AsulPowerSettingsApi PUBLIC "${power_sdk_SOURCE_DIR}/include")
add_library(AsulCatalog STATIC AsulCatalog/Power.cpp AsulCatalog/Catalog.cpp AsulCatalog/SystemOptions.cpp)
target_compile_features(AsulCatalog PUBLIC cxx_std_17)
target_include_directories(AsulCatalog PUBLIC AsulCatalog)
target_link_libraries(AsulCatalog PRIVATE AsulPowerSettingsApi advapi32 ktmw32 powrprof ole32 oleaut32 taskschd)
# NVAPI is loaded by NVIDIA's import library only when a driver setting is used.
FetchContent_Declare(nvapi GIT_REPOSITORY https://github.com/NVIDIA/nvapi.git
  GIT_TAG 51e5aae4bc40c3ccd3fb7d4dfd94256e7bfc496e)
FetchContent_MakeAvailable(nvapi)
target_include_directories(AsulCatalog PRIVATE "${nvapi_SOURCE_DIR}")
target_sources(AsulCatalog PRIVATE AsulCatalog/Nvidia.cpp AsulCatalog/OptionState.cpp)
target_link_libraries(AsulCatalog PRIVATE "${nvapi_SOURCE_DIR}/amd64/nvapi64.lib")
