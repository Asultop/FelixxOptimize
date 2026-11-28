# Prefer an explicitly supplied SDK. Otherwise fetch the verified upstream x64 Release build.
find_package(EuiNeo 0.6.5 EXACT CONFIG QUIET)
if(NOT EuiNeo_FOUND)
  set(archive EUI-NEO-v0.6.5-windows-x64-sdk.zip)
  set(sdk_url "https://github.com/sudoevolve/EUI-NEO/releases/download/v0.6.5/${archive}")
  # gh can reach the Releases API on networks that block browser download URLs.
  find_program(GITHUB_CLI gh)
  if(GITHUB_CLI AND NOT FETCHCONTENT_SOURCE_DIR_EUI_SDK)
    set(cached "${CMAKE_CURRENT_BINARY_DIR}/${archive}")
    if(NOT EXISTS "${cached}")
      execute_process(COMMAND "${GITHUB_CLI}" release download v0.6.5 -R sudoevolve/EUI-NEO
        -p "${archive}" -O "${cached}.part" --clobber RESULT_VARIABLE downloaded TIMEOUT 60)
      if(downloaded STREQUAL "0")
        file(RENAME "${cached}.part" "${cached}")
      endif()
    endif()
    if(EXISTS "${cached}")
      set(sdk_url "${cached}")
    endif()
  endif()
  FetchContent_Declare(eui_sdk URL "${sdk_url}" TIMEOUT 90 INACTIVITY_TIMEOUT 20
    URL_HASH SHA256=7323419e27f4495ff9435a226360b854fb3f9998d24ab384d4faaafe571fb65a)
  FetchContent_MakeAvailable(eui_sdk)
  find_package(EuiNeo 0.6.5 EXACT REQUIRED CONFIG PATHS ${eui_sdk_SOURCE_DIR} NO_DEFAULT_PATH)
endif()
add_executable(FelixxOptimize WIN32 app.cpp TreeViewer.cpp ${EUI_APP_MAIN_SOURCE})
target_link_libraries(FelixxOptimize PRIVATE AsulProfiles eui::neo)
if(MSVC)
  target_link_options(FelixxOptimize PRIVATE /ENTRY:mainCRTStartup)
endif()



