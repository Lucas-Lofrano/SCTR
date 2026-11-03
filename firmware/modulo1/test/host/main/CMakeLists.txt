idf_component_register(SRCS "test_integracao.c"
                       PRIV_REQUIRES unity mu_nucleo mu_mock)

target_link_libraries(${COMPONENT_LIB} PRIVATE m)
