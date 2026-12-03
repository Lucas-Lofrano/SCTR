# Plano: troca do Wi-Fi pela ponte serial (USB) + sincronização com o hardware final

03/12/2026. Plano de sessões do Claude Code para (1) alinhar TR-01, CONTEXTO e firmware à placa que foi para a
produção e (2) trocar a comunicação Wi-Fi pela ponte USB → notebook → switch de 6 portas.

## 1. O que está divergente hoje

**Hardware ↔ TR-01/firmware** (pendências já listadas em `hardware/etapa1_levantamento.md` §7 e
`hardware/layout/checklist.md` §6; o degrau no GPIO3 já foi aplicado no commit `24d87ba`):

| Item | TR-01 / firmware hoje | Placa produzida | Efeito no firmware |
|---|---|---|---|
| Burden R1–R3 | 180 Ω; K = 2000/180 = 11,11 A/V (`04_requisitos.tex:66`, `mu_rms.h:4`, `mu_mock.c:38`) | **150 Ω** (BOM) | **Sim**: K = 2000/150 = 13,33 A/V; sem isso o RMS sai 180/150 = 1,2× menor (−16,7 %), fora dos 10 % |
| RC do ADC | 1 kΩ / 22 nF (RR-04) | 4,7 kΩ / 4,7 nF C0G | Não (só texto) |
| Barramento de teste | 2,5 Vpp ↔ 10 A (RI-03) | 2,12 Vpp ↔ 10 A | Só no mock/ensaios |
| Log | UART GPIO16/17 (RI-05) | J8 retirado: só USB | **Sim**: log divide a USB com os pacotes |
| Pontos de tempo | conector J7 (RI-04) | J7 retirado: pinos da WeAct | Não |
| Alimentação | USB e/ou 9–18 V (RS-03, RS-04, §3) | só USB-C | Não |
| Strapping | GPIO4, 5, 9, 15 (RR-05) | + GPIO8 (LED) | Não |
| RR-06 | face única, THT | + trilha 0,5 / isolação 0,4, sem vias, entalhes | Não |

**Comunicação** (nova proposta): RR-02, RI-06, RI-07, RI-08 (TCP 5000), RE-13, RA-03, PA-05 a PA-08, PR-06,
PR-08, PR-10, DEC-03, DEC-04, DEC-10, DEC-20, VT-08, VT-12, a Tabela de tarefas/RTA (wifi, tiT, ISR_WIFI) e as
figuras de `03_descricao_geral.tex` citam Wi-Fi, roteador ou TCP/UDP na MU.

## 2. Decisões já tomadas (usuário, 03/12/2026)

- **D1** Ponte **bidirecional**: o notebook escuta TCP 5000 na rede do switch e repassa cada linha JSON pela USB;
  a resposta volta pelo mesmo caminho. Os outros módulos não mudam.
- **D2** **O notebook decide os destinos UDP**: a MU manda cada pacote uma vez pela USB; a ponte replica para os
  destinos do seu arquivo de configuração. `destinos` sai do protocolo da MU.
- **D3** A parcela do Módulo 1 nos 32 ms vai **até o pacote sair no switch** (USB e notebook incluídos).
- **D4** Todas as pendências de hardware entram no TR-01 nesta rodada; **K fixo = 2000/150** (sem parâmetro novo).

Premissas confirmadas pelo usuário (03/12/2026):
- **P1** Notebook com Fedora 44 e Python 3. Pacotes que faltarem (ex.: `pyserial`) podem ser instalados: preferir
  o pacote do dnf (`python3-pyserial`) e dizer o comando ao usuário antes de instalar.
- **P2** Switch não gerenciável de 6 portas, **sem DHCP**: todo PC usa IPv4 estático. Os valores (IP do notebook e
  dos outros PCs, máscara) ainda não foram definidos e ficam no arquivo da ponte (PA-06 continua aberta, agora
  sem SSID, senha nem IP da MU, que deixa de ter IP).
- **P3** Até a placa chegar, tudo roda na WeAct com o **ADC mock** (padrão atual do firmware); a variante de ADC
  real só precisa continuar compilando.

## 3. Risco que vem antes de tudo: vazão da USB

