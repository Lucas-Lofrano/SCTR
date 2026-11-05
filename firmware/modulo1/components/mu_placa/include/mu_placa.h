/*
 * Camada da placa: tarefas da Tabela de tarefas do TR-01 e portas sobre os periféricos do ESP32-C6.
 *
 * Provisório nesta etapa, até haver ADC real e Wi-Fi: o ADC é o mock, cadenciado por temporizador; T_TX não envia, só
 * conta; e T_CFG lê as mensagens da serial USB, junto com comandos de injeção de falhas iniciados por '!'. Essa entrada
 * é só de bancada e sai quando o TCP entrar (RR-02).
 */
#pragma once

void mu_placa_iniciar(void);
