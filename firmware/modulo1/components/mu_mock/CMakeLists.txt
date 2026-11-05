idf_component_register(SRCS "mu_mock.c"
                       INCLUDE_DIRS "include"
                       REQUIRES mu_nucleo
                       LDFRAGMENTS "linker.lf")

target_link_libraries(${COMPONENT_LIB} PRIVATE m)
