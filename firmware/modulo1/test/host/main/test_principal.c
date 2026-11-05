#include <stdlib.h>

#include "testes.h"
#include "unity.h"

void app_main(void)
{
    UNITY_BEGIN();
    rodar_testes_integracao();
    rodar_testes_cadeia();
    rodar_testes_maquina();
    rodar_testes_deteccao();
    rodar_testes_protocolo();
    rodar_testes_adc();
    rodar_testes_fuzz();
    rodar_testes_corridas();
    exit(UNITY_END());
}
