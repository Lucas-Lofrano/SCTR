/*
 * Injeção de falhas e autoteste para VT-11 e VT-12 (CONFIG_MU_BANCADA_SERIAL). Os comandos começam por '!' e chegam pela
 * USB, vindos só da porta local da ponte (docs/interface_serial.md §4). Sem a opção, um '!' recebe NACK como linha
 * malformada.
 */
#pragma once

void mu_bancada_comando(const char *linha);
