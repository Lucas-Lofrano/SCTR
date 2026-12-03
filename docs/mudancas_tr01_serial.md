# Mudanças no TR-01, no CONTEXTO e nos CLAUDE.md: placa produzida e ponte serial

03/12/2026. Etapa 1 do `docs/plano_agentes_serial.md`. **Nada foi editado**: só a lista abaixo. Ela vale para a sessão
2A (TR-01, CONTEXTO, `CLAUDE.md` da raiz e `hardware/CLAUDE.md`) e, na parte H do `firmware/CLAUDE.md`, para a 2B.
Contrato da USB: `docs/interface_serial.md`.

Linhas conferidas em `latex/secoes/` e `docs/` do commit `36cf352` (master). D1–D4 e P1–P3 são as decisões e as
premissas do plano; não foram reabertas. Os números da USB vêm de `firmware/spike_usb/RESULTADO.md` (Etapa 0, commit
`4f2c6a0` da branch `claude/esp32-c6-usb-telemetry-spike-d4b818`, medido em 03/12/2026).

---

## 1. Conflitos e decisões

### C1. D3 × meta de 12 ms do Módulo 1 (RQ-08, DEC-24, RD-03)

Hoje, `T_M1 ≤ 12 ms` vai da mudança de corrente até o enfileiramento. O pior caso calculado é 11,1561 ms
(`05_justificativa_temporal.tex:171`). Pela D3, a parcela passa a ir até o pacote sair no switch:

```text
T_M1 = T_fila + T_ponte
T_fila  = 11,156 ms (calculado; P1–P6 da Tabela de pior caso)
T_ponte = espera na fila de T_TX + USB + leitura e sendto no notebook (não calculável: Linux e Python não são de tempo real)
Folga para T_ponte se a meta continuar em 12 ms: 12 − 11,156 = 0,844 ms
```

A USB só transfere quando o host pede, e o tempo do host não tem garantia. Não há medição dela neste projeto (Etapa 0).
Nenhuma parcela de P1 a P5 encolhe sem mudar o detector: são a janela de 32 amostras, o FIR e a dupla confirmação
do RF-08. Com 0,844 ms de folga, a reprovação é provável.

| Opção | O que muda | Efeito |
|---|---|---|
| **(a) recomendada** | RD-03 continua com 12 ms até o enfileiramento, garantido por cálculo. Entra um requisito novo, **RD-09**: do enfileiramento até o datagrama sair do notebook, ≤ **6 ms** (máximo medido). T_M1 = 12 + 6 = **18 ms**. | Os Módulos 2 e 6 passam de 20 para 32 − 18 = **14 ms** (DEC-24 muda). É preciso avisar os outros grupos. |
| (b) | T_M1 ≤ 12 ms já com USB e ponte | 0,844 ms para T_TX, USB, Linux e Python. Provável reprovação, sem outra alavanca. |
| (c) | Você escolhe outra divisão (ex.: 14 + 18 ms) | Igual a (a), com outro número |

**Decisão do usuário (03/12/2026): opção (a), com o Módulo 1 podendo ir até 18 ms e os Módulos 2 e 6 com o
restante.** Usei o teto: T_ponte ≤ 18 − 12 = **6 ms**; Módulos 2 e 6 com 32 − 18 = **14 ms**. Sem medição da USB
nem do Linux, não há base para um valor menor. Se a Etapa 0 ou a 3 medirem bem menos, dá para baixar o RD-09 e
devolver a diferença aos Módulos 2 e 6. As linhas **[C1]** já estão com esses números.

### C2. D3 × "publicar = enfileirar" (DEC-42, RD-04, RD-05, RQ-04, RQ-05)

A D3 leva o **tempo** do Módulo 1 até o switch. A DEC-42 mede a **cadência** (RQ-04 e RQ-05) na fila da MU, pelo
GPIO21/22. Na saída do notebook os pacotes chegam em rajadas: o host lê a USB quando quer, e a ponte não é de tempo
real.

| Opção | Efeito |
|---|---|
| **(a) recomendada** | Mantém a DEC-42: a cadência é verificada na fila da MU, como hoje. Na saída da ponte, só é medida e registrada (RD-06), como era no Wi-Fi. |
| (b) | RD-04 (intervalo ≤ 1 ms) também na saída do notebook. Não há como garantir isso por cálculo, e um atraso do Linux já reprova. |

**Decisão do usuário (03/12/2026): opção (a).**

### C3. Etapa 0 (em execução) mede uma taxa abaixo da exigida

O §3 do plano usa 1 / 0,859 ms = 1164 pacotes/s. Só que 0,859 ms é o **maior intervalo** medido; a taxa média é
um pacote por quadro:

```text
f = 1 / P_q = 1 / 0,78125 ms = 1280 pacotes/s (1282,2 com o desvio de +0,17 % do RD-01)
```

O prompt da Etapa 0 manda escrever a cada 1 ms (1000/s) e a cada 0,85 ms (1176/s); as duas taxas ficam abaixo de
1280/s. Ele também usa 540 B, e o pior caso de MED_EVENTO tem 643 B (Seção 2.1). **Opções:** (a) recomendada:
você pede à sessão da Etapa 0 que meça também a 0,78125 ms com linhas de 643 B; (b) aceitar o resultado como está
e medir 1280/s só na etapa 3, com risco de descobrir o problema depois da refatoração.

**Resolvido (03/12/2026).** A Etapa 0 mediu 643 B a 781 µs (1280,3 linhas/s, 823,3 kB/s). A USB atende, com
folga de 908 / 823 = **1,10**. Em 300 s, com log e recepção de 100 linhas/s, o driver recusou 4 de 384.102 linhas
(1 em 96.000), sem nenhuma linha estragada. **Decisão do usuário: aceitar.** Descartar e contar é o que o RA-03
já prevê. Não houve buffer de 16 KiB nem pacote mais curto.

### C4. Plano §4 × arquivos que precisam mudar

O plano dá à 2A "`hardware/CLAUDE.md` (só a linha 'Comunicação')". Essa linha não existe. O que precisa mudar
lá é o "Escopo do circuito" (180 Ω, 1 kΩ + 22 nF, 10 µF/R_s 10 kΩ) e a verificação 7 ("picos do Wi-Fi"); ver
linhas K. O `firmware/CLAUDE.md` é da 2B. **Proposta:** a 2A aplica todas as linhas K; a 2B aplica as linhas F.

**Decisão do usuário (03/12/2026): aplicar essa proposta.**

### Observações (sem conflito com RQ, decididas por D4 ou só registradas)

- **RA-05 × K fixo (D4).** Com K = 2000/150 fixo, trocar o burden por R' exige ajustar G_p = 150/R' por
  CFG_ESCRITA, sem reprogramar. Dentro da faixa de 0,5 a 2,0: R' = 150/2,0 = 75 Ω até 150/0,5 = 300 Ω. O RA-05
  continua atendido, mas o ganho fica dividido entre trocar a faixa e calibrar o sensor. O `rBurdenOhm` do K8 do
  levantamento sai, pela D4.
- **Destinos.** O limite de 2 destinos (RI-07, DEC-04) vinha da CPU da MU (RTA). Com a D2, a MU envia uma vez.
  **Proposta:** sem limite, com o Módulo 2 obrigatório. O NACK por 3 destinos sai do VT-07.
- **Achados fora do pedido (não entram na lista; só aviso).** O Cenário 3 (`03_descricao_geral.tex:172`) diz que a
  gravação ocorre "apenas no estado DESABILITADO"; pela DEC-43, ela também ocorre em ERRO. A capa
  (`00_capa.tex:59`) para na versão 1.1, e as revisões de 05/11 e 26/11 não ganharam linha no histórico.

---

## 2. Contas

### 2.1 Vazão na USB (PR-13, medida na Etapa 0)

```text
Pacote MED_EVENTO típico (Apêndice, 09_apendices.tex:256): ≈ 540 B + '\n' = 541 B
Pior caso: os campos no máximo (idMU com 16 caracteres; sequencia, indicePrimeiraAmostra, versaoConfig e
  pacotesDescartados com 10 dígitos; timestamp com 19; 3 fases em fasesDisparadas, fasesAtivas e saturado;
  9 amostras de "-18.000" e 12 valores de "18.000"), serializado sem espaços: 642 B + '\n' = 643 B
Taxa em EVENTO: 1280 linhas/s (C3)
Típico:   1280 × 541 = 692.480 B/s = 5,54 Mbit/s
Pior:     1280 × 643 = 823.040 B/s = 6,58 Mbit/s (× 1,0017 do RD-01 = 824.439 B/s)
Bus: USB 2.0 full-speed, 12 Mbit/s (datasheet v1.5, p.53; TRM v1.2, cap. 32, p.1027-1028)
Ocupação do bit rate bruto: 6,58 / 12 = 55 %
```

Medido na Etapa 0 (`RESULTADO.md`):

