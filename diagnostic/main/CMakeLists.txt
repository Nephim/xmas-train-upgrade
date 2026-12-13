idf_component_register(SRCS "check.cpp" INCLUDE_DIRS "." "../../firmware/main"
                       PRIV_REQUIRES driver esp_adc)
target_compile_features(${COMPONENT_LIB} PRIVATE cxx_std_17)
