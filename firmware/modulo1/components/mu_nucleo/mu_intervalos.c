#include "mu_intervalos.h"

void mu_intervalos_iniciar(mu_intervalos_t *intervalos)
{
    intervalos->ultimo_us = -1;
    mu_intervalos_reiniciar_janela(intervalos);
}

void mu_intervalos_registrar(mu_intervalos_t *intervalos, int64_t t_us)
{
    if (intervalos->ultimo_us >= 0) {
        uint32_t intervalo = (uint32_t)(t_us - intervalos->ultimo_us);

        if (intervalo < intervalos->minimo_us) {
            intervalos->minimo_us = intervalo;
        }
        if (intervalo > intervalos->maximo_us) {
            intervalos->maximo_us = intervalo;
        }
        intervalos->contagem++;
    }
    intervalos->ultimo_us = t_us;
}

void mu_intervalos_interromper(mu_intervalos_t *intervalos)
{
    intervalos->ultimo_us = -1;
}

void mu_intervalos_reiniciar_janela(mu_intervalos_t *intervalos)
{
    intervalos->minimo_us = UINT32_MAX;
    intervalos->maximo_us = 0;
    intervalos->contagem = 0;
}