```text
Teto com linhas de 643 B: 908 a 911 kB/s → folga 908 / 823 = 1,10
Linha máxima que cabe no teto a 1280/s: 908.000 / 1280 = 709 B
Maior MED_EVENTO do serializador do projeto (mu_pacote.c), com idMU de 16 caracteres: 663 B + '\n' = 664 B
  (com K = 2000/150 a maior corrente da cadeia passou de 91,021 A a 109,225 A; antes eram 636 B. Só acima de
  100 A, com ganho perto de 2. Etapa 2B, firmware/CLAUDE.md)
  A Etapa 0 testou 643 B; os 664 B ainda não foram medidos na USB.
  1280 × 664 = 849.920 B/s; folga 908.000 / 849.920 = 1,07; abaixo dos 709 B por linha
Recusas: 4 em 384.102 linhas em 300 s = 1 em 96.000 (linhas inteiras, visíveis pela sequência); 0 estragadas
Buffer de transmissão de 8192 B: 8192 / 823.040 = 10,0 ms de pausa do PC (a maior pausa vista foi 8,95 ms)
Escrita de uma linha: no máximo 53 µs; CPU da aplicação de teste: 15,7 % (com log e recepção de 100 linhas/s)
```

Uma consequência para os ensaios: em 20 eventos de 1 s (VT-05), saem 20 × 1280 = 25.600 MED_EVENTO. A chance de
pelo menos uma recusa é 1 − e^(−25.600/96.000) = 1 − e^(−0,267) = 23 %. Por isso a continuidade dos índices
do RI-11 fica entre pacotes de sequência consecutiva (T23b). Sentido PC → MU, pior caso pela PR-07: 100 linhas/s × 1024 B = 102.400 B/s = 0,82 Mbit/s. Ele
divide o mesmo barramento (a USB é half-duplex).

### 2.2 Interrupções da USB e T_PROC

O driver `usb_serial_jtag` do IDF v6.1 copia no máximo 64 B do anel para a FIFO a cada interrupção
`SERIAL_IN_EMPTY` (`usb_serial_jtag.c:30` e `:61-85`; TRM p.1027: payload de até 64 B). Contas:

```text
Interrupções por segundo em EVENTO: 823.040 / 64 = 12.860 (pior); 692.480 / 64 = 10.820 (típico)
Menor intervalo entre duas (só os bits de dados de um pacote a 12 Mbit/s; o real é maior):
  T_USB ≥ 64 × 8 / 12.000.000 = 42,7 µs
R_PROC sem a ISR_WIFI (fórmula de 05:303-306): 0,158 + 0,020 + 0,002 + 0,005 = 0,185 ms
Com a ISR_USB: R = 0,185 + ⌈R / 0,0427⌉ × C_USB
  Para R ≤ 0,200: ⌈0,200 / 0,0427⌉ = ⌈4,68⌉ = 5  →  0,185 + 5 × C_USB ≤ 0,200  →  C_USB ≤ 3 µs
```

Pela fórmula pessimista, a ISR da USB só cabe no orçamento de 0,200 ms se custar até 3 µs. A verificação do
RD-07(a) é pelo R_PROC medido (DEC-47), e a fórmula fica como limite. **Passa a depender de medição:** C_USB e
R_PROC em EVENTO com a USB transmitindo (VT-08). O teto do RD-04 continua em 0,2174 ms.

### 2.3 Utilização sem wifi, tcpip e T_TX pela rede

Fonte: `firmware/modulo1/ferramentas/registros/20261105_174627_rta-recuperar-carga_cfg-rajada_cc752a4-dirty.log`,
linhas 8 a 66 (U = 100 % − IDLE). A Tab. RTA do TR-01 traz 12,6 / 37,1 / 46,9 / 65,1 %; este registro dá
12,56 / 37,01 / 46,69 / 65,07 %. A diferença é de até 0,2 ponto, e uso o registro porque ele separa por tarefa. Nesse ensaio,
CFG e log já passavam pela USB (bancada), então a ISR da USB para essas linhas já está dentro dos números.

| Cenário | U medido | wifi | tcpip | T_TX | **U sem rede** = medido − (wifi + tcpip + T_TX) |
|---|---:|---:|---:|---:|---:|
| NORMAL, T_normal = 50 ms | 12,56 | 0,40 | 0,50 | 0,10 | 12,56 − 1,00 = **11,56 %** |
| NORMAL, T_normal = 1 ms | 37,01 | 0,50 | 14,90 | 5,26 | 37,01 − 20,66 = **16,35 %** |
| EVENTO | 46,69 | 0,45 | 19,43 | 6,79 | 46,69 − 26,67 = **20,02 %** |
| EVENTO + CFG_ESCRITA a cada 10 ms | 65,07 | 0,62 | 21,36 | 7,84 | 65,07 − 29,82 = **35,25 %** |

Custo novo da USB, pela Etapa 0. A CPU da aplicação de teste a 1280 linhas/s de 643 B (escrita, ISR, despertar
do temporizador e montagem da linha) foi de 12,8 % com log e de 15,7 % com log e recepção de 100 linhas/s. Uso
esses valores como teto do custo da USB: no firmware, a montagem do pacote já está no T_PROC, contado na coluna
"sem rede". Nos cenários NORMAL, escalei pelos bytes por segundo (estimativa):

| Cenário | Bytes/s na USB | Custo da USB | U estimada |
|---|---:|---:|---:|
| NORMAL 50 ms | 20 × 301 = 6.020 | 15,7 × 6.020 / 823.040 = 0,11 % | 11,56 + 0,11 = **11,67 %** |
| NORMAL 1 ms | 1000 × 301 = 301.000 | 15,7 × 301.000 / 823.040 = 5,74 % | 16,35 + 5,74 = **22,09 %** |
| EVENTO | 823.040 (pior caso) | 12,8 % (medido) | 20,02 + 12,8 = **32,82 %** |
| EVENTO + CFG a cada 10 ms | 823.040 + recepção | 15,7 % (medido) | 35,25 + 15,7 = **50,95 %** |

O MED_PERIODICA do Apêndice tem 300 B sem espaços, ou 301 B com o '\n'. O T_LED (9,28 % no último cenário) ainda
inclui a espera ativa na UART de 115200 baud (DEC-49), que sai com o log na USB; não descontei, para ficar do lado
seguro. **RD-07:** o pior cenário fica em 50,95 %, com 70 − 50,95 = 19,05 pontos de margem. A utilização não é o
problema; o ponto crítico é a ISR da USB no T_PROC (2.2), que a Etapa 0 não mediu.

**Passa a depender de medição (VT-08):** a utilização no firmware real, C da ISR_USB, R_PROC com a USB, T_CFG lendo
a USB (os 6,638 ms incluíam a preempção pelo tcpip, de prioridade 18), T_LED sem a espera ativa da UART e a
parcela T_ponte [C1].

### 2.4 Hardware (D4; contas do `hardware/etapa1_levantamento.md`, K2–K5)

```text
K = 2000 / 150 Ω = 13,33 A/V                       (antes 2000/180 = 11,11 A/V)
Senoide de 10 A: 10 × √2 × 150 / 2000 = 1,061 V de pico → 1,65 ± 1,061 V (0,589 a 2,711 V); 2,12 Vpp
Fator de crista 1,8: 1,8 × 10 × 150 / 2000 = 1,350 V → 0,300 a 3,000 V
2,12 Vpp no barramento → 2,12/2/√2 × 13,33 = 9,99 A RMS; 2,5 Vpp → 1,25/√2 × 13,33 = 11,79 A RMS
Fator de crista máximo nominal: 1,65 / (10 × 150/2000) = 1,65 / 0,75 = 2,2 (sem o erro de ±40 mV do ADC)
Resolução nominal: (3300/4095 mV) / 150 Ω × 2000 = 10,7 mA/LSB; pela curva medida (0,994 mV/código,
  firmware/CLAUDE.md): 0,994 / 150 × 2000 = 13,3 mA/código
Burden a 10 A: (10/2000)² × 150 = 3,75 mW (antes 4,5 mW)
RC: f_c = 1/(2π × 4,7 kΩ × 4,7 nF) = 7205 Hz; em 600 Hz: 1 − 1/√(1 + (600/7205)²) = 0,34 %
Acoplamento CA (K2): relé fechado 1/(2π × 11,05 kΩ × 22 µF) = 0,655 Hz; aberto 1/(2π × 22,05 kΩ × 22 µF) = 0,328 Hz
Gerador para 2,12 Vpp no barramento (relé fechado, ganho 10/11,05 = 0,905): 2,12 / 0,905 = 2,34 Vpp
```

---

## 3. TR-01 (`latex/secoes/`)

Legenda de origem: **D1–D4** (plano); **K…** (`hardware/etapa1_levantamento.md` §4/§7); **CK6** (`hardware/layout/checklist.md`
§6); **C1/C2** (Seção 1); **IS** (`docs/interface_serial.md`).

### 3.1 Requisitos (`04_requisitos.tex`)

