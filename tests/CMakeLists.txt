add_test(NAME felixx_templates_and_cli COMMAND ${CMAKE_COMMAND} -DCLI=$<TARGET_FILE:FelixxOptimize_CLI> -P ${CMAKE_CURRENT_SOURCE_DIR}/profiles.cmake)
add_executable(cart_tests cart.cpp)
target_link_libraries(cart_tests PRIVATE AsulCatalog)
add_test(NAME cart_snapshot_and_catalog COMMAND cart_tests)