`MED_EVENTO` tem cerca de 540 bytes (`09_apendices.tex:256`) e sai a cada 1 ms ou menos (RD-04; medido 840 a
859 µs). Pior caso: 1 / 0,859 ms = 1164 pacotes/s × 540 B = 629 kB/s ≈ **5,0 Mbit/s**, mais o log. A USB Serial/JTAG
do ESP32-C6 é full-speed (12 Mbit/s no barramento), mas a vazão útil pelo driver do IDF não está medida neste
projeto. Se não sustentar, a troca toda muda de forma (por exemplo, linha compacta na USB e a ponte gerando o JSON
do Apêndice). Por isso a **Etapa 0 mede antes** de qualquer refatoração.

## 4. Sessões, ordem e paralelismo

```
Etapa 0  Spike de vazão USB ─────────┐   (paralelas)
Etapa 1  Lista de mudanças + contrato ┘
            │  aprovação do usuário, merge no master
            ▼
Etapa 2  A: TR-01/CONTEXTO  ║  B: firmware  ║  C: ponte + simuladores     (paralelas, worktrees separados)
            │  merge
            ▼
Etapa 3  Integração e ensaios na WeAct  →  /code-review high  →  /simplify
```

| Sessão | Modelo | Esforço | Por quê |
|---|---|---|---|
| 0 Spike de vazão USB | Sonnet | medium | App mínimo e uma medição; pouca decisão |
| 1 Mudanças + contrato | **Opus** | **high** | Decide tudo que as outras seguem; erro aqui se multiplica |
| 2A TR-01/CONTEXTO | Sonnet | medium | Edição de LaTeX a partir de uma lista aprovada |
| 2B Firmware | **Opus** | **high** | Tempo real, tarefas, RA-03 sem bloquear, remoção de código e testes |
| 2C Ponte + simuladores | Sonnet | high | Python simples, mas com roteamento de respostas e medição de tempo |
| 3 Integração e ensaios | **Opus** | high | Juntar branches, medir na placa, interpretar números |

- **Cota do Pro**: todas as sessões gastam a mesma cota da janela de uso, e o Opus gasta bem mais rápido que o
  Sonnet. Paralelizar economiza tempo de relógio, não cota. Se a cota apertar, rode a 2C depois da 2B, não junto.
- **Haiku**: não recomendo em nenhuma etapa; nenhuma é mecânica o bastante para compensar o retrabalho.
- **Arquivos por sessão** (nunca dois escritores no mesmo arquivo):
  - 2A: `latex/`, `docs/CONTEXTO_PROJETO.md`, `CLAUDE.md` da raiz, `hardware/CLAUDE.md` (só a linha "Comunicação").
  - 2B: `firmware/modulo1/` **exceto** `ferramentas/`; e `firmware/CLAUDE.md`.
  - 2C: `firmware/modulo1/ferramentas/` (inclui a ponte nova, `receptor_telemetria.py`, `ensaios_bancada.py`).
- Cada sessão em seu próprio worktree/branch, criado do `master` **depois** do merge da Etapa 1.

## 5. Bloco KISS (colar no fim de todo prompt)

```text
Regras de simplicidade (KISS) deste projeto, que valem tanto quanto o CLAUDE.md:
- Faça a menor mudança que atende ao requisito. Sem camadas de abstração, interfaces genéricas, plugins,
  fábricas ou "para o futuro". Um arquivo pequeno é melhor que três.
- Apague o código que deixou de ser usado (Wi-Fi, TCP na MU, wifi_local.h, opções do Kconfig sem uso) em vez de
  escondê-lo atrás de #ifdef ou opção de configuração.
- Sem dependências novas além do que já está no projeto (Python: só biblioteca padrão + pyserial).
- Sem retransmissão, ACK, checksum ou protocolo binário próprio na USB, a não ser que a medição da Etapa 0
  prove que é necessário.
- Antes de criar algo, procure se o projeto já tem (mu_pacote, mu_servico, receptor_telemetria.py,
  ensaios_bancada.py) e reaproveite.
- Se uma solução simples não atender a um requisito, pare e me mostre as opções; não complique por conta própria.
```

## 6. Prompts

### Etapa 0 — Spike de vazão da USB (Sonnet, medium)