| # | Local | Texto atual | Texto proposto | Origem |
|---|---|---|---|---|
| T01 | `:66` eq. (c4) | `K = \frac{2000}{\SI{180}{\ohm}} = \SI{11,11}{\ampere\per\volt}` | `K = \frac{2000}{\SI{150}{\ohm}} = \SI{13,33}{\ampere\per\volt}` | D4, K4 |
| T02 | `:301-302` RE-01 enunciado | "…verificar a integridade e a validade da configuração armazenada, iniciar a conexão Wi-Fi sem aguardá-la e preencher os buffers…" | "…verificar a integridade e a validade da configuração armazenada e preencher os buffers…" (a USB não tem conexão a esperar) | D1 |
| T03 | `:310` RE-01 critério | "…(sem contar a conexão Wi-Fi)." | "…, com ou sem a ponte lendo a USB." | D1 |
| T04 | `:336-337` RE-04 enunciado | "…independentemente de a conexão Wi-Fi estar estabelecida." | "…independentemente de a ponte estar lendo a USB." | D1 |
| T05 | `:342-343` RE-04 critério | "Com o roteador desligado, a MU entra em NORMAL (LED verde, log) e passa a publicar assim que o roteador é ligado, sem reinicialização." | "Com a ponte parada, a MU entra em NORMAL (LED verde) e passa a publicar assim que a ponte abre a porta, sem reinicialização." | D1 |
| T06 | `:440-442` RE-13 enunciado | "…ao perder a conexão Wi-Fi, permanecer no estado em que está, continuar a aquisição, a detecção e a numeração de sequência, contar os pacotes não transmitidos e tentar reconectar automaticamente." | "…quando a ponte deixar de ler a USB (programa parado ou porta fechada), permanecer no estado em que está, continuar a aquisição, a detecção e a numeração de sequência, contar os pacotes não transmitidos e retomar a transmissão sozinha quando a leitura voltar." | D1 |
| T07 | `:443` RE-13 justificativa | "A falta de rede não invalida…" | "A falta da ponte não invalida…" | D1 |
| T08 | `:447-449` RE-13 critério | "Desligando o roteador por 30 s: …após religar, o primeiro pacote recebido…" | "Parando a ponte por 30 s: …após reiniciá-la, o primeiro pacote recebido…" (resto igual) | D1 |
| T09 | `:484-499` RD-03 | 12 ms até o enfileiramento | **[C1]** Sem mudança de texto; acrescentar à justificativa: "A parcela da USB e da ponte até o switch é o RD-09 (DEC-53)." | C1, D3 |
| T10 | após `:536` (novo) **RD-09** | — | **[C1]** "O Módulo 1 deve entregar ao switch o primeiro MED_EVENTO em no máximo 6 ms após o seu enfileiramento na MU (fila de T_TX, USB e ponte)." Justificativa: "Parcela do Módulo 1 que vai até o switch (DEC-53); não é calculável (Linux e Python), só medida." Origem: RQ-08; DEC-53. Prioridade: M. Critério: "Nos 20 degraus de VT-05: máximo ≤ 6 ms. Método na etapa 3: CMD DEGRAU enviado pela ponte; RTT da resposta e timestamps da MU separam a ida e a volta pela USB; a ponte registra a leitura e o sendto." Verificação: T – VT-05, VT-08. | C1, D3 |
| T11 | `:530-531` RD-06 justificativa | "O desempenho do Wi-Fi não é garantido por cálculo…" | "O desempenho da USB, da ponte e do switch não é garantido por cálculo…" | D1 |
| T12 | `:542-543` RD-07 justificativa | "…e reserva capacidade para a pilha Wi-Fi." | "…e reserva capacidade para a escrita na USB (driver e interrupções)." | D1 |
| T13 | `:569-573` RI-01 | "…com burden de 180 Ω ± 1 %… a excursão no ADC fica em 1,65 V ± 1,27 V." | "…com burden de 150 Ω ± 1 % (secundário na ponta e no corpo do P2, anel vazio)… a excursão no ADC fica em 1,65 V ± 1,06 V com senoide de 10 A e ± 1,35 V com fator de crista 1,8." | D4, K4, §7 (pinagem) |
| T14 | `:593` RI-03 enunciado | "…escala nominal de 2,5 V pico a pico no barramento de teste." | "…escala nominal de 2,12 V pico a pico no barramento de teste (10 A RMS)." | D4, K4 |
| T15 | `:597-598` RI-03 critério | "…senoide de 2,5 V pico a pico publicada como ≈ 9,8 A RMS…" | "…senoide de 2,12 V pico a pico publicada como ≈ 10,0 A RMS…" | D4, 2.4 |
| T16 | `:602-605` RI-04 enunciado | "…disponibilizar no conector J7 os pontos de teste GPIO21…, GPIO22…, GPIO3… e GND…" | "…disponibilizar, nos pinos da WeAct, os pontos de teste GPIO21…, GPIO22… e GPIO3…, com GND acessível no plano exposto da borda esquerda…" | D4 (J7 retirado), CK6 |
| T17 | `:610` RI-04 critério | "Inspeção do conector…" | "Inspeção dos pinos…" | D4 |
| T18 | `:615` RI-05 | "…registrar no log serial (GPIO16/17)…" | "…registrar no log, em linhas na USB Serial/JTAG que não comecem por '{', sem bloquear (IS)…" | D4 (J8 retirado), K6 |
| T19 | `:629` subtítulo | "Wi-Fi" | "USB e ponte" | D1 |
| T20 | `:631-642` **RI-06** (substituído no mesmo ID) | "…conectar-se como estação Wi-Fi… roteador dedicado… IPv4 estático… economia de energia…" | "O Módulo 1 deve ligar a MU ao notebook-ponte pela USB Serial/JTAG da WeAct (CDC-ACM), com uma mensagem por linha terminada em `\n`, JSON começando por '{' e log nas demais linhas, escrevendo cada linha inteira ou nenhuma, sem bloquear (Apêndice, IS)." Justificativa: "Autorização do professor (03/12/2026); a USB já alimenta a placa e não precisa de hardware." Origem: DEC-51, DEC-55. Critério: "Inspeção do firmware e da ponte; em VT-04 e VT-05, 100 % das linhas recebidas pela ponte classificadas sem erro." Verificação: I; T – VT-04, VT-05. | D1, IS |
| T21 | `:644-656` RI-07 | "…enviar MED_* por UDP, endereçados individualmente ao Módulo 2 (destino obrigatório) e a no máximo 1 destino opcional configurável." Critério: "…CFG_ESCRITA com 3 destinos recebe NACK." | "O Módulo 1 deve enviar cada MED_* por UDP a partir do notebook-ponte, um datagrama por pacote, endereçado individualmente a cada destino do arquivo de configuração da ponte (o Módulo 2 obrigatório)." Justificativa: tirar a parte das 2 destinações e da RTA. Critério: "Captura nos receptores mostra os pacotes em cada destino configurado e em nenhum outro." Origem: RQ-04; RQ-05; DEC-52. Verificação: T – VT-04. | D2 |
| T22 | `:658-674` RI-08 | "…por TCP, na porta 5000, uma mensagem JSON por linha… até 2 conexões… keepalive…" | "O Módulo 1 deve receber CMD e CFG_ESCRITA e enviar as respostas por TCP na porta 5000 do notebook-ponte (o resto igual: uma mensagem JSON por linha, até 1024 bytes, 2 conexões, keepalive), repassando cada linha à MU pela USB e devolvendo cada resposta à conexão que a enviou." Critério: acrescentar "duas conexões com o mesmo idRequisicao recebem cada uma a sua resposta"; "a queda de 30 s do roteador" → "a parada de 30 s da ponte". | D1, IS |
| T23b | `:709-710` RI-11 critério | "…índices de amostra contínuos entre pacotes consecutivos recebidos…" | "…índices de amostra contínuos entre pacotes recebidos de sequência consecutiva (uma recusa da USB aparece como salto de sequência e de `pacotesDescartados`)…" | Etapa 0 (2.1) |
| T23 | `:704` RI-11 | "…em um único datagrama de até 1472 bytes." | "…em um único datagrama de até 1472 bytes (uma linha de até 1473 bytes com o `\n` na USB)." | D2, IS |
| T24 | `:761` Tabela de parâmetros | linha `destinos` | **Retirar a linha.** | D2 |
| T25 | `:883-888` RR-02 | "…usar somente Wi-Fi… Decisão de projeto; não há interfaces cabeadas." Origem "§3.2; §6.1" | "…usar somente a USB Serial/JTAG da WeAct, ligada ao notebook-ponte, como interface de comunicação; a rede (UDP/TCP no switch) é da ponte." Justificativa: "Autorizado pelo professor em 03/12/2026, no lugar do Wi-Fi (DEC-51)." Origem: "§3.2; §6.1; DEC-51" | D1 |
| T26 | `:902-907` RR-04 | "…resistor de 1 kΩ em série, capacitor de 22 nF C0G… BAT85…" Justificativa: "…isolamento do ruído do Wi-Fi." | "…resistor de 4,7 kΩ em série, capacitor de 4,7 nF C0G… BAT85S…" Justificativa: "Anti-aliasing parcial (f_c = 1/(2π·4,7 kΩ·4,7 nF) ≈ 7,2 kHz), proteção do ADC (corrente de grampeamento ≤ 0,05 mA a 20 A no primário, K5) e isolamento do ruído digital da WeAct." | D4, K5 |
| T27 | `:913-914` RR-05 | "…sem carga externa nos pinos de strapping (GPIO4, 5, 9 e 15) e sem uso dos pinos USB (GPIO12 e 13)." | "…sem carga da placa nos pinos de strapping (GPIO4, 5, 8, 9 e 15; o GPIO8 só tem o LED WS2812 e o pull-up de 10 kΩ da própria WeAct) e sem ligação da placa aos pinos USB (GPIO12 e 13), que levam a comunicação à USB-C da WeAct." | D4, K9, D1 |
| T28 | `:921-927` RR-06 | "…furos de 0,8 mm a 1,3 mm com anel de pelo menos 0,6 mm, plano de GND…" Justificativa: "…e desempenho do rádio." | Acrescentar: "trilha mínima de 0,5 mm, isolação mínima de 0,4 mm, sem vias, entalhes na borda para o bico dos jacks e área sem cobre ao lado da antena". Furos: "0,8 a 1,3 mm com anel ≥ 0,6 mm, exceto as barras a 2,54 mm (pad de 2,1 mm, anel de 0,55 mm); fora da faixa: guias do jack (1,2 mm, sem cobre), TP1 (2,0 mm) e furos M2.5 (2,7 mm)". Justificativa: "Processo de fabricação disponível (a área sem cobre sob a antena vem da versão com Wi-Fi)." Critério: "Inspeção do layout: DRC sem erros e paridade 0 (`hardware/layout/checklist.md`)." | D4, CK6 |
| T29 | `:934` RR-07 justificativa | "…drivers de ADC contínuo, Wi-Fi, NVS e watchdog." | "…drivers de ADC contínuo, USB Serial/JTAG, NVS e watchdog." | D1 |
| T30 | `:977-995` RS-03 e RS-04 | entrada externa de 9 a 18 V; corrente reversa na USB | **Retirar** e marcar na ficha "Retirado em 26/11/2026: a placa não tem entrada externa (DEC-54)". Manter os IDs, sem reaproveitá-los. | D4 |
| T31 | `:1033-1040` RA-02 | "…tentar reconectar o Wi-Fi automaticamente… Reconexão em até 30 s após o retorno do roteador em 5 de 5 tentativas." | "…retomar a transmissão automaticamente quando a ponte voltar a ler a USB, sem reinicialização e sem interromper a aquisição e a detecção." Critério: "Com a ponte reiniciada 5 vezes, o primeiro MED_* chega ao receptor em até 1 s após a ponte reabrir a porta, em 5 de 5 tentativas." Origem: DEC-20, DEC-51. | D1 |
| T32 | `:1043-1045` RA-03 | "…quando a fila estiver cheia ou não houver rede, descartar o pacote…" | "…quando a fila estiver cheia ou a USB não aceitar a linha inteira (ponte sem ler), descartar o pacote…" | D1, IS |
| T33 | `:1047` RA-03 justificativa | "…o caminho crítico nunca espera pela rede." | "…o caminho crítico nunca espera pela USB nem pela ponte." | D1 |
| T34 | `:1066-1067` RA-05 justificativa | "Manutenibilidade." | "Manutenibilidade: com K fixo (DEC-54), um burden R' exige G_p = 150/R' por CFG_ESCRITA, sem reprogramar; com G_p de 0,5 a 2,0, R' vai de 75 a 300 Ω." | D4 |

