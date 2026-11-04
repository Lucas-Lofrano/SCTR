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
    exit(UNITY_END());
}