```text
Leia o CLAUDE.md da raiz e firmware/CLAUDE.md. Leia docs/plano_agentes_serial.md (§3).

Objetivo: medir se a USB Serial/JTAG do ESP32-C6 (WeAct, /dev/ttyACM0, ESP-IDF v6.1) sustenta a telemetria do
Módulo 1 indo para o notebook, ANTES de qualquer mudança no firmware principal.

Faça um app ESP-IDF mínimo e separado em firmware/spike_usb/ (não mexa em firmware/modulo1/):
- uma tarefa que escreve linhas de 540 bytes terminadas em \n, com número de sequência e esp_timer no início,
  a cada 1 ms e a cada 0,85 ms, usando o driver usb_serial_jtag com escrita sem bloquear (timeout 0) e
  contando quantas linhas o driver recusou;
- um script Python (só stdlib + pyserial) em firmware/spike_usb/ que lê por 60 s e informa: linhas/s, kB/s,
  sequência perdida, maior intervalo entre linhas no PC, e o contador de recusas do ESP.
Meça também: (a) o que acontece com a escrita quando nenhum programa está lendo a porta (bloqueia? descarta?);
(b) se o log do IDF (ESP_LOG) na mesma USB atrapalha a vazão; (c) a vazão no sentido PC→ESP com 100 linhas/s
de 1024 bytes.

Entregue em firmware/spike_usb/RESULTADO.md: as contas, os números medidos e uma conclusão (atende ou não 1164
linhas/s de 540 B com folga). Se não atender, liste opções simples e pare. Faça commit antes de começar e ao fim.
<bloco KISS>
```

### Etapa 1 — Lista de mudanças e contrato da ponte (Opus, high)

```text
Leia o CLAUDE.md da raiz, firmware/CLAUDE.md, hardware/CLAUDE.md e docs/plano_agentes_serial.md inteiro
(as decisões D1 a D4 e as premissas P1 a P3 já foram confirmadas por mim; não as reabra). Leia o TR-01 em latex/secoes/ (não só o PDF),
docs/CONTEXTO_PROJETO.md, hardware/etapa1_levantamento.md §7, hardware/layout/checklist.md §6 e
hardware/fab/bom_sctr_mod1.csv.

Contexto: a placa foi para a produção. O professor permitiu trocar o Wi-Fi por: MU → USB (serial) → notebook →
UDP/TCP num switch de 6 portas onde estão os outros módulos (ou scripts que os simulam). Não há roteador nem
DHCP no switch.

Entregue dois arquivos, sem editar o TR-01, o CONTEXTO nem código (regra do CLAUDE.md: apontar, não editar):

1. docs/mudancas_tr01_serial.md — tabela "local (arquivo:linha) | texto atual | texto proposto | origem" com TODAS
   as mudanças no TR-01, no CONTEXTO e nos CLAUDE.md:
   - pendências de hardware (D4): burden 150 Ω e K = 2000/150 na eq. (c4) e onde K aparecer, RC 4,7 kΩ/4,7 nF,
     barramento 2,12 Vpp, J7 e J8 retirados (RI-04, RI-05 com log pela USB), entrada externa retirada (RS-03,
     RS-04, §3, rastreabilidade), strapping com GPIO8, RR-06 do layout;
   - comunicação: todo requisito, premissa, pendência, decisão, ensaio, figura e linha da RTA que cite Wi-Fi,
     roteador, TCP/UDP na MU, SSID, IP fixo da MU ou `destinos`. Para cada um: reescrever, retirar ou substituir.
     Requisitos novos só se forem indispensáveis (ex.: a ponte não pode bloquear a MU; perda da ponte = antiga
     perda de Wi-Fi em RE-13/RA-03). Novas DEC para D1–D4. Recalcule a utilização da RTA sem wifi/tiT/ISR_WIFI
     e diga o que passa a depender de medição (custo da escrita na USB).
   Marque o que conflita entre si ou com algum requisito do professor (RQ-xx) e pare nesses pontos com opções.

2. docs/interface_serial.md — o contrato que o firmware (sessão 2B) e a ponte (sessão 2C) vão seguir em paralelo,
   curto (uma a duas páginas):
   - enquadramento: uma mensagem por linha terminada em \n; como a ponte distingue pacote de telemetria, resposta
     de CFG/CMD, linha de log (RI-05) e saída do boot/ROM (sugestão KISS: JSON começa com '{', o resto é log);
   - MU → ponte: telemetria (a ponte envia por UDP a cada destino do seu arquivo); respostas (a ponte devolve
     à conexão TCP que pediu — defina como, ex.: pelo idRequisicao);
   - ponte → MU: linhas de CFG/CMD recebidas no TCP 5000 do notebook; comandos de bancada '!' (de onde vêm
     agora que a ponte é dona da porta);
   - o que a MU faz quando ninguém lê a USB (não bloquear; descartar e contar em pacotesDescartados, RA-03);
   - limites: 1024 bytes por linha (RI-08), 2 conexões TCP, destinos fixos na ponte;
   - o que sai do protocolo (o campo `destinos`) e o que fica igual (formato JSON do Apêndice, portas).
   Use os números de firmware/spike_usb/RESULTADO.md se já existir; se não, deixe a vazão como premissa a
   confirmar.

Mostre a conta de todo número. Faça commit antes de começar e ao fim, e pare para eu aprovar.
<bloco KISS>
```