### 3.2 Demais seções

| # | Local | Texto atual | Texto proposto | Origem |
|---|---|---|---|---|
| T40 | `00_capa.tex:59-63` | histórico só até 1.1 | Nova linha "1.2 \| <data da aplicação> \| Comunicação pela USB e ponte no notebook (DEC-51 a DEC-55); hardware da placa produzida (DEC-54); …". Em `preambulo.tex:76-77`, `\versaodoc` = 1.2 e `\datadoc` | D1–D4 |
| T41 | `preambulo.tex:94-95` | `\TMum` 12 ms; `\TMumcalc` 11,16 ms | **[C1]** Mantém. Novo `\Tponte` = 6 ms e `\TMumtotal` = 18 ms | C1 |
| T42 | `01_introducao.tex:22` | "publica telemetria, por Wi-Fi, para os outros módulos" | "publica telemetria, pela USB e por uma ponte no notebook ligada a um switch, para os outros módulos" | D1 |
| T43 | `01_introducao.tex:37-43` (fronteiras) | "O compromisso temporal do Módulo 1 termina na colocação do pacote na fila… A transmissão por Wi-Fi, o processamento do Módulo 2…" | **[C1]** "O compromisso temporal do Módulo 1 termina na saída do datagrama do notebook-ponte para o switch (DEC-53): o enfileiramento na MU é calculado (RD-03) e a USB e a ponte são medidas (RD-09). O switch e os Módulos 2 e 6 compõem o restante do orçamento…" | D3, C1 |
| T44 | `01_introducao.tex:55` | "Interfaces cabeadas (Ethernet, CAN, RS-485)." | "Interfaces cabeadas na MU além da USB (Ethernet, CAN, RS-485)." | D1 |
| T45 | `01_introducao.tex:112, 114` | linhas STA e SSID | Retirar as duas. Acrescentar "CDC-ACM: classe USB de porta serial virtual" e "Ponte: programa no notebook que liga a USB da MU ao switch (UDP/TCP)". | D1 |
| T46 | `02_referencias.tex:41-42` | "Tópicos: ADC continuous mode, FreeRTOS, Wi-Fi, NVS, Task Watchdog Timer, lwIP…" | "Tópicos: ADC continuous mode, FreeRTOS, USB Serial/JTAG, NVS, Task Watchdog Timer…". Citar o TRM, cap. 32 (p.1027-1028), no RI-06. | D1 |
| T47 | `03_descricao_geral.tex:23-36` Fig. contexto | MU "(Wi-Fi STA)" ↔ "Roteador Wi-Fi 2,4 GHz dedicado" ↔ M2/M6/cliente | MU "(USB CDC)" → "Notebook (ponte)" → "Switch 6 portas (IPv4 estático)" ↔ M2/M6/cliente; MU–ponte "USB: linhas JSON e log"; ponte–switch "UDP: MED_*; TCP 5000: CMD, CFG". A caixa "Escopo do Módulo 1" passa a incluir a ponte (D3). | D1, D3 |
| T48 | `03_descricao_geral.tex:46-53` | "A comunicação usa somente Wi-Fi, com um roteador dedicado… A MU usa endereço IP fixo, aceita conexões TCP na porta 5000 e envia…" | "A MU fala só pela USB com um programa-ponte no notebook (DEC-51). A ponte envia a telemetria por UDP endereçado (unicast) a cada destino do seu arquivo de configuração, porque o TCP bloquearia os pacotes seguintes durante a retransmissão; a parametrização e os comandos chegam por TCP na porta 5000 do notebook e seguem pela USB. O switch não tem DHCP: os PCs usam IPv4 estático, e a MU não tem IP (DEC-52). Por padrão, a telemetria vai à porta 5001 do Módulo 2." | D1, D2 |
| T49 | `03_descricao_geral.tex:64, 78, 79` Fig. arquitetura | "Burden 180 Ω"; "gerenciador de parâmetros (TCP)"; "fila e transmissão Wi-Fi (T_TX)" | "Burden 150 Ω"; "gerenciador de parâmetros (USB)"; "fila e escrita na USB (T_TX)" | D4, D1 |
| T50 | `03_descricao_geral.tex:134` | "Comunicação somente por Wi-Fi 2,4 GHz (RR-02)." | "Comunicação somente pela USB, com a ponte no notebook (RR-02)." | D1 |
| T51 | `03_descricao_geral.tex:137-138` | "Alimentação por USB-C (5 V) e/ou entrada externa de 9 a 18 V CC…(RS-01, RS-03)." | "Alimentação só pela USB-C (5 V) da WeAct, que também leva a comunicação; sem fonte ligada à rede e sem bateria interna (RS-01)." | D4 |
| T52 | `03_descricao_geral.tex:147-148` | "Roteador Wi-Fi dedicado, 2,4 GHz, sem outro tráfego…" | "Notebook-ponte (Fedora, Python 3 + pyserial) e switch não gerenciável de 6 portas, sem DHCP e sem outro tráfego relevante durante os ensaios de tempo." | D1, P1, P2 |
| T53 | `05_justificativa_temporal.tex:18-21` | "Rede, Módulo 2 e Módulo 6 – dependem de medição. O Wi-Fi não é determinístico…" | **[C1]** "USB, ponte, Módulo 2 e Módulo 6 – dependem de medição. A USB e o notebook não são determinísticos; a parcela até o switch tem limite medido (RD-09), e o saldo de 14 ms é dos Módulos 2 e 6." | D3, C1 |
| T54 | `05:49-51` RC | "f_c = 1/(2π·1 kΩ·22 nF) ≈ 7,23 kHz… 1 − 1/√(1+(600/7234)²) ≈ 0,34 %" | "f_c = 1/(2π·4,7 kΩ·4,7 nF) ≈ 7,20 kHz… 1 − 1/√(1+(600/7205)²) ≈ 0,34 %" | D4, 2.4 |
| T55 | `05:238-239` legenda da Tab. de tarefas | "…(VT-08 parcial, sem o rádio transmitindo)…" | "…(VT-08 parcial, com a telemetria no loopback da pilha de rede, retirada); T_TX, ISR_USB, T_CFG e T_LED serão medidos de novo com a USB…" | D1, 2.3 |
| T56 | `05:248` | linha ISR_WIFI | **Substituir** por "ISR_USB \| Driver USB Serial/JTAG: copia até 64 B entre o anel e a FIFO \| pacote USB \| ≥ 0,0427 \| – \| ISR \| a medir (e)" | 2.2 |
| T57 | `05:250, 253, 255` | linhas wifi, sys_evt e tiT | **Retirar** (sys_evt só sai se a 2B confirmar que o laço de eventos padrão deixa de ser criado; senão fica, com 0,00 %). | D1 |
| T58 | `05:254` T_TX | "Retira da fila e envia por UDP a cada destino \| por pacote \| P_q/n_d \| – (rede) \| 19 \| 2,847 por pacote" | "Retira da fila e escreve a linha inteira na USB, sem bloquear (RA-03) \| por pacote \| P_q \| – (RD-09) \| 19 \| a medir (e)" | D1, D2 |
| T59 | `05:256` T_CFG | "Servidor TCP; valida…" | "Lê linhas da USB; valida…" (C = 6,638 ms fica como limite até a nova medição) | D1 |
| T60 | `05:257` T_LED | "LED, log e estatísticas" | "LED, log (na USB, sem bloquear) e estatísticas" | D4, IS |
| T61 | `05:262-272` notas | "n_d é o número de destinos UDP (1 ou 2…)"; "As prioridades das tarefas wifi e tiT são as padrão… (PA-07)"; "A tarefa T_TX e a pilha de rede não têm prazo…" | Retirar a nota de n_d e a frase das prioridades wifi/tiT. Trocar por: "T_TX não tem prazo dentro de RD-03; seu tempo entra em RD-09 [C1]." | D1, D2 |
| T62 | `05:273-278` nota d | "(ensaio rta: ADC simulado, telemetria no loopback, rádio sem transmitir)… T_TX inclui a espera pela pilha TCP/IP no loopback." | "(ensaio rta de 05/11/2026, com a pilha de rede no loopback, que saiu; a refazer com a USB em VT-08)". Retirar a frase do T_TX. | D1 |
| T63 | `05:303-306` R_PROC | `0,158 + 0,020 + 0,002 + 0,005 + 0,010 (Wi-Fi) = 0,195 ms` | `R = 0,158 + 0,020 + 0,002 + 0,005 + ⌈R/0,0427⌉·C_USB`; sem a USB, 0,185 ms; cabe em 0,200 ms se C_USB ≤ 3 µs (Seção 2.2). Verificação pelo R medido (DEC-47). | 2.2 |
| T64 | `05:314-339` Tab. RTA | coluna n_d; nota "1 destino… loopback… 2 e 3 destinos… 68,4 e 92,7 %… limite de RI-07" | Retirar a coluna n_d e a frase dos destinos. Acrescentar a coluna "U sem rede" (11,56 / 16,35 / 20,02 / 35,25 %) e a nota: "Sem wifi, tcpip e T_TX pela rede; falta somar T_TX e ISR_USB na USB (VT-08)." | 2.3 |
| T65 | `05:349-354` conclusão 2 | "…(DEC-49). A margem de 4,9 pontos percentuais, o rádio transmitindo e os 2 destinos dependem de VT-08 com o roteador (PA-05, PA-08)…" | "Sem a pilha de rede, o pior cenário vai a 35,25 % + o custo da USB, que cabe em 70 % enquanto 1280·C_TX + 10.820·C_ISR ≤ 0,3475 s/s (VT-08, PA-07). O ponto crítico é a ISR da USB em R_PROC." | 2.2, 2.3 |
| T66 | `05:366-367, 374-376` eq. e Fig. orçamento | `T_M1 ≤ 12`; "≤ 20 (Módulos 2 e 6)" | **[C1]** `T_M1 = T_fila + T_ponte ≤ 12 + 6 = 18`; bloco do restante "≤ 14". Na equação, `T_rede,1→2` passa a ser só a travessia do switch até o Módulo 2. | C1, D3 |
| T67 | `05:393-395` Tab. orçamento | T_M1 = 12 por cálculo; "T_rede,1→2: Medição. Inclui T_TX, lwIP, Wi-Fi da MU, roteador e recepção no Módulo 2." | **[C1]** Linha T_fila (12 ms, cálculo); linha nova T_ponte (6 ms, medição, RD-09: T_TX, USB, notebook); T_rede,1→2 = "switch e recepção no Módulo 2"; saldo de 14 ms (Módulos 2 e 6). | C1, D3 |
| T68 | `05:404-405` | "Se o Wi-Fi não sustentar limites máximos repetíveis… reaberta (PA-05)." | "Se a USB e a ponte não sustentarem limites máximos repetíveis (RD-09), a forma da ligação deverá ser reaberta (PA-05)." | D1 |
| T69 | `05:442-444` | "A variação (jitter) e as perdas no Wi-Fi não têm critério…" | **[C2]** "…as perdas entre a MU e os receptores (USB, ponte e switch) não têm critério…" | C2 |
| T70 | `05:479-480` | "…(fila cheia ou sem rede)…" | "…(fila cheia ou USB sem leitura)…" | D1 |
| T71 | `05:535, 542` Fig. perda | "PERDA NA ORIGEM (SEM REDE)"; "Wi-Fi caiu: seq 1044 a 1300…" | "PERDA NA ORIGEM (PONTE PARADA)"; "Ponte parada: seq 1044 a 1300…" | D1 |
| T72 | `06_maquina_estados.tex:7-8` | "A perda de Wi-Fi não é um estado (RE-13)." | "A parada da ponte (USB sem leitura) não é um estado (RE-13)." | D1 |
| T73 | `06:64` T01 | "iniciar ADC, Wi-Fi e LED azul" | "iniciar ADC, USB e LED azul" | D1 |
| T74 | `06:67` T04 | "…(com ou sem Wi-Fi)" | "…(com ou sem a ponte)" | D1 |
| T75 | `06:81-82` | "A queda do Wi-Fi mantém o estado (RE-13, VT-12)." | "A parada da ponte mantém o estado (RE-13, VT-12)." | D1 |
| T76 | `07_verificacao.tex:15-16` | "…amplitude no barramento de no máximo 2,5 V pico a pico." | "…amplitude no barramento de no máximo 2,12 V pico a pico (10 A RMS; gerador a 2,34 Vpp com o relé fechado)." | D4, K3 |
| T77 | `07:17-18` | "Receptor de teste no PC (mesmo roteador) que registra…" | "Ponte no notebook e receptor de teste num PC do switch (IPv4 estático), que registra…" | D1, P2 |
| T78 | `07:49` VT-05 | latência até GPIO21 | **[C1]** Acrescentar: "Parcela RD-09: CMD DEGRAU pela ponte, com hora do notebook no envio, na resposta e no primeiro MED_EVENTO, e os timestamps da MU." | C1 |
| T79 | `07:51` VT-07 | "…3 destinos (NACK)…" | Retirar "3 destinos (NACK)". | D2 |
| T80 | `07:52` VT-08 | "…em EVENTO e NORMAL com 1 e 2 destinos…" | "…em EVENTO e NORMAL com a USB transmitindo (T_TX, ISR_USB)…; parcela RD-09." | D1, D2, C1 |
| T81 | `07:54` VT-10 | "USB, entrada externa (9, 12 e 18 V)…" | **Retirar** ("Retirado: sem entrada externa"). Em `07:8-10` e `08:10`, "VT-01 a VT-12 verificam ao menos um requisito" → "…exceto VT-10, retirado". | D4 |
| T82 | `07:56` VT-12 | "Roteador desligado por 30 s (5 vezes); MU ligada sem roteador…" | "Ponte parada por 30 s (5 vezes); MU ligada sem a ponte…" | D1 |
| T83 | `08_rastreabilidade.tex` (gerado) | linhas de RI-06/07/08, RR-02, RR-06, RS-03/04, RA-02/03 | **Não editar à mão**: rodar `latex/scripts/gera_rastreabilidade.py` depois das fichas. Conferir RI-07 (sai VT-07), RS-03/04 (retirados) e o novo RD-09 em RQ-08. | D1–D4 |
| T84 | `09_apendices.tex:23` PR-06 | "Prioridades padrão do ESP-IDF: tarefa wifi 23 e tiT 18." | **Retirar** (sem pilha de rede). | D1 |
| T85 | `09:25` PR-08 | "Roteador dedicado, sem tráfego concorrente…" | "Switch dedicado e notebook-ponte sem outra carga relevante durante os ensaios de tempo." | D1, P2 |
| T86 | `09:27` PR-10 | "A rede Wi-Fi é protegida pelo WPA2 do roteador dedicado…" | "A rede do switch é física e isolada; não há autenticação na camada de aplicação; comandos '!' só pela porta local da ponte (IS)." Afeta: RI-06, RI-08. | D1, IS |
| T87 | após `09:29` (novas) | — | **PR-13**: "A USB Serial/JTAG sustenta 1280 linhas/s de até 643 B (823 kB/s) da MU ao notebook, com teto medido de 908 kB/s (folga de 1,10) e recusas isoladas de cerca de 1 em 96.000 linhas, contadas em `pacotesDescartados` (Etapa 0, 03/12/2026). O máximo do serializador é de 664 B (só acima de 100 A, com ganho perto de 2): 849.920 B/s, folga de 1,07, ainda não medido na USB." Afeta: RA-03, RD-09, RI-11. **PR-14**: "Sobrecorrente de projeto de até 20 A RMS no primário; a 100 A o pino do ADC passaria 3,6 V em 41 mV (K5)." Afeta: RS-05, RI-01. | D4, K5, 2.1 |
| T88 | `09:47` PA-01 | U4 da WeAct, jumper EXT | "Encerrado: sem entrada externa nem jumper EXT (DEC-54); queda VBUS→5V medida ≈ 0 V." | D4 |
| T89 | `09:49` PA-03 | "…em repouso e com Wi-Fi ativo…" | "…em repouso e com a USB transmitindo em EVENTO…" | D1 |
| T90 | `09:51` PA-05 | "Desempenho do Wi-Fi (1280 pacotes/s e saldo de 20 ms)." | "Latência da USB e da ponte (RD-09); a vazão foi medida na Etapa 0 (PR-13)." Condição: "VT-05/VT-08 com o firmware real; se a folga de 1,10 cair (ex.: pacote maior), reabrir a forma da ligação." | D1, C1, 2.1 |
| T91 | `09:52` PA-06 | "Valores concretos de SSID, senha, IP da MU e do Módulo 2, máscara e gateway…" | "IPv4 estáticos do notebook-ponte e dos PCs dos outros módulos e máscara (switch sem DHCP; a MU não tem IP). Portas: DEC-40." Condição: "Definir na montagem do switch e registrar no arquivo da ponte e no contexto." | D2, P2 |
| T92 | `09:53` PA-07 | "…prioridades reais da pilha do ESP-IDF… faltam wifi, ISR_WIFI e T_TX com o rádio…" | "WCET de T_TX escrevendo na USB, da ISR_USB, de T_CFG lendo a USB e de T_LED sem a UART (2.2, 2.3)." Condição: "VT-08." | D1 |
| T93 | `09:54` PA-08 | utilização com 2 destinos | **Retirar** ("Encerrado: a MU envia uma vez; destinos na ponte, DEC-52"). | D2 |
| T94 | após `09:60` (nova) | — | **[C1]** **PA-15**: "Valor de T_ponte (RD-09) e método de medição." Condição: "Etapa 0 e VT-05; avisar os Módulos 2 e 6 do saldo de 14 ms; se a medição ficar bem abaixo de 6 ms, baixar o RD-09 e devolver a diferença a eles." | C1 |
| T95 | `09:85, 86, 92` DEC-03, 04, 10 | "Aprovada" | Situação → "Substituída por DEC-51" (03 e 10) e "Substituída por DEC-52" (04). Texto mantido como histórico. | D1, D2 |
| T96 | `09:102` DEC-20 | "Perda de Wi-Fi não é estado: …reconexão automática." | "Parada da ponte (USB sem leitura) não é estado: medição e sequência continuam; a transmissão volta sozinha (revista em 03/12/2026)." | D1 |
| T97 | `09:106` DEC-24 | "O documento garante apenas T_M1 ≤ 12 ms; os 20 ms restantes…" | **[C1]** "…garante T_fila ≤ 12 ms por cálculo e limita T_ponte ≤ 6 ms por medição (T_M1 ≤ 18 ms); os 14 ms restantes ficam para os Módulos 2 e 6 (revista em 03/12/2026, DEC-53)." | C1 |
| T98 | `09:108` DEC-26 | "…perdas no Wi-Fi apenas registradas." | "…perdas entre a MU e os receptores apenas registradas." | D1 |
| T99 | `09:120` DEC-38 | "…linha TCP de até 1024 bytes e 2 conexões; …corrente reversa na USB ≤ 1 mA; reconexão em até 30 s." | "…linha de até 1024 bytes e 2 conexões TCP na ponte; …retomada em até 1 s após a ponte reabrir a porta." Retirar a corrente reversa. | D1, D4 |
| T100 | `09:122` DEC-40 | "IP fixo da MU…; servidor TCP na porta 5000; destino UDP padrão na porta 5001 do Módulo 2." | Situação → "Revista por DEC-52: sem IP na MU; portas 5000 e 5001 mantidas, no notebook". | D2 |
| T101 | `09:123` DEC-41 | "…ganho G_p e K = 11,11 A/V…" | "…ganho G_p e K = 13,33 A/V (burden de 150 Ω, DEC-54)…" | D4 |
| T102 | `09:127` DEC-45 | "Keepalive TCP nas conexões de controle…" | "…nas conexões de controle aceitas pela ponte…" (revista em 03/12/2026) | D1 |
| T103 | `09:131` DEC-49 | "Log das respostas em linha curta, mantendo a UART em 115200 baud…" | Situação → "Substituída por DEC-55: a UART saiu e o log vai pela USB sem bloquear; a linha curta continua." | D4, IS |
| T104 | após `09:132` (novas) | — | **DEC-51** (D1) "Comunicação MU ↔ USB Serial/JTAG (CDC-ACM) ↔ notebook-ponte ↔ switch de 6 portas (UDP/TCP), autorizada pelo professor em 03/12/2026. A ponte escuta TCP 5000 e repassa cada linha à MU; a resposta volta pelo mesmo caminho; os outros módulos não mudam. Substitui DEC-03 e DEC-10." Aprovada. **DEC-52** (D2) "A MU escreve cada pacote uma vez na USB; a ponte envia um datagrama UDP a cada destino do seu arquivo; `destinos` sai da configuração da MU; switch sem DHCP, PCs com IPv4 estático, MU sem IP. Substitui DEC-04 e revê DEC-40." Aprovada. **DEC-53** (D3) "A parcela do Módulo 1 no orçamento de 32 ms vai até o pacote sair no switch, com a USB e o notebook incluídos (12 ms calculados até a fila + 6 ms medidos até o switch = 18 ms; os Módulos 2 e 6 ficam com 14 ms)." Aprovada. **DEC-54** (D4) "Hardware da placa produzida: burden 150 Ω e K = 2000/150 fixo (sem parâmetro de burden); RC 4,7 kΩ/4,7 nF C0G; barramento 2,12 Vpp ↔ 10 A; sem J7/J8 (pontos de tempo nos pinos da WeAct, log pela USB); sem entrada externa (RS-03, RS-04 e VT-10 retirados; PA-01 encerrado); GPIO8 entre os pinos de strapping; regras de layout do RR-06." Aprovada. **DEC-55** "Contrato da USB (`docs/interface_serial.md`): uma mensagem por linha; '{' = JSON e o resto é log; linha inteira ou nada, sem bloquear, com uma só tarefa escrevendo na USB; '!' só pela porta local da ponte; respostas devolvidas por idRequisicao." Proposta (PA-11). | D1–D4, IS |
| T105 | `09:167-168` Apêndice de pacotes | "Telemetria: um objeto por datagrama UDP. Comandos e configuração: um objeto por linha TCP…" | "Na USB, todo objeto é uma linha terminada em `\n` (DEC-55). Da ponte em diante: telemetria, um objeto por datagrama UDP (a linha sem o `\n`); comandos e configuração, um objeto por linha TCP." Acrescentar uma subseção curta "Linhas na USB" com o resumo de `docs/interface_serial.md` §1–§4. | D1, IS |
| T106 | `09:273-274` | "…`destinos` é uma lista de 1 ou 2 textos no formato a.b.c.d:porta…" | Retirar a frase. Acrescentar: "Um `destinos` recebido é ignorado, como qualquer campo desconhecido." | D2 |
| T107 | `09:279` exemplo | `"destinos":["192.0.2.10:5001"],` | Retirar a linha. | D2 |

