/*
 * Camada da placa: tarefas da Tabela de tarefas do TR-01 e portas sobre os periféricos do ESP32-C6. A comunicação é só a
 * USB Serial/JTAG da WeAct, ligada à ponte no notebook (RR-02, DEC-51; contrato em docs/interface_serial.md).
 */
#pragma once

void mu_placa_iniciar(void);
