# Contrato da USB: MU ↔ ponte no notebook

03/12/2026. Rascunho para aprovação (DEC-55, proposta). A sessão 2B segue este contrato no firmware, e a 2C na
ponte (`firmware/modulo1/ferramentas/ponte.py`). Mudanças no TR-01: `docs/mudancas_tr01_serial.md`.

```text
MU (ESP32-C6) ──USB Serial/JTAG (CDC-ACM, /dev/ttyACM0)── notebook: ponte.py ──UDP/TCP── switch 6 portas ── Módulos 2, 3, 6
```

## 1. Porta

- É a USB nativa da WeAct (GPIO12/13), que já alimenta a placa. Full-speed, 12 Mbit/s, com pacotes de até 64 B
  (TRM v1.2, cap. 32, p.1027-1028). O baud rate não tem efeito.
- A ponte abre a porta com o **padrão do sistema** (o kernel levanta DTR e RTS) e depois **baixa RTS e só então
  DTR**. DTR=0 com RTS=1 é o pedido de reinício da USB Serial/JTAG, e abrir com os dois em falso antes do `open`
  reinicia a MU a cada abertura (`firmware/modulo1/test/registro_weact_usb_20261203.txt`, seção 1). O host consegue
  reiniciar o chip e entrar no modo de gravação por essas linhas (TRM p.1027).
- Num reinício por energia ou pela USB, a porta cai. No reinício por software (`esp_restart`, `!reiniciar`) ela
  continua aberta, e o boot chega no meio do fluxo como linhas de log. Quando a porta cai, a ponte reabre sozinha,
  sem derrubar os clientes TCP, e **descarta a primeira linha depois de abrir** (pode estar pela metade).
- Uma porta, um dono. Para gravar com o `idf.py`, a ponte precisa estar parada.

## 2. Enquadramento (os dois sentidos)

- Uma mensagem por linha, terminada em `\n`. A ponte tira um `\r` antes do `\n`, se houver: o log do IDF termina em
  `\r\n`.
- **A linha começa por `{`: é JSON.** Qualquer outra linha é log (ESP_LOG, ROM, bootloader, pânico) ou um comando
  de bancada (`!`, só de ida).
- A MU nunca escreve uma linha de log que comece por `{`.
- **A MU escreve cada linha inteira ou nada**, numa só chamada a `usb_serial_jtag_write_bytes(linha, n, 0)`. No
  IDF v6.1 essa chamada põe o bloco todo no anel ou devolve 0 (`usb_serial_jtag.c:259-283`, anel do tipo
  BYTEBUF), e a Etapa 0 confirmou: só recusa linhas inteiras, nunca estraga uma.
- **Uma só tarefa escreve na USB: T_TX.** O log (RI-05) e as respostas de T_CFG entram numa fila e T_TX os escreve
  junto com a telemetria. Na Etapa 0 (`RESULTADO.md`, (b)), com duas tarefas escrevendo, houve recusas pela disputa
  do mutex do driver (30 em 5 s numa rodada); com um só escritor, 0. O ESP_LOG chega a essa fila por
  `esp_log_set_vprintf`.
- **Depois que T_TX começa, nada escreve na USB por fora do driver.** O console secundário na USB (configuração
  atual do `modulo1`) escreve direto na FIFO e cortou 16.884 linhas em 60 s na Etapa 0. Também não vale `printf`
  pelo VFS, que escreve caractere por caractere (`usb_serial_jtag_vfs.c:741-756`). O boot, antes das tarefas,
  pode escrever: a ponte precisa das linhas "App version" e "ELF file SHA256". A 2B escolhe o console
  (`CONFIG_ESP_CONSOLE_*`) que atende a isso e confirma no alvo; o spike não testou essa parte.
- Buffers do driver: **TX de 8192 B** (o padrão é 256 B; 8192 / 823.040 B/s = 10,0 ms de pausa do PC; a maior
  pausa vista na Etapa 0 foi 8,95 ms) e **RX de 4096 B** (4 linhas de 1024 B). Com o RX cheio, o driver descarta
  os bytes **sem avisar** (`RESULTADO.md`, (c)), e uma linha recebida sai estragada (NACK com id null; a ponte
  libera a entrada pendente em 1 s). T_CFG lê a USB a cada ciclo, como hoje.
- Saída de pânico pode cortar uma linha. A ponte trata como linha inválida (§3) e segue.

## 3. MU → ponte