---

## 4. `docs/CONTEXTO_PROJETO.md`

| # | Local | Texto atual | Texto proposto | Origem |
|---|---|---|---|---|
| X01 | `:48` | "…A alimentação externa pode vir de uma bateria de 9 V… (Seção 6.3.6)." | "Bateria interna e carregador. A placa é alimentada só pela USB-C da WeAct." | D4 |
| X02 | `:49` | "Interfaces de comunicação cabeadas… a comunicação usa somente Wi-Fi." | "Interfaces cabeadas na MU além da USB. **Decisão de projeto (03/12/2026, autorizada pelo professor):** a MU fala só pela USB com uma ponte no notebook, que liga ao switch dos outros módulos (Seção 8.4)." | D1 |
| X03 | `:132, :145` diagrama | "Burden 180 Ω"; "Wi-Fi (ESP32-C6)" | "Burden 150 Ω"; "USB (CDC) → ponte no notebook → switch" | D4, D1 |
| X04 | `:153` §6.1 | "Interface de comunicação: somente Wi-Fi. A escolha ainda precisa ser validada…" | "Interface de comunicação: somente a USB Serial/JTAG da WeAct (CDC-ACM, full-speed de 12 Mbit/s; TRM v1.2 p.1028), com a ponte no notebook. A vazão exigida (823 kB/s no pior caso) foi medida com folga de 1,10 (teto de 908 kB/s, Etapa 0); a latência até o switch é medida (RD-09)." | D1, 2.1 |
| X05 | `:164-166` §6.2 | "…terra do gerador devem ser ligados ao GND da placa." / "…não deve passar de 1,25 V de pico (2,5 V pico a pico)…" | "…ligados ao GND da placa: a garra prende no plano exposto da borda esquerda (ou no parafuso do H3)." / "…não deve passar de 1,06 V de pico (2,12 V pico a pico, 10 A RMS)…" | D4, K4, CK6 |
| X06 | `:159` §6.2 item 1 | (sem nota de linearidade) | Acrescentar: "A janela do SCT tem 13 × 13 mm para as voltas adicionais; a faixa de 0 a 10 A fica abaixo da região de linearidade especificada pela YHDC (10 a 120 A)." | §7 (SCT) |
| X07 | `:172-187` §6.3.1 | "burden de 180 Ω"; conta de 177 Ω → 180 Ω; tabela com 1,65 ± 1,27 V, FC ≈ 1,8, ≈ 9 mA/LSB, 4,5 mW, "1 V de pico ↔ 11,1 A; 2,5 Vpp ↔ ≈ 9,8 A" | "burden de **150 Ω, 1 %**" com a conta do K4 (FC 1,8 → 1,350 V, faixa de 0,300 a 3,000 V). Tabela: excursão 1,65 ± 1,061 V (0,589 a 2,711 V); FC máximo nominal 2,2 (projeto garante 1,8 com ≈ 300 mV de margem); 10,7 mA/LSB nominal, 13,3 mA/código pela curva; 3,75 mW; "1 V de pico ↔ 13,3 A de pico; 2,12 Vpp ↔ 10,0 A RMS". "A faixa pode ser alterada trocando o burden e ajustando G_p = 150/R' (75 a 300 Ω)." | D4, K4, 2.4 |
| X08 | `:189` §6.3.1 Segurança | "…a menos que o datasheet confirme proteção interna." | "O datasheet confirma um TVS interno no SCT-013-000, sem tensão especificada (`SCT-013_familia_YHDC.pdf`): manter o procedimento de não desplugar com carga." | §7 (SCT) |
| X09 | `:194-204` §6.3.2 diagrama e corte | "GEN ──C_in 10 µF──X──R_s 10 kΩ──B…"; "Corte… cerca de 0,8 Hz (SW aberta) e 1,6 Hz (SW fechada)." | "GEN ─R_in 1 kΩ─C_in 22 µF NP─X─R_s 11 kΩ (10 k + 1 k)─B─R_p 10 kΩ─buffer…", com BAT85S em X e em B; "Corte: 0,655 Hz (relé fechado) e 0,328 Hz (aberto)" (K2). | D4, K2, K3 |
| X10 | `:209` §6.3.2 | "…a escala nominal continua sendo 2,5 V pico a pico no barramento." | "…a escala nominal é 2,12 V pico a pico no barramento (2,34 Vpp no gerador com o relé fechado)." | D4, K3 |
| X11 | `:213, 215-216` §6.3.3 | "burden de 180 Ω"; "1 kΩ em série + 22 nF C0G… (fc ≈ 7,2 kHz…)"; "…após o resistor de 1 kΩ." | "burden de 150 Ω (secundário na ponta e no corpo do P2; anel vazio)"; "4,7 kΩ em série + 4,7 nF C0G (f_c = 7205 Hz; 0,34 % em 600 Hz)"; "…após o resistor de 4,7 kΩ (≤ 0,05 mA a 20 A no primário, K5)." | D4, K5, §7 |
| X12 | `:222` §6.3.4 | "…para isolar o ruído do Wi-Fi." | "…para isolar o ruído digital da WeAct." | D1 |
| X13 | `:234-238` §6.3.5 | "21, 22 \| Pontos de teste de tempo"; "12, 13 \| USB (não usar)"; "16, 17 \| UART de log"; "4, 5, 9, 15 \| strapping" | "21, 22 \| Pontos de teste de tempo (medidos nos pinos da WeAct)"; "12, 13 \| USB da WeAct: comunicação e log (a placa não liga nada)"; retirar a linha 16, 17; "4, 5, 8, 9, 15 \| strapping: sem carga da placa (o 8 tem o LED e o pull-up da WeAct)" | D4, K6, K9 |
| X14 | `:242-252` §6.3.6 | "duas fontes… Entrada externa de 9 a 18 V CC… Mini560… jumper EXT…" | "**Decisão de projeto (26/11/2026):** só a USB-C da WeAct (5 V, pela proteção U4 da placa). Os 3,3 V vêm do regulador da WeAct. O +5V (pino 5V) alimenta só a bobina do relé de degrau: no máximo 11,7 mA." | D4 |
| X15 | `:286` §6.3.8 | "…minimizar vias, que serão feitas manualmente." | "…sem vias. Placa de 80 × 80 mm com 4 furos M2.5; trilha mínima de 0,5 mm e isolação de 0,4 mm; entalhes na borda para os jacks; área sem cobre ao lado da antena; plano de GND com ligação sólida." | CK6 |
| X16 | `:288` §6.3.8 | "…afastadas da antena e do Mini560." | "…afastadas da antena." | D4 |
| X17 | após `:356` (nova §8.4) | — | "### 8.4 Transporte (03/12/2026). MU → USB (CDC, uma mensagem por linha) → ponte no notebook → switch de 6 portas sem roteador nem DHCP. Telemetria por UDP a cada destino do arquivo da ponte (Módulo 2 obrigatório, porta 5001); CFG/CMD por TCP na porta 5000 do notebook; IPv4 estático em todos os PCs. Contrato em `docs/interface_serial.md`." | D1, D2 |
| X18 | `:442` §10.1 | "…até a colocação do primeiro pacote de evento na fila da interface de comunicação…" | **[C1]** "…até o primeiro pacote de evento sair do notebook-ponte para o switch, em duas partes: até a fila da MU, 12 ms por cálculo; da fila ao switch (USB e ponte), 6 ms por medição." | D3, C1 |
| X19 | `:451` §10.1 tabela | "Não inclui atraso imprevisível do meio de comunicação." | **[C1]** Acrescentar a linha "Fila de T_TX, USB e ponte \| 6 ms \| Medido (RD-09)". | C1 |
| X20 | `:457-469` §10.2 | "32 ms − 12 ms = 20 ms"; "Se o Wi-Fi não sustentar limites máximos repetíveis…" | **[C1]** "32 ms − 18 ms = 14 ms"; "Se a USB e a ponte não sustentarem…, a forma da ligação da Seção 8.4 deverá ser reaberta." | C1, D1 |
| X21 | `:494` §11 VT-10 | "Alimentação: operação pela USB, pela entrada externa… sem retorno de corrente para a USB." | "Retirado (sem entrada externa, 26/11/2026)." | D4 |
| X22 | `:500` §12 U4 | linha aberta | "Encerrado: sem entrada externa; queda VBUS → 5V medida ≈ 0 V." | D4 |
| X23 | `:502` §12 | "…em repouso e com Wi-Fi ativo…" | "…em repouso e com a USB transmitindo em EVENTO…" | D1 |
| X24 | `:504` §12 | "Desempenho do Wi-Fi \| Aberto \| Medir se sustenta pacote a cada 1 ms e o orçamento…" | "Vazão e latência da USB e da ponte \| Aberto \| Etapa 0 (spike) e RD-09." | D1 |
| X25 | `:507` §12 fechados | "…burden 180 Ω…; transporte (somente Wi-Fi); alimentação (USB-C + entrada externa de 9 a 18 V via Mini560…)" | "…burden 150 Ω…; transporte (USB + ponte no notebook + switch, 03/12/2026); alimentação (só USB-C, 26/11/2026)…" | D1, D4 |

