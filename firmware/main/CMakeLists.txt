idf_component_register(SRCS "main.cpp" "battery.cpp" "audio_eng.cpp" "ble_server.cpp" "motor_ctrl.cpp" INCLUDE_DIRS ".")
target_compile_features(${COMPONENT_LIB} PRIVATE cxx_std_17)
