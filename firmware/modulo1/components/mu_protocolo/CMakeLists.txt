idf_component_register(SRCS "mu_servico.c"
                       INCLUDE_DIRS "include"
                       REQUIRES mu_nucleo espressif__cjson)

target_link_libraries(${COMPONENT_LIB} PRIVATE m)