---

## 5. `CLAUDE.md` (raiz) e `hardware/CLAUDE.md` (sessão 2A)

| # | Local | Texto atual | Texto proposto | Origem |
|---|---|---|---|---|
| K01 | `CLAUDE.md:25` | "Comunicação só por Wi-Fi, numa rede gerenciada por um roteador que atende o Módulo 1 e os demais módulos." | "Comunicação: MU → USB (serial CDC) → notebook-ponte → UDP/TCP num switch de 6 portas sem roteador nem DHCP (IPv4 estático), onde estão os demais módulos (autorizado pelo professor em 03/12/2026; contrato em `docs/interface_serial.md`)." | D1, P2 |
| K02 | `CLAUDE.md:8` | "`docs/`: `CONTEXTO_PROJETO.md`" | "`docs/`: `CONTEXTO_PROJETO.md`, `interface_serial.md` (contrato da USB), `plano_agentes_serial.md`, `mudancas_tr01_serial.md`" | — |
| K03 | `hardware/CLAUDE.md:35` | "RS-01 a RS-05 (segurança elétrica)" | "RS-01, RS-02 e RS-05 (segurança elétrica; RS-03 e RS-04 retirados)" | D4 |
| K04 | `hardware/CLAUDE.md:42-43` | "burden 180 Ω 1 %… → 1 kΩ + 22 nF C0G → GPIO0/1/2, com BAT85…" | "burden 150 Ω 1 %… → 4,7 kΩ + 4,7 nF C0G → GPIO0/1/2, com BAT85S…" | D4 |
| K05 | `hardware/CLAUDE.md:45-47` | "…→ 10 µF → R_s 10 kΩ (com o contato do relé…) → nó B (R_b 10 kΩ para Vmid, BAT85) → buffer…" | "…→ R_in 1 kΩ → 22 µF NP → X (BAT85S) → R_s 11 kΩ (com o contato do relé…) → nó B (R_b 10 kΩ para Vmid, BAT85S) → R_p 10 kΩ → buffer…" | D4, K3 |
| K06 | `hardware/CLAUDE.md:66` | "…e 3V3 (com picos do Wi-Fi)." | "…e 3V3 (o rádio não é usado desde 03/12/2026)." | D1 |

