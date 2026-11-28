add_test(NAME felixx_templates_and_cli COMMAND ${CMAKE_COMMAND} -DCLI=$<TARGET_FILE:FelixxOptimize_CLI> -P ${CMAKE_CURRENT_SOURCE_DIR}/profiles.cmake)
