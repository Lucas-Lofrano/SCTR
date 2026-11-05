idf_component_register(SRCS "test_principal.c" "test_integracao.c" "test_cadeia.c" "test_maquina.c"
                            "test_deteccao.c" "test_protocolo.c" "test_adc.c" "test_fuzz.c" "test_corridas.c"
                       PRIV_REQUIRES unity mu_nucleo mu_mock mu_protocolo)

target_link_libraries(${COMPONENT_LIB} PRIVATE m)

# Ganchos de test_protocolo.c: forçam T_PROC a preemptar T_CFG num ponto exato do atendimento (NP-03).
target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=mu_detector_alpha_q32" "-Wl,--wrap=cJSON_IsFalse")