## 6. `firmware/CLAUDE.md` (sessão 2B, junto com o código)

| # | Local | Texto atual | Texto proposto | Origem |
|---|---|---|---|---|
| F01 | `:13` | "Roteador dedicado disponível, segundo o usuário; ainda não usado." | "Notebook-ponte (Fedora 44, Python 3 + pyserial) e switch de 6 portas sem DHCP." | P1, P2 |
| F02 | `:21-23` | "…FreeRTOS e Wi-Fi reais…"; "`esp_adc` e `esp_wifi` não constam… ADC e rede ficam atrás de interfaces próprias." | "…FreeRTOS e USB reais…"; "`esp_adc` não consta…: o ADC fica atrás de interface própria." (a 2B confere o caso da USB no alvo `linux`) | D1 |
| F03 | `:32` (Regras) | "Comunicação só por Wi-Fi, numa rede gerenciada por um roteador…" | "Comunicação só pela USB, conforme `docs/interface_serial.md`; UDP, TCP e destinos são da ponte." | D1, D2 |
| F04 | `:39` | "Log na UART dos GPIO16/17 (RI-05) ainda não verificado…" | "Log pela USB (RI-05; J8 retirado)." | D4 |
| F05 | "Estado atual" (Etapa 7, `wifi_local.h`, `!teste_rede`, `sdkconfig.final`, "sem `wifi_local.h`…") | histórico | Manter o histórico e marcar "perdeu validade em 03/12/2026 (Wi-Fi retirado)", como pede o plano. | D1 |