### Etapa 2A — Aplicar no TR-01 e no CONTEXTO (Sonnet, medium)

```text
Leia o CLAUDE.md da raiz e docs/mudancas_tr01_serial.md, que eu aprovei (com as alterações anotadas nele, se
houver). Aplique exatamente essa lista em latex/secoes/, docs/CONTEXTO_PROJETO.md, no CLAUDE.md da raiz e na
linha de comunicação de hardware/CLAUDE.md. Não mexa em firmware/ (outra sessão está editando).

- Não invente mudanças fora da lista; se um trecho da lista não bater com o arquivo, ou se achar outra menção a
  Wi-Fi/roteador/TCP na MU que a lista esqueceu, anote no fim do arquivo da lista e me pergunte.
- Atualize a revisão na capa (00_capa.tex) e a tabela de rastreabilidade (08_rastreabilidade.tex).
- Recompile latex/main.pdf (3 passadas de pdflatex, como nos commits anteriores) e confirme: sem erro, sem
  referência indefinida, número de páginas.
- Depois: grep por "Wi-Fi", "roteador", "SSID", "GPIO16", "GPIO23", "180" e "J7" em latex/ e docs/ e me mostre o
  que sobrou e por quê.
Commit antes de começar e ao fim; pare para aprovação.
<bloco KISS>
```

### Etapa 2B — Firmware (Opus, high)

```text
Leia o CLAUDE.md da raiz, firmware/CLAUDE.md, docs/plano_agentes_serial.md, docs/interface_serial.md e
docs/mudancas_tr01_serial.md (aprovados), e firmware/spike_usb/RESULTADO.md. O TR-01 está sendo editado em
paralelo por outra sessão: siga a lista aprovada, não os .tex antigos.

Escopo: firmware/modulo1/ (exceto ferramentas/, que é de outra sessão) e firmware/CLAUDE.md.

1. Hardware final: K = 2000/150 (mu_rms.h e onde K ou 180 Ω aparecerem, inclusive mu_mock e testes, com o
   barramento de 2,12 Vpp ↔ 10 A); comentários e pinos conferidos com a lista (log pela USB, sem J7/J8).
   Mostre a conta das constantes em ponto fixo.
2. Comunicação: troque a rede pela USB segundo docs/interface_serial.md.
   - Apague o Wi-Fi, o servidor TCP, o UDP, wifi_local.h(.exemplo), mu_teste_rede, sdkconfig.final que exigia
     wifi_local.h e as opções de Kconfig sem uso. Retire `destinos` da configuração, do serviço e da NVS.
   - T_TX escreve cada pacote uma vez na USB, sem bloquear (RA-03: fila cheia ou USB sem leitor = descarta, consome
     a sequência e incrementa pacotesDescartados). T_CFG lê linhas da USB em vez do socket; a mesma leitura atende
     os comandos '!' de bancada.
   - O log (RI-05) e os pacotes dividem a USB conforme o contrato; garanta que nenhuma escrita de log faça espera
     ativa que atrase T_PROC (veja DEC-49 e o histórico em firmware/CLAUDE.md).
   - Prioridades: tire wifi/tiT da conta; não mude prioridades das tarefas sem me mostrar o motivo.
3. Testes: rode test/rodar_testes_host.sh e test/rodar_qualidade.sh; atualize/retire testes de rede; compile as
   variantes que restarem (mock e ADC real; a placa não chegou, P3: grave e teste só com o mock, e a de ADC real
   só precisa compilar). Grave na WeAct (/dev/ttyACM0) e confirme boot, telemetria na USB e o comportamento sem
   leitor na porta. Ensaios longos e de tempo ficam para a etapa 3.
4. Atualize firmware/CLAUDE.md (Regras e Estado atual) e RASTREABILIDADE.md, sem apagar histórico de medições:
   marque o que perdeu validade com a troca.

Se o contrato não fechar com algum requisito, pare e me mostre opções. Commit antes de começar, um commit por
item acima, e pare para aprovação ao fim.
<bloco KISS>
```