| A linha começa por | Classificação (nesta ordem) | O que a ponte faz |
|---|---|---|
| `{`, com `"tipo":"MED_` nos primeiros 40 bytes | **telemetria** (MED_PERIODICA, MED_EVENTO) | Envia a linha **sem o `\n`** num datagrama UDP para cada destino do `ponte.json`, na hora, sem interpretar o JSON. O datagrama tem até 1472 B (RI-11). Exceção: um destino listado em `dizimar_evento` (inclusive o 1º, o do Módulo 2, com aviso no log) recebe só o 1º `MED_EVENTO` de cada evento e depois 1 a cada N; a `MED_PERIODICA` vai inteira (README das ferramentas, §1.3). |
| `{`, com `tipo` = `CMD_RESPOSTA` ou `CFG_RESPOSTA` | **resposta** | Interpreta o JSON e devolve a linha (com `\n`) à conexão que pediu (§4). |
| `{`, outro caso ou JSON inválido | linha inválida | Conta, registra no log da ponte e não repassa. |
| outro caractere | **log** (RI-05) | Mostra na tela, grava em arquivo com a hora do notebook e copia para a porta de bancada (§4). |

- A MU sempre serializa `"versao"` e `"tipo"` como as primeiras chaves (`mu_pacote.c:123`). É isso que permite
  achar a telemetria sem interpretar o JSON (D3: a ponte não pode atrasar o pacote).
- Linha da MU: até 1473 B com o `\n`. A ponte descarta e conta uma linha de mais de 4096 B sem `\n`.

## 4. Ponte → MU

**TCP 5000 no notebook (RI-08, sem mudança para os clientes).**
- Até 2 conexões. A 3ª é recusada (fechada logo ao aceitar). Keepalive de 60 s, 3 sondas a cada 10 s
  (`SO_KEEPALIVE`, `TCP_KEEPIDLE`, `TCP_KEEPINTVL`, `TCP_KEEPCNT` da biblioteca padrão).
- Cada linha completa que começa por `{` vai para a MU **inteira, numa escrita só** (com um lock ou uma thread
  única escrevendo na serial). Linhas de duas conexões nunca se misturam.
- Uma linha com mais de 1024 B, contando o `\n`, vai truncada: os primeiros 1024 B e um `\n`. O resto, até o
  próximo `\n`, é descartado. A MU recebe 1025 B e responde NACK `FORMATO_INVALIDO` com `idRequisicao` null,
  como hoje. Assim a USB não carrega lixo, e o critério do RI-08 continua.
- Uma linha do TCP que começa por `!` é **descartada** e registrada (CS-01: nenhuma máquina do switch manda
  `!apagar_nvs`). Uma linha vazia ou de outro tipo também é descartada.
- Sem a MU (porta fechada), a linha é descartada e não há resposta. O cliente reenvia (RP-05: reenvio seguro).

**Devolução da resposta pelo `idRequisicao`.**
- A cada linha repassada, a ponte guarda `(conexão, id, hora)` numa lista em ordem. O `id` é o `idRequisicao`
  da linha quando ele é inteiro de 0 a 2³²−1; nos outros casos (JSON inválido, sem o campo, fora da faixa,
  linha truncada), é `None`. A MU usa a mesma regra para responder com `null`.
- Para cada resposta da MU, a ponte pega a **primeira** entrada com o mesmo `id` (`null` ↔ `None`), entrega a
  linha a essa conexão e tira a entrada da lista. A MU atende uma linha por vez, em ordem (T_CFG). Assim, duas
  conexões com o mesmo `id` recebem cada uma a sua resposta.
- Uma entrada com mais de **1 s** sai da lista e é registrada. Por que 1 s: a resposta tem prazo de 35 ms na MU
  (RP-04 e RI-12 com gravação na NVS), e 1 s cobre isso e a USB com folga, sem prender a lista se uma
  resposta se perder. Uma resposta sem entrada correspondente é registrada como órfã e descartada.
- Se a conexão de destino fechou, a resposta é descartada.

**Bancada (`!`): porta TCP 5002 só em 127.0.0.1.**
- `ensaios_bancada.py` conecta nela, já que a serial agora é da ponte. Uma conexão por vez.
- O que chega por ela e começa por `!` vai para a MU. O resto é descartado. O JSON do ensaio vai pelo TCP 5000,
  como um cliente qualquer.
- Ela recebe uma cópia de **todas as linhas de log** (§3), inclusive o boot ("App version", "ELF file SHA256"),
  de que os registros do MX-07 precisam.
- No firmware final (sem `CONFIG_MU_BANCADA_SERIAL`), a MU responde a um `!` como a uma linha malformada: NACK com
  `idRequisicao` null. A ponte registra essa resposta como órfã.

## 5. Quando ninguém lê a USB (RE-13, RA-02, RA-03)

- Sem a ponte, o host não busca os dados, e o anel do driver enche. Com timeout 0, a escrita devolve 0.
- **T_TX:** escreve cada pacote uma vez, sem bloquear. Se devolver 0, descarta o pacote (a sequência já foi
  consumida) e incrementa `pacotesDescartados`, que sai nos pacotes seguintes (RA-03). Com a fila de T_TX
  cheia, faz o mesmo que hoje. Nenhuma tarefa espera pela USB.
