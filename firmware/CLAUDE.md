# Firmware – Módulo 1 (ESP-IDF + FreeRTOS)

Esboço: completar quando o trabalho de firmware começar. Caminhos relativos à raiz do repositório.

## Ambiente

- ESP-IDF **v6.1** (escolha do usuário em 03/11/2026) em `~/.espressif/v6.1/esp-idf`, instalado pelo EIM
  v0.20.1 (CLI em `~/.local/bin/eim`, registro em `~/.espressif/tools/eim_idf.json`).
- Ativar em cada terminal, antes do `idf.py`: `source ~/.espressif/tools/activate_idf_v6.1.sh`.
- Extensão do VS Code: 2.3.0 instalada; ainda não confirmado se ela reconhece a instalação do EIM.
- O projeto ESP-IDF fica em `firmware/modulo1/`.
- Ferramentas de bancada: FNIRSI 2C53P (osciloscópio/gerador) e analisador lógico WeActStudio.
  WeAct ESP32-C6-Mini e roteador dedicado disponíveis, segundo o usuário.

## Testes sem a PCB (decisão do usuário: PC e WeAct)

- PC, alvo `linux` (`idf.py --preview set-target linux`; exige `libbsd-devel`): lógica pura e integração com
  quadros de ADC sintéticos. Não prova nada sobre tempo real.
- WeAct: mesmo código com ADC mock, FreeRTOS e Wi-Fi reais, para medir tempos e cadência.
- `esp_adc` e `esp_wifi` não constam da tabela de suporte do alvo `linux` (`docs/en/api-guides/host-apps.rst`):
  ADC e rede ficam atrás de interfaces próprias.
- QEMU do IDF v6.1 não serve: `tools/tools.json` lista `qemu-riscv32` só para esp32c3.
- Ao capturar a saída do alvo `linux` em pipe ou arquivo, usar `stdbuf -oL`; sem isso a saída se perde se o
  processo for encerrado por `timeout`.

## Regras

- Mapa de pinos: fonte única é o TR-01 / CONTEXTO_PROJETO.md e o esquemático em `hardware/modulo1/`.
  Não redefinir pinos no firmware sem apontar a divergência.
- Comunicação só por Wi-Fi, numa rede gerenciada por um roteador compartilhado com os demais módulos.
- O Módulo 1 responde apenas pela sua parcela do orçamento de 32 ms.

## Estado atual

- Etapa 1 (setup do ambiente) concluída em 03/11/2026: `hello_world` do IDF compila para `esp32c6` e compila e
  roda no alvo `linux`. Gravação na WeAct e porta serial ainda não testadas (placa não conectada).
- `firmware/modulo1/` ainda não existe.
- Mudanças apontadas ao usuário, a aplicar por ele: referência `[espidf]` do TR-01 (cita v5.2.2; usar v6.1);
  PA-07/PR-06 (prioridade 23 da tarefa `wifi` não confirmada; `tiT` = 18 confirmada na v6.1); menções ao Vmid
  no GPIO3 no TR-01 e no CONTEXTO_PROJETO.md (opção retirada do hardware; offset só por média móvel).