### Etapa 2C — Ponte no notebook e simuladores (Sonnet, high)

```text
Leia o CLAUDE.md da raiz, firmware/CLAUDE.md (seção de ferramentas), docs/plano_agentes_serial.md,
docs/interface_serial.md (aprovado) e firmware/spike_usb/RESULTADO.md. Escopo: só firmware/modulo1/ferramentas/.
O firmware está sendo alterado em paralelo; use o contrato, não o código atual da MU, como referência.
Notebook: Fedora 44 (P1). Se faltar pyserial, me passe o comando (python3-pyserial pelo dnf) antes de instalar.
O switch não tem DHCP (P2): nada de descoberta automática; IPs e portas só no ponte.json.

Entregue:
1. ferramentas/ponte.py — um arquivo, Python 3 + pyserial, sem asyncio nem frameworks (threads ou selectors):
   - abre a serial da MU; linhas de telemetria → UDP para cada destino de um arquivo ponte.json
     (ex.: {"serial": "/dev/ttyACM0", "destinos": ["192.168.0.20:5005"], "porta_tcp": 5000});
   - escuta TCP 5000 (no máximo 2 conexões, como RI-08), repassa linhas à MU e devolve cada resposta à conexão
     que pediu, conforme o contrato;
   - linhas de log vão para a tela e para um arquivo com hora do PC;
   - comandos '!' de bancada conforme o contrato;
   - mede e imprime a cada 10 s: linhas/s, perdas pela sequência, e o tempo entre ler a linha da serial e o
     sendto (para a parcela do Módulo 1 nos 32 ms, decisão D3);
   - se a serial cair (MU reiniciando), reabre sozinha sem derrubar os clientes TCP.
2. Simuladores mínimos dos outros módulos, reaproveitando receptor_telemetria.py: um receptor UDP (Módulo 2) que
   valida o formato do Apêndice e um cliente TCP que manda CFG/CMD de exemplo. Se receptor_telemetria.py já fizer
   isso, só adapte.
3. Adapte ensaios_bancada.py para falar com a MU através da ponte (a porta serial agora é dela).
4. Teste sem a MU: um modo de teste (ex.: --serial-falsa com um pty do Linux) que prove UDP, TCP, roteamento das
   respostas e a reabertura da serial. Depois teste com a WeAct quando o firmware da sessão 2B existir.
5. README curto em ferramentas/ (como ligar no switch, IPs estáticos nos PCs — o switch não tem DHCP —, e como rodar).

Commit antes de começar e ao fim; pare para aprovação.
<bloco KISS>
```

### Etapa 3 — Integração e ensaios (Opus, high)

```text
Leia o CLAUDE.md da raiz, firmware/CLAUDE.md, docs/plano_agentes_serial.md e docs/interface_serial.md. As
branches das sessões 2A, 2B e 2C foram juntadas no master (confira com git log; se não, pare e me diga).

1. Rode os testes do host e compile/grave na WeAct com o ADC mock (a placa ainda não chegou, P3). Suba a ponte e
   os simuladores (localhost primeiro; depois, se eu disser que o switch está ligado, num segundo PC com IP
   estático, porque o switch não tem DHCP).
2. Refaça os ensaios de ferramentas/ensaios_bancada.py que dependem de rede ou de tempo: RD-04 (MED_EVENTO ≤ 1 ms),
   RD-05, RE-05, RE-13/RA-03 com a ponte parada e reiniciada (sequência e pacotesDescartados), carga de CFG,
   watchdog, e a RTA (utilização em EVENTO sem a pilha de rede). Registre em ferramentas/registros/.
3. Meça a parcela do Módulo 1 nos 32 ms até o pacote sair no switch (D3): degrau → MED_EVENTO no receptor,
   separando MU, USB e ponte. Mostre as contas.
4. Atualize RASTREABILIDADE.md e firmware/CLAUDE.md com os números; aponte (sem editar) o que precisa mudar no
   TR-01 por causa das medições.
Commit antes de começar e ao fim; pare para aprovação. Depois eu rodo /code-review high e /simplify.
<bloco KISS>
```

## 7. Depois

- `/code-review high` no PR do firmware e da ponte; `/simplify` para cortar o que sobrou de complexidade.
- Quando a placa chegar: ensaios com o SCT e o gerador (RA-04 com o burden de 150 Ω, VT-05 com o relé).