- **Log e respostas:** também sem bloquear. Uma linha recusada é contada no contador de registros perdidos do
  log (DEC-46) e não reenviada. O cliente que ficar sem resposta reenvia (RP-05).
- A Etapa 0 confirmou que, sem leitor, a escrita não bloqueia (máximo de 39 µs) e o driver recusa a linha inteira.
  Mesmo com a ponte lendo, há recusas isoladas, cerca de 1 em 96.000 linhas, por pausas do PC. Elas também são
  descartadas e contadas: é o que o RA-03 prevê (decisão do usuário, 03/12/2026).
- Quando a ponte volta, as linhas que ficaram no anel (≤ 8192 B, cerca de 12 de 643 B; a Etapa 0 viu cerca de 15
  de 540 B) saem primeiro. São pacotes
  antigos, com a sequência em ordem, e o salto até os novos é explicado por `pacotesDescartados`. A ponte não
  precisa tratá-los.
- Desconectar o cabo desliga a MU (alimentação só pela USB). Nesse caso a MU volta com `causaReinicio`, e isso não
  é RE-13.

## 6. Limites e números

| Item | Valor | Conta / fonte |
|---|---|---|
| Linha ponte → MU | ≤ 1024 B com `\n` | RI-08 (`MU_SERVICO_LINHA_MAX`) |
| Linha MU → ponte | ≤ 1473 B com `\n` | RI-11: datagrama ≤ 1472 B (`MU_PACOTE_MAX`) |
| MED_EVENTO | 541 B típico; 643 B testado na Etapa 0; 664 B o máximo do serializador (663 B + `\n`, só acima de 100 A com ganho perto de 2), ainda não medido na USB | Apêndice (≈ 540 + `\n`); Etapa 0; Etapa 2B |
| Taxa em EVENTO | 1280 linhas/s | 1 / 0,78125 ms |
| Vazão MU → ponte | 692 kB/s típico; 823 kB/s testado (folga 1,10); 850 kB/s no máximo do serializador (folga 1,07, não medido) | 1280 × 541, × 643 e × 664 B; 908.000 / 849.920 = 1,07 |
| Teto medido | 908 a 911 kB/s: folga de 1,10; até 709 B por linha a 1280/s | Etapa 0: 908.000 / 1280 |
| Recusas com a ponte lendo | cerca de 1 em 96.000 linhas (4 em 384.102 em 300 s) | Etapa 0; aceitas (RA-03) |
| Vazão ponte → MU | ≤ 102 kB/s | PR-07: 100 linhas/s × 1024 B |
| Conexões TCP | 2 na porta 5000, 1 na 5002 local | RI-08 |
| Destinos UDP | Fixos no `ponte.json`, Módulo 2 primeiro, porta padrão 5001; `dizimar_evento` opcional, também no 1º | D2, DEC-40; dizimação decidida pelo usuário em 07/12/2026, ainda fora do TR-01 |
| Resposta pendente | Descartada após 1 s | §4 |

**Vazão: medida (PR-13).** Fonte: `firmware/spike_usb/RESULTADO.md` (Etapa 0, commit `4f2c6a0`). A folga é de só
1,10 nos 643 B testados (1,07 no máximo de 664 B do serializador, ainda não medido), então **nenhum campo novo no MED_EVENTO** sem refazer a conta: o limite é de 709 B por linha. Não há ACK,
checksum nem retransmissão na USB: a Etapa 0 não mostrou necessidade (0 linhas estragadas). A Etapa 0 **não**
mediu a latência de uma linha até o PC (D3, RD-09) nem a ISR da USB junto com T_PROC; isso fica para a sessão 3.

Exemplo de `ponte.json` (os IPs são da faixa de documentação; os reais saem da PA-06):

```json
{"serial": "/dev/ttyACM0", "destinos": ["192.0.2.10:5001"], "porta_tcp": 5000, "porta_bancada": 5002}
```

O notebook precisa liberar a entrada TCP 5000 no firewall (firewalld do Fedora); a 5002 fica só em 127.0.0.1.

## 7. O que sai e o que fica

- **Sai da MU:** Wi-Fi, lwIP, UDP, servidor TCP, IP fixo, `wifi_local.h`, `mu_teste_rede` e o parâmetro
  **`destinos`** (da configuração, do serviço e da NVS). Um `destinos` que chegar numa CFG_ESCRITA é ignorado como
  campo desconhecido (Apêndice). O formato continua `"versao":1`.
- **Fica igual:** todo o JSON do Apêndice (campos, tipos, causas de NACK); `idRequisicao` escolhido pelo cliente;
  as portas 5000 (TCP) e 5001 (UDP no Módulo 2), agora no notebook; 1024 B e 2 conexões; keepalive; os prazos de
  RP-04 e RI-12, medidos na MU; a sequência e o `pacotesDescartados`.
- **Muda para os outros módulos:** só o IP. Em vez do IP da MU, usam o IP do notebook (TCP 5000) e recebem UDP
  dele.