---

## 7. O que esta lista não muda

- O formato JSON do Apêndice, exceto `destinos`; as portas 5000 e 5001; os 1024 bytes e as 2 conexões do RI-08;
  o keepalive; os prazos de RP-04 e RI-12, medidos na MU.
- RQ-01 a RQ-08: nenhum texto do professor muda. O que muda é como o RQ-08 é dividido (C1).
- RD-04 e RD-05: só mudam se você escolher a opção (b) de C2.

---

## 8. Aplicação (sessão 2A, 03/12/2026): divergências e menções que a lista não cobriu

A lista foi aplicada em `latex/`, `docs/CONTEXTO_PROJETO.md`, `CLAUDE.md` e `hardware/CLAUDE.md`. `firmware/` não foi
tocado.

**Decisão do usuário (03/12/2026): aprovado; as sugestões de N01 a N10 e do T22 foram aplicadas.** No T22, o VT-12
ganhou o passo de retirar o cabo do switch por 30 s. A tabela abaixo mostra o texto como estava antes.

### 8.1 Menções que a lista esqueceu (texto não alterado)

| # | Local | Texto que ficou | Sugestão |
|---|---|---|---|
| N01 | `01_introducao.tex`, definição "Enfileiramento" | "(fim da responsabilidade temporal do Módulo 1)" | contradiz a D3: "(fim da parcela calculada, T_fila)" |
| N02 | `03_descricao_geral.tex`, Premissas e dependências | "juntos com a rede, o saldo de 20 ms" | 14 ms [C1] |
| N03 | `04_requisitos.tex`, RE-04, justificativa | "não dependem da rede; a falta de rede é tratada por RE-13" | "da ponte" |
| N04 | `04`, RI-07, justificativa | "evita a retenção de *broadcast* pelo roteador" | "pelo switch", ou tirar a frase |
| N05 | `04`, RI-08, origem (e `08`) | DEC-03, agora substituída | trocar por DEC-51 |
| N06 | `05`, introdução, Tab. de pior caso e Fig. de latência | "Módulo 1" e `T_M1 ≤ 11,16 ≤ 12 ms` | `T_fila`, porque `T_M1` agora é 18 ms |
| N07 | `05`, Tarefas do firmware e RTA | "as da pilha de rede do ESP-IDF que interferem nelas"; "não depende das tarefas de rede" | "da USB"; "das tarefas de menor prioridade" |
| N08 | `05:14` e RD-03 | citam PR-06, agora retirada | citar só PR-05 |
| N09 | CONTEXTO §2 | "protocolo IEC 61850 SV ou a comunicação UDP" | acrescentar que a ponte usa UDP (D2) |
| N10 | CONTEXTO §10.2 | "para transmissão, Módulo 2, Módulo 6" | "para o switch e os Módulos 2 e 6" |

### 8.2 Trechos da lista que não batiam, e o que foi feito

- **T57 (`sys_evt`):** a 2B não confirmou. A linha ficou; só saiu "(Wi-Fi, IP)" da função. O laço ainda é criado em
  `mu_placa/mu_rede.c:71` neste branch.
- **T81 (`07:8-10`):** a frase "VT-01 a VT-12 verificam…" não existe lá; foi acrescentado "VT-10 foi retirado". Em `08`,
  que é gerado, a frase foi mudada em `scripts/gera_rastreabilidade.py`, que também passou a aceitar as fichas
  retiradas (RS-03, RS-04) e a falta do VT-10.
- **T84 e T93 (PR-06, PA-08):** "retirar" foi feito mantendo a linha, marcada como retirada ou encerrada.
- **T10 (RD-09):** inserido logo após o RD-06, como diz a lista; no PDF a ordem fica RD-06, RD-09, RD-07, RD-08.
- **X17 (§8.4):** a linha `:356` fica antes da 8.2; a seção foi posta no fim da Seção 8, depois da 8.3.
- **X19:** a linha de 6 ms entrou depois da linha "Total" da tabela do §10.1.
- **`T_USB`/T65:** a lista usa 10.820 interrupções/s (típico) na condição de 70 %, e o pior caso da Seção 2.2 é
  12.860/s. Foi mantido o número da lista.
- **T22 (RI-08):** o texto "a parada de 30 s da ponte em VT-12 não derruba as conexões vivas" foi aplicado, mas as
  conexões TCP terminam na própria ponte, e pará-la as derruba. Sugestão: "a retirada do cabo do switch por 30 s".
- Fora da lista, só por layout: `x=0.945cm` e o rótulo da MU em três linhas na Fig. de contexto, e `tabcolsep` menor
  na Tab. RTA. Os rótulos "M2--M6" e "trip" da figura foram encurtados.

### 8.3 Pontos levantados pela sessão 2B (03/12/2026)

- **Abertura da porta (decisão do usuário, opção a).** A ponte abre com o padrão do sistema e baixa RTS e só então
  DTR, porque abrir com os dois em falso antes do `open` reinicia a MU. Só o reinício por energia ou pela USB derruba
  a porta. Aplicado em `interface_serial.md` §1 e na subseção "Linhas na USB" do Apêndice (T105). `ponte.py` e
  `ensaios_bancada.py` ficam com a sessão 2C.
- **MED_EVENTO de 664 B:** atualizados a PR-13 (T87), `interface_serial.md` §6 e a §2.1 desta lista.
- **Folga de 1,07 (aprovado pelo usuário):** a ligação fica como está; a PA-05, o contrato §6 e o contexto §6.1 passam a
  pedir a medição dos 664 B na etapa 3.
