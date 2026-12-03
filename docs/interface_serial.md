# Contrato da USB: MU ↔ ponte no notebook

03/12/2026. Rascunho para aprovação (DEC-55, proposta). A sessão 2B segue este contrato no firmware, e a 2C na
ponte (`firmware/modulo1/ferramentas/ponte.py`). Mudanças no TR-01: `docs/mudancas_tr01_serial.md`.

```text
MU (ESP32-C6) ──USB Serial/JTAG (CDC-ACM, /dev/ttyACM0)── notebook: ponte.py ──UDP/TCP── switch 6 portas ── Módulos 2, 3, 6
```

## 1. Porta

- É a USB nativa da WeAct (GPIO12/13), que já alimenta a placa. Full-speed, 12 Mbit/s, com pacotes de até 64 B
  (TRM v1.2, cap. 32, p.1027-1028). O baud rate não tem efeito.
- A ponte abre a porta com **DTR e RTS em falso**, como `ensaios_bancada.abrir()`. O host consegue reiniciar o chip
  e entrar no modo de gravação por essas linhas (TRM p.1027).
- Quando a MU reinicia, a porta cai. A ponte reabre sozinha, sem derrubar os clientes TCP, e **descarta a primeira
  linha depois de abrir** (pode estar pela metade).
- Uma porta, um dono. Para gravar com o `idf.py`, a ponte precisa estar parada.

## 2. Enquadramento (os dois sentidos)

- Uma mensagem por linha, terminada em `\n`. A ponte tira um `\r` antes do `\n`, se houver: o log do IDF termina em
  `\r\n`.
- **A linha começa por `{`: é JSON.** Qualquer outra linha é log (ESP_LOG, ROM, bootloader, pânico) ou um comando
  de bancada (`!`, só de ida).
- A MU nunca escreve uma linha de log que comece por `{`.
- **A MU escreve cada linha inteira ou nada**, numa só chamada a `usb_serial_jtag_write_bytes(linha, n, 0)`. No
  IDF v6.1 essa chamada põe o bloco todo no anel ou devolve 0 (`usb_serial_jtag.c:259-283`, anel do tipo
  BYTEBUF). Duas linhas nunca se misturam. Por isso o log **não** pode sair pelo `printf`/VFS: o VFS escreve
  caractere por caractere (`usb_serial_jtag_vfs.c:741-756`) e cortaria uma linha de telemetria ao meio. O
  ESP_LOG vai para a mesma função de linha (`esp_log_set_vprintf`).
- O anel de transmissão do driver precisa ter **pelo menos 1473 B**, uma linha máxima; o padrão é 256 B. Proposta:
  4096 B, que são 4096 / 692.480 B/s ≈ 5,9 ms de MED_EVENTO. A 2B fixa o valor com os números da Etapa 0.
- Saída de pânico e do ROM pode cortar uma linha. A ponte trata como linha inválida (§3) e segue.

## 3. MU → ponte

| A linha começa por | Classificação (nesta ordem) | O que a ponte faz |
|---|---|---|
| `{`, com `"tipo":"MED_` nos primeiros 40 bytes | **telemetria** (MED_PERIODICA, MED_EVENTO) | Envia a linha **sem o `\n`** num datagrama UDP para cada destino do `ponte.json`, na hora, sem interpretar o JSON. O datagrama tem até 1472 B (RI-11). |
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
- Quando a ponte volta, as linhas que ficaram no anel (≤ 4096 B, umas 7 de MED_EVENTO) saem primeiro. São pacotes
  antigos, com a sequência em ordem, e o salto até os novos é explicado por `pacotesDescartados`. A ponte não
  precisa tratá-los.
- Desconectar o cabo desliga a MU (alimentação só pela USB). Nesse caso a MU volta com `causaReinicio`, e isso não
  é RE-13.

## 6. Limites e números

| Item | Valor | Conta / fonte |
|---|---|---|
| Linha ponte → MU | ≤ 1024 B com `\n` | RI-08 (`MU_SERVICO_LINHA_MAX`) |
| Linha MU → ponte | ≤ 1473 B com `\n` | RI-11: datagrama ≤ 1472 B (`MU_PACOTE_MAX`) |
| MED_EVENTO | 541 B típico, 643 B pior caso | Apêndice (≈ 540 + `\n`); pior caso no §2.1 da lista |
| Taxa em EVENTO | 1280 linhas/s | 1 / 0,78125 ms |
| Vazão MU → ponte | 692 kB/s típico, 823 kB/s pior caso | 1280 × 541 e 1280 × 643 B |
| Vazão ponte → MU | ≤ 102 kB/s | PR-07: 100 linhas/s × 1024 B |
| Conexões TCP | 2 na porta 5000, 1 na 5002 local | RI-08 |
| Destinos UDP | Fixos no `ponte.json`, Módulo 2 primeiro, porta padrão 5001 | D2, DEC-40 |
| Resposta pendente | Descartada após 1 s | §4 |

**Vazão: premissa a confirmar (PR-13).** `firmware/spike_usb/RESULTADO.md` ainda não existe. 823 kB/s são 55 %
dos 12 Mbit/s brutos, mas a vazão útil do bulk full-speed e do driver não foi medida. A Etapa 0 tem que medir a
**0,78125 ms com 643 B** (ver C3 da lista); 1 ms e 0,85 ms não bastam. Se não sustentar, isso volta para decisão
(ex.: linha compacta na USB e a ponte gerando o JSON). Não há ACK, checksum nem retransmissão na USB (KISS), a
não ser que a Etapa 0 prove que é preciso.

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
