idf_component_register(SRCS "console.cpp" INCLUDE_DIRS "." "../../../firmware/main"
                       PRIV_REQUIRES driver esp_adc esp_timer)
target_compile_features(${COMPONENT_LIB} PRIVATE cxx_std_17)
