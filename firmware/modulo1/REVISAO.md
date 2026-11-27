# Revisão de qualidade do firmware do Módulo 1

Revisão de `firmware/modulo1/` no commit `e1f2c9f`, em 05/11/2026, feita por quem não escreveu o código. Nada foi corrigido: o único
arquivo novo é este. Nenhum ensaio usou a placa.

## Resumo

- **36 achados:** nenhum Crítico, 2 Altos, 13 Médios e 21 Baixos. Um dos Médios é **decisão do usuário** (PL-04).
- **Os dois Altos travam o controle remoto da MU:** PL-01 esgota as 2 conexões TCP com conexões mortas, e NP-01 deixa uma configuração
  corrompida em ERRO para sempre, sem saída remota. NP-01 precisa de decisão no TR-01.
- **Corridas reais em T_CFG:** NP-03, NP-04, NP-05 e NP-08 foram reproduzidas, forçando a ordem exata entre as tarefas. A pior delas responde ACK a
  `habilitado = falso` e a MU continua publicando.
- **Matriz:** dos 11 itens "Verificado", 4 não se sustentam como estão (RE-01, RE-10, RE-12 e RP-06). Dois testes dão confiança falsa:
  `test_desabilitar_corrida_com_evento` monta o cenário escrevendo direto no estado, e `test_gerente_de_configuracoes` não tem preempção.
- **PDF do TR-01:** não está desatualizado em relação à fonte. O PDF traz os 78 IDs, e a comparação palavra a palavra do texto dos requisitos só acusa nomes de macros do
  LaTeX. Os dois ainda não têm as mudanças aprovadas listadas em `firmware/CLAUDE.md`, como RE-05 com 60 ms e `[espidf]` v6.1.

## O que foi executado

| Verificação | Resultado |
|---|---|
| `test/rodar_testes_host.sh` | 120 testes, 0 falhas |
| `test/rodar_qualidade.sh --linhas` | 120 testes, 0 falhas, sem UB. Cobertura de 98,4 a 100 % das linhas, sem `mu_placa` |
| `ferramentas/rastreabilidade.py`, em cópia | Saída idêntica à `RASTREABILIDADE.md` versionada |
| Compilação em worktree próprio | As 4 variantes compilam, sem aviso em `mu_*` (tabela abaixo) |
| `sdkconfig` versionado × gerado de `sdkconfig.defaults` | Sem diferença |
| Reproduções e mutações | Em programas fora do repositório (Apêndice A) |

| Variante | Binário | Código de bancada na imagem (`nm`) | `mu_mock` na imagem |
|---|---|---|---|
| Padrão (mock, bancada ligada) | 985.808 B | Sim | Sim |
| `CONFIG_MU_BANCADA_SERIAL` desligado | 976.592 B | Não (seções descartadas pelo ligador) | Sim |
| `CONFIG_MU_FONTE_ADC_REAL` ligado | 991.888 B | Sim | Não |
| ADC real, bancada desligada | 982.672 B | Não | Não |

## Lista de achados

| ID | Sev. | Requisito | Achado | Confiança |
|---|---|---|---|---|
| PL-01 | Alto | RI-08, RF-10, RE-12 | Conexões TCP mortas ocupam as 2 vagas para sempre | Confirmado |
| NP-01 | Alto | RE-02, RE-12 | Configuração corrompida: ERRO permanente, sem saída remota | Confirmado |
| PL-02 | Médio | RI-05 | T12 e o ACK de RECUPERAR somem do log em 80 % das vezes | Confirmado |
| PL-03 | Médio | RA-01, PR-07 | Rajada de linhas em T_CFG leva ao watchdog | Plausível |
| PL-04 | Médio | RP-04, RI-12 | **Decisão do usuário:** a gravação atrasa a mensagem seguinte além de 10 ms | Confirmado |
| NP-02 | Médio | RI-13, RP-01 | CFG_ESCRITA em ERRO recebe ACK e nunca é aplicada | Confirmado |
| NP-03 | Médio | RE-06, RE-09 | ACK de `habilitado = falso` sem efeito, se o evento começa no atendimento | Confirmado |
| NP-04 | Médio | RE-06, RP-06 | ACK de `habilitado = falso` sem efeito, se T05 vem antes da manutenção | Confirmado |
| NP-05 | Médio | RP-03 | `mu_config_publicar` pode escolher o slot em uso por T_PROC | Confirmado |
| NP-06 | Médio | RI-09 | MED_PERIODICA repete o timestamp do último MED_EVENTO | Confirmado |
| MX-01 | Médio | RE-08, RE-09 | `test_desabilitar_corrida_com_evento` passa por construção | Confirmado |
| MX-02 | Médio | RE-12 | "Verificado" sem TCP e falso com configuração corrompida | Confirmado |
| MX-03 | Médio | RP-06 | Nenhum teste percebe gravar sem pausar a aquisição | Confirmado |
| MX-04 | Médio | RP-03 | Os testes de RP-03 não verificam a fronteira nem a corrida | Confirmado |
| MX-07 | Médio | Todos os "Verificado" da placa | Ensaios sem critério automático e sem resultado guardado | Confirmado |
| PL-05 | Baixo | RI-12, RP-04 | Erro e envio parcial ignorados em `send` | Confirmado |
| PL-06 | Baixo | RF-16 | Período de T_LED igual ao prazo do LED: sem folga | Confirmado |
| PL-07 | Baixo | RR-08, RD-07 | Caminho de T_PROC ainda executa da flash | Confirmado (o efeito é Plausível) |
| NP-07 | Baixo | RI-09, RF-12 | Sequência fora de ordem quando T_PROC preempta T_PER | Confirmado |
| NP-08 | Baixo | RP-06 | `mu_proc_pausar` grava em NORMAL e zera os buffers se T05 cair na checagem | Confirmado |
| NP-09 | Baixo | RP-02 | Arredondar antes de validar aceita e recusa valores errados | Confirmado |
| NP-10 | Baixo | RF-05 | `|d| <= 65535` não vale com a curva real | Confirmado |
| NP-11 | Baixo | RE-03, RE-02 | `mu_nvs_iniciar` apaga a configuração sem registrar | Plausível |
| NP-12 | Baixo | RE-11 | T11 fora do seqlock: pacote NORMAL com `causaErro` | Plausível |
| MX-05 | Baixo | RE-01 | "Verificado" sem energização | Confirmado |
| MX-06 | Baixo | RE-10 | "Verificado" só com o mock, e o estouro é um indicador forçado | Confirmado |
| MX-08 | Baixo | RF-06, RD-04, RE-01, RE-10 | Tempos no PC que o próprio mock produz | Confirmado |
| MX-09 | Baixo | RF-01, RF-04, RF-11, RE-01, RE-11, RI-07 | Testes que citam o requisito sem verificar o critério | Confirmado |
| MX-10 | Baixo | Matriz | O script não atribui os testes mais fortes | Confirmado |
| CO-01 | Baixo | Vários | Comentários que não batem com o código | Confirmado |
| CO-02 | Baixo | RE-10, RE-11 | Constantes e textos duplicados que podem divergir | Confirmado |
| CO-03 | Baixo | RF-07, RE-10 | Dois pontos em que o texto do TR-01 e o código divergem | Confirmado |
| CS-01 | Baixo | RR-02 | Comandos `!` também são aceitos pelo TCP | Confirmado |
| CS-02 | Baixo | RR-02, RI-06 | Sem perfil de firmware final; rede falsa não depende da opção de bancada | Confirmado |
| CS-03 | Baixo | – | Código morto | Confirmado |
| CS-04 | Baixo | RE-10 | Decisão de RE-10 duplicada nas duas fontes de ADC | Confirmado |

*Confirmado* significa reproduzido em programa ou deduzido do código sem depender de suposição sobre o ambiente; quando não houve execução, o
achado diz isso. *Plausível* significa que o caminho existe, mas o efeito depende de algo que só a placa mostra.

## 1. `components/mu_placa/`

### PL-01 · Alto · Conexões TCP mortas ocupam as 2 vagas para sempre

- **Local:** `mu_controle.c:98-116` (o servidor não liga keepalive), `:126-135` (vagas cheias: fecha a conexão nova).
- **Requisito:** RI-08, e por consequência RF-10, RE-12, RE-05 e RP-01.
- **Cenário:** dois clientes conectados. O roteador cai (VT-12) ou um cliente perde energia, e o FIN não chega. Cada cliente recria o socket quando a rede volta. A
  MU não transmite nada num socket ocioso, então o lwIP nunca descobre que a conexão morreu. As duas vagas seguem ocupadas e `aceitar` fecha toda conexão nova.
  A partir daí não há FIM_EVENTO, RECUPERAR nem CFG_ESCRITA até reiniciar a placa.
- **Evidência:** não há `SO_KEEPALIVE` nem tempo de inatividade em `components/`. O único `setsockopt` em conexão aceita é `TCP_NODELAY`, em `mu_controle.c:129`.
  `!teste_rede` só libera vaga com `close()` (`mu_teste_rede.c:118`), portanto nunca passa por este caso.
- **Confiança:** Confirmado por leitura; não executado, porque exige roteador.
- **Como provar:** com o roteador, conecte 2 clientes, bloqueie o FIN no PC (`iptables -A OUTPUT -p tcp --dport 5000 -j DROP`) e mate os clientes. Remova a regra e tente
  conectar: a conexão é fechada na hora, e continua sendo depois de vários minutos.

### PL-02 · Médio · T12 e o ACK de RECUPERAR somem do log em 80 % das vezes

- **Local:** `mu_controle.c:19,78-81`; `mu_tarefas.c:39,383`.
- **Requisito:** RI-05 ("100 % das transições exercitadas" em VT-11).
- **Cenário:** RECUPERAR em ERRO. T_CFG espera 20 ms e reinicia. T_LED, a única tarefa que escreve o log, roda a cada 100 ms.
  Conta: chance de T_LED rodar na espera = 20 ms / 100 ms = 20 %. Em 80 % das vezes, a linha de T12 e o registro do ACK se perdem no reinício.
- **Evidência:** as duas constantes acima. Além disso, `registrar_transicoes` (`mu_tarefas.c:233-246`) percorre por ID e imprime o estado atual: T08 seguida de T07
  na mesma janela de 100 ms sai fora de ordem, e com o estado errado na primeira linha.
- **Confiança:** Confirmado pela conta; não executado na placa.
- **Como provar:** 20 ciclos de `!sem_adc` + RECUPERAR, com captura no GPIO16. Conte as linhas `T12`: o esperado é cerca de 4 em 20.

### PL-03 · Médio · Rajada de linhas em T_CFG leva ao watchdog

- **Local:** `mu_controle.c:43-83,204-217`.
- **Requisito:** RA-01 (reinício indevido), RD-07; depende de PR-07.
- **Cenário:** um cliente com defeito envia linhas sem parar, por exemplo só `\n`. Enquanto houver bytes no socket, `select` volta na hora, e T_CFG (prioridade 17) fica sempre
  pronta. T_LED (5) e a tarefa ociosa não rodam, e o watchdog de 1 s reinicia a MU no meio da medição. O limite só existe como premissa (PR-07), sem nenhuma proteção.
- **Evidência:** `firmware/CLAUDE.md` mede CPU de 55 %, com pico de 70,6 %, a 100 mensagens/s. Não há limite de taxa em `atender_tcp` nem em `atender_bytes`.
  Vale a ressalva de que PR-07 exclui esse tráfego; o achado é que violar a premissa reinicia a medição, em vez de só atrasar o controle.
- **Confiança:** Plausível.
- **Como provar:** na placa, um cliente manda `\n` em laço na porta 5000 por 30 s. Observe `causaReinicio` = `WATCHDOG` no pacote seguinte.

### PL-04 · Médio · **Decisão do usuário:** a gravação atrasa a mensagem seguinte além de 10 ms

- **Local:** `mu_controle.c:54,75`; `ferramentas/ensaios_bancada.py:180`.
- **Requisito:** RP-04, RI-12.
- **Origem:** resposta antes da gravação, decisão aprovada e não reaberta aqui. A resposta da própria mensagem continua rápida. O defeito é na **seguinte**.
- **Cenário:** em DESABILITADO, com tráfego dentro de PR-07, uma CFG_ESCRITA em t = 0 dispara `mu_servico_manutencao`, que prende T_CFG na gravação. Outra mensagem, em t = 10 ms, fica no
  socket até o fim dela.
  Conta, com os números de `firmware/CLAUDE.md`: 22,3 ms de gravação − 10 ms = 12,3 ms de espera, mais 0,8 ms de atendimento = 13,1 ms, acima dos 10 ms.
- **Evidência:** a métrica `s_maior_resposta_us` começa em `mu_controle.c:54`, depois de T_CFG ler a linha, então não enxerga essa espera. `nvs_longo` usa 100 ms entre escritas.
  Os "794 us" registrados medem a partir do início do atendimento.
- **Confiança:** Confirmado pela conta; não medido.
- **Como provar:** `nvs_longo` com 10 ms entre escritas, medindo no cliente do envio à resposta. Procure as respostas acima de 10 ms nas viradas de página da NVS.

### PL-05 · Baixo · Erro e envio parcial ignorados em `send`

- **Local:** `mu_controle.c:88`.
- **Requisito:** RI-12, RP-04.
- **Cenário:** um cliente para de ler, e o buffer de envio do TCP (5760 bytes) enche. `send` com `MSG_DONTWAIT` falha ou envia só parte da linha. A resposta se perde, ou sai
  cortada e a seguinte se cola nela, e o cliente recebe um JSON inválido. O log registra ACK mesmo assim, e `s_t_ultima_resposta_us` é atualizado (`:68`).
- **Evidência:** o retorno é descartado.
- **Confiança:** Confirmado por leitura.
- **Como provar:** cliente que envia 100 CFG_ESCRITA sem ler e só depois lê tudo. Valide cada linha: faltam respostas ou há linha inválida.

### PL-06 · Baixo · Período de T_LED igual ao prazo do LED

- **Local:** `mu_tarefas.c:39,360-366,383`.
- **Requisito:** RF-16 (Should), até 100 ms após a transição.
- **Cenário:** a transição cai logo depois de T_LED ler o estado. A próxima leitura vem 100 ms depois, mais o tempo em que as tarefas acima de T_LED (prioridade 5) a seguram, mais o
  envio ao LED. O limite é excedido por construção nesse caso.
- **Evidência:** período = prazo = 100 ms; a folga é zero.
- **Confiança:** Confirmado pela conta.
- **Como provar:** analisador lógico em GPIO21 (transição T07) e na linha de dados do LED, em 100 eventos fora de fase com T_LED. Procure atraso acima de 100 ms.

### PL-07 · Baixo · Caminho de T_PROC ainda executa da flash

- **Local:** `mu_tarefas.c:73`; `mu_rede.c:138`; comentário em `mu_nucleo/linker.lf:1-2`.
- **Requisito:** RR-08 (segundo a proposta registrada em RASTREABILIDADE), RD-07.
- **Cenário:** o `linker.lf` diz que T_PROC está na IRAM porque o primeiro quadro com cache frio levou 235 us, acima dos 200 us. Mas `fila_enfileirar` chama `mu_rede_conectada`, e o
  laço chama `ulTaskGenericNotifyTake`; os dois estão na flash. Com o rádio transmitindo e disputando o cache, esse custo pode voltar.
- **Evidência:** `nm` na imagem real sem bancada: `mu_rede_conectada` em `0x420112f0` e `ulTaskGenericNotifyTake` em `0x420acf02` (flash); `t_proc` em `0x408022c0` (IRAM).
- **Confiança:** a colocação é Confirmada; o efeito no prazo é Plausível, pois as medições registradas (até 165/170 us) foram feitas sem pacote saindo pelo rádio.
- **Como provar:** repetir a medição de T_PROC C/R em EVENTO com o rádio transmitindo a 1280 pacotes/s (VT-08).

## 2. `components/mu_nucleo/` e `components/mu_protocolo/`

### NP-01 · Alto · Configuração corrompida: ERRO permanente, sem saída remota

- **Local:** `mu_config.c:105-110`; `mu_nvs.c:70`; `mu_proc.c:88`; `mu_servico.c:405`.
- **Requisito:** RE-12 ("a MU volta a NORMAL ou DESABILITADO") contra RE-02 e a Tabela de ações ("Gravar NVS" só em DESABILITADO).
- **Cenário:** blob na NVS corrompido ou **de outro tamanho**. Basta um firmware novo que mude `mu_config_t`, porque `lido != sizeof(registro)` vira corrupção. T02 leva a ERRO. CFG_ESCRITA recebe ACK,
  mas não pode gravar. RECUPERAR recebe ACK e reinicia, e T02 volta igual. A única saída é `!apagar_nvs`, que não existe com a bancada desligada; no firmware final, só apagando a flash por cabo.
- **Evidência:** reprodução R5, em 3 reinícios seguidos: `origem=2 estado=ERRO causa=2`; `CFG_ESCRITA: ACK; manutencao=0, corrompido=1`; `RECUPERAR: ACK; reinicio pedido=1`.
- **Confiança:** Confirmado.
- **Decisão necessária no TR-01**, porque a correção esbarra na Tabela de ações: (a) apagar a chave em T12 quando a causa for `CFG_INVALIDA`; (b) permitir gravar em ERRO nesse caso; ou (c) aceitar e
  documentar que o reparo exige cabo.
- **Como provar:** teste no PC: armazenamento corrompido, `mu_config_carregar`, CFG_ESCRITA, manutenção e novo `mu_config_carregar`. Na placa, `!corromper_nvs`, `!reiniciar` e 3 ciclos de RECUPERAR.

### NP-02 · Médio · CFG_ESCRITA em ERRO recebe ACK e nunca é aplicada

- **Local:** `mu_proc.c:43` (em ERRO, retorna antes de `mu_config_adquirir`, na linha 59); `mu_servico.c:302`.
- **Requisito:** RI-13, RP-01, DEC-08 ("vale na RAM após o ACK"); a Tabela de ações permite aceitar em ERRO.
- **Cenário:** em ERRO, CFG_ESCRITA com `tNormalMs` e `destinos`. A resposta diz `versaoConfigAplicada: 7`, mas T_PER e T_TX seguem com a configuração antiga, e MED_PERIODICA continua com `versaoConfig: 0`. Depois de
  RECUPERAR, a escrita se perde.
- **Evidência:** reprodução R4: resposta `ACK ... "versaoConfigAplicada":7 ... "estado":"ERRO"`; após 1000 passos de T_PROC, `ativa versao=0 tNormal=50 destino porta=5001; MED_PERIODICA.versaoConfig=0`.
- **Confiança:** Confirmado.
- **Como provar:** teste no PC: `mu_mock_adc_agendar_falha`, um passo, CFG_ESCRITA, vários passos e comparar `versaoConfig` do pacote com `versaoConfigAplicada`.

### NP-03 · Médio · ACK de `habilitado = falso` sem efeito, se o evento começa no atendimento

- **Local:** `mu_servico.c:269,310`; `mu_maquina.c:222-226`.
- **Requisito:** RE-06, RE-09, T06, T10.
- **Cenário:** em NORMAL, chega `habilitado = falso`. A checagem de EVENTO da linha 269 passa. T07 acontece enquanto T_CFG valida. Na linha 310, `mu_maquina_cfg_habilitado` devolve `MU_NACK_EM_EVENTO`, e o retorno é **ignorado**.
  O cliente recebe ACK, a versão avança e a configuração diz falso. Mas a máquina segue habilitada: o evento acaba e a MU continua publicando, para sempre. Retransmitir a mesma versão só repete o ACK (RP-05). T10 também é contada, sem NACK.
  **Variante:** com a ordem inversa, T08 logo depois da checagem da linha 269, a máquina desabilita sem que a configuração mude, e T05 pode desfazer isso na manutenção seguinte.
- **Evidência:** reprodução R2: `ACK ... "versaoConfigAplicada":1`; `T10 contados=1; cfg.habilitado=0; maquina.habilitado=1`; 2 s depois do fim do evento, `estado=NORMAL, T06=0, gravacoes=0`. O comentário de `mu_maquina.c:228-230` afirma o contrário. Veja MX-01.
- **Confiança:** Confirmado, com a preempção forçada; a janela real é a validação de T_CFG, da ordem de 100 us.
- **Como provar:** teste no PC com `-Wl,--wrap=mu_detector_alpha_q32`, em que o invólucro processa o quadro de T07 antes de retornar.

### NP-04 · Médio · ACK de `habilitado = falso` sem efeito, se T05 vem antes da manutenção

- **Local:** `mu_servico.c:309` (em DESABILITADO, adia a aplicação), `:405` (`mu_proc_pausar` falha fora de DESABILITADO, e a manutenção retorna sem aplicar).
- **Requisito:** RE-06, RP-06.
- **Cenário:** `habilitado = verdadeiro` foi gravado, e T05 está nos 33,6 ms de espera dos buffers. Chega v3 com `habilitado = falso`, ACK. O quadro de T05 cai durante o envio da resposta. Em NORMAL, a manutenção não grava nem aplica. Daí em
  diante `cfg.habilitado = 0` e `maquina.habilitado = 1`: a MU publica sem parar, com v3 nunca gravada.
- **Evidência:** reprodução R2b: `1 s depois: estado=NORMAL, cfg.habilitado=0, maquina.habilitado=1, manutencao gravou=0`; T06 continuou em 1, do ciclo anterior.
- **Confiança:** Confirmado; a ordem dos passos é a mesma de T_CFG e T_PROC, sem nenhum gancho.
- **Como provar:** teste no PC: ACK da habilitação, manutenção, 42 quadros, CFG com `habilitado = falso`, 1 quadro, manutenção, e conferir `habilitado`. Na placa, varrer o intervalo entre as duas escritas em torno de 33,6 ms.

### NP-05 · Médio · `mu_config_publicar` pode escolher o slot em uso por T_PROC

- **Local:** `mu_config.c:128-129,136-139`; o comentário de `:132-135` afirma que é seguro.
- **Requisito:** RP-03, RI-07.
- **Cenário:** v1 está pendente no slot 1. Vem v2. T_CFG lê `ativa = 0`. T_PROC preempta e adquire: `ativa = 1`, `pendente = -1`. T_CFG lê `pendente = -1` e escolhe `livre = 1`, **o slot em uso**. T_PER, T_TX ou T_PROC podem ler `id_mu`, `destinos`, ganho ou limiares pela metade.
  Como a condição aparece: v1 ainda pendente quando v2 é publicada. Isso ocorre sem violar PR-07 em DESABILITADO, pois T_PROC fica sem adquirir durante a pausa de gravação, e v2 é atendida logo depois dela.
  Conta da janela: cerca de 3 instruções a 160 MHz = 19 ns; 19 ns / 781 us = 2,4 × 10⁻⁵ por ocorrência da condição. É raro, mas é justamente a garantia que os 3 slots deveriam dar.
- **Evidência:** reprodução R1: `depois: ativa=slot 1, ultima (escrita)=slot 1`. Com as duas leituras invertidas, o mesmo programa dá `ultima=slot 0`, e os 120 testes continuam passando (mutação M5). Isso mostra que a ordem é a causa e que os testes não a enxergam.
- **Confiança:** Confirmado, com a preempção forçada.
- **Como provar:** copie `mu_config.c` compilando com `-include` de um cabeçalho que redefine `atomic_load` para chamar `mu_config_adquirir` antes de ler `pendente` (Apêndice A).

### NP-06 · Médio · MED_PERIODICA repete o timestamp do último MED_EVENTO

- **Local:** `mu_telemetria.c:71-74`, que compara só com a última periódica; `mu_maquina.c:127-129`, em que o quadro de T08 ainda publica.
- **Requisito:** RI-09 (`timestamps` estritamente crescentes em 100 % dos pacotes).
- **Cenário:** T08 publica o último MED_EVENTO com t = T. T_PER acorda antes do próximo quadro e publica com o mesmo T.
  Conta: chance por evento = 781,25 us / 50.000 us = 1,56 %. Em 20 eventos de VT-05: 1 − (1 − 0,0156)²⁰ = 27 %. Com T_normal = 1 ms: 781,25 / 1000 = 78 % por evento.
- **Evidência:** reprodução R3: `T08: ultimo MED_EVENTO t=4256250 seq=194`; `T_PER (status 0): MED_PERIODICA t=4256250 seq=195`. O Apêndice de pacotes, lido sozinho, permite isso ("instante do último quadro usado"); o critério de RI-09, não.
- **Confiança:** Confirmado.
- **Como provar:** teste no PC: evento até T08, depois `mu_telemetria_periodica` sem novo quadro. Na bancada, o receptor conta os timestamps repetidos em VT-05.

### NP-07 · Baixo · Sequência fora de ordem quando T_PROC preempta T_PER

- **Local:** `mu_telemetria.c:78` (consome a sequência) e `:93-95` (enfileira depois).
- **Requisito:** RI-09 ("sem retrocesso"), RF-12.
- **Cenário:** T_PER consome a sequência N. T07 vem nessa hora, e T_PROC enfileira MED_EVENTO com N + 1 antes. Depois entra o MED_PERIODICA N, com `estado: NORMAL` e timestamp menor, já em EVENTO.
  Conta: T_PER leva cerca de 31 us a cada 50 ms, logo 31 / 50.000 = 6 × 10⁻⁴ por evento.
- **Evidência:** reprodução R6: `fila[0]: MED_EVENTO seq=1 t=4105468`, `fila[1]: MED_PERIODICA seq=0 t=4104687 estado=NORMAL`. O comentário de `mu_telemetria.h` trata da atomicidade da sequência, não da ordem.
- **Confiança:** Confirmado, com a preempção forçada.
- **Como provar:** teste no PC com `-Wl,--wrap=mu_pacote_periodica`, em que o invólucro processa o quadro de T07.

### NP-08 · Baixo · `mu_proc_pausar` grava em NORMAL e zera os buffers se T05 cair na checagem

- **Local:** `mu_proc.c:88-91`.
- **Requisito:** RP-06(c), RF-05, RF-08.
- **Cenário:** janela de T05 aberta, como em NP-04, com uma nova configuração. T_CFG confere DESABILITADO, T_PROC executa T05, e T_CFG liga a pausa. A flash é gravada em NORMAL, e `mu_proc_retomar` zera os buffers em NORMAL. O RMS cai, T_PER publica valor errado e o detector pode disparar sem nenhuma mudança de corrente.
  A janela é de poucas instruções, por isso a severidade é baixa, apesar do efeito.
- **Evidência:** reproduções R9 e R9c: `gravacoes=3` em NORMAL; **T07 falso em 27 de 43 fases** do sinal; RMS(64) de 364 mA para 5000 mA reais.
- **Confiança:** Confirmado, com a preempção forçada.
- **Como provar:** teste no PC compilando `mu_proc.c` com `-include` de um cabeçalho que redefine `atomic_store` para processar 1 quadro antes de escrever em `pausado`.

### NP-09 · Baixo · Arredondar antes de validar aceita e recusa valores errados

- **Local:** `mu_servico.c:37,47`.
- **Requisito:** RP-02 (a validação contra as faixas da Tabela de parâmetros).
- **Cenário:** valores perto do limite. O comentário declara a escolha, mas a Tabela define a faixa no valor recebido, e os limites abaixo saem errados.
- **Evidência:** reprodução R8. **Aceitos, e deveriam ser recusados:** `deltaIAbs` 10,0004; `iMin` 10,0004; `ganho` 2,00003 e 0,49999; `offsetRms` 0,5004; `deltaIRel` 10,0001. **Recusados, e deveriam ser aceitos:** `hAbs` 0,4996 (com `deltaIAbs` = 0,5); `iMin` 0,0004; `deltaIAbs` 0,0004.
  `test_config_fora_de_faixa` usa 10,1 e 2,01, longe do limite.
- **Confiança:** Confirmado.
- **Como provar:** acrescentar esses valores a `test_config_fora_de_faixa`.

### NP-10 · Baixo · `|d| <= 65535` não vale com a curva real

- **Local:** `mu_canal.c:8-14`; `mu_rms.c:35`; `test_fuzz.c:242,287`.
- **Requisito:** RF-05 (fora da faixa elétrica).
- **Cenário:** o comentário supõe 3300 mV × 16 = 52.800. Pela curva medida, o código 4095 é 4068 mV. Num degrau de 0 a 4095, o sobressinal do FIR leva `d` a 67.782, e 67.782² = 4,59 × 10⁹ > 2³²: o quadrado dá a volta e o RMS sai baixo naquela janela. A soma não acumula erro, porque a mesma conta subtrai o valor depois.
  Não é alcançável com o grampeamento de RS-05 (3,6 V, cerca de 57.600 × 1,042 = 60.000), por isso a severidade é baixa.
- **Evidência:** reprodução R7, com a curva `código × 4068 / 4095`: `d=67782 ESTOURA o quadrado em 32 bits`. `test_fuzz_cadeia` diz usar "a calibração no pior caso", mas usa a ideal, de 3300 mV.
- **Confiança:** Confirmado (a aritmética); a ocorrência exige sinal acima do grampeamento.
- **Como provar:** repetir `test_fuzz_cadeia` com uma tabela de `mu_calibracao` de 4068 mV em 4095.

### NP-11 · Baixo · `mu_nvs_iniciar` apaga a configuração sem registrar

- **Local:** `mu_nvs.c:82-87`.
- **Requisito:** RE-03, RE-02.
- **Cenário:** `nvs_flash_init` devolve `NO_FREE_PAGES` ou `NEW_VERSION_FOUND`. A partição é apagada sem nenhuma linha de log, e a MU volta com `habilitado = verdadeiro` e os valores iniciais, mesmo que o operador a tenha desabilitado. Passa a publicar em vez de ficar em DESABILITADO.
- **Evidência:** só o erro final é registrado (`:88-90`).
- **Confiança:** Plausível; o gatilho não foi provocado.
- **Como provar:** gravar `habilitado = falso`, encher a partição NVS com outras chaves e reiniciar; observar o estado e o log.

### NP-12 · Baixo · T11 fora do seqlock

- **Local:** `mu_proc.c:51-54`, sem `geracao` em volta de `mu_maquina_falha_adc`.
- **Requisito:** RE-11, RI-10.
- **Cenário:** T_PER lê `estado = NORMAL`, T_PROC faz T11, e T_PER lê `causa_erro`. O pacote sai com `estado: NORMAL`, RMS válido e `causaErro: ADC_SEM_QUADRO`. A janela é de duas leituras seguidas, em uma transição que só acontece uma vez.
- **Evidência:** leitura de `mu_proc_instantaneo` (`mu_proc.c:144-145`). No caminho normal, o seqlock está certo: as escritas ficam entre as duas somas de `geracao`, e o leitor refaz a leitura.
- **Confiança:** Plausível; não reproduzido.
- **Como provar:** versão instrumentada de `mu_proc_instantaneo` que chama `mu_maquina_falha_adc` entre as duas leituras.

## 3. Auditoria da matriz

### Os 11 itens "Verificado"

| Item | Veredito | Motivo |
|---|---|---|
| RE-01 | **Rebaixar para Lógica ok** | Sem energização; teste por construção (MX-05) |
| RE-03 | Mantém | T03 no PC e fluxo em `nvs`; "sem publicar" vem de `test_estados_que_nao_publicam_periodico`, que a matriz não cita |
| RE-10 | **Rebaixar para Lógica ok com o ADC real** | Tempo medido só com o mock; estouro forçado (MX-06) |
| RE-11 | Mantém | `test_periodica_em_erro` confere o que o critério pede |
| RE-12 | **Rebaixar para Lógica ok** | Só pela serial, e falso depois de NP-01 (MX-02) |
| RD-08 | Mantém | A análise fecha: 1 / 46.080 s = 21,7 us ≤ 22 us. O teste só confere o mock, como a matriz já diz |
| RP-02 | Mantém, com ressalva | Teste forte; falha só nos limites por arredondamento (NP-09) |
| RP-05 | Mantém | `test_config_versao` confirma que não reaplica |
| RP-06 | **Rebaixar parcialmente** | (a) e (b) estão bem; a pausa durante a gravação não é verificada (MX-03) |
| RP-07 | Mantém | Valores literais da Tabela em `test_config_padrao`; `limiar` em `test_evento_campos_e_continuidade` |
| RA-01 | Mantém | `!travar` em T_CFG, 1,35 s, e causa no primeiro pacote. Só uma tarefa e uma execução, o que o critério admite |

### Amostra de "Lógica ok"

| Item | Veredito | Observação |
|---|---|---|
| RF-01 | Parcial | `decodificar_*` é bom; `fases_identificadas` só confere o mock (MX-09) |
| RF-04 | **Teste errado** | O citado não troca N nem olha pacote; quem cobre é `config_alternando_janela` (MX-09) |
| RF-06 | Fraco | (a) sai por construção (MX-08) |
| RF-08 | Bom | E o melhor teste, `degraus_de_1_1_e_0_9_limiar`, nem é citado (MX-10) |
| RF-09, RF-10 | Bom | Limites de tempo e referência conferidos com valores literais |
| RE-02 | Bom | Mas nenhum teste segue até o reinício (NP-01) |
| RE-08 | Parcial | `desabilitar_corrida_com_evento` passa por construção (MX-01) |
| RE-09 | Bom em ordem normal | `config_desabilitar_em_evento` confere 10 NACK, versão e cadência; a corrida fica de fora (NP-03) |
| RD-04 | Fraco no PC | Por construção (MX-08); `eventos` e `carga_cfg` medem de verdade |
| RI-11 | Bom | Índices, ordem das amostras e tamanho máximo |
| RP-03 | Fraco | Sem preempção e sem conferir a fronteira (MX-04) |
| RP-08 | Bom | (b) usa os valores literais do TR-01 |
| RA-03 | Bom na lógica | O descarte em T_TX (`mu_tarefas.c:206`) fica fora do PC |

### MX-01 · Médio · `test_desabilitar_corrida_com_evento` passa por construção

- **Local:** `test_maquina.c:350-367`, em especial `:355-356`.
- **Requisito:** RE-08, RE-09.
- **Cenário:** o teste declara simular a corrida, mas escreve `s_m.estado = MU_ESTADO_EVENTO` e `atomic_store(&s_m.habilitado, false)` direto, sem passar por `mu_maquina_cfg_habilitado`. Nessa ordem, a função real devolve NACK e não guarda o pedido. O teste aprova justamente o comportamento que o código não tem.
- **Evidência:** compare com NP-03, que usa os caminhos reais: `maquina.habilitado=1` e `T06=0`.
- **Confiança:** Confirmado.
- **Como provar:** trocar as duas escritas pela chamada real, com o evento já ativo: o teste falha na linha da T06.

### MX-02 · Médio · RE-12 "Verificado" sem TCP e falso com configuração corrompida

- **Local:** `RASTREABILIDADE.md:48`; `ensaios_bancada.py:136-148`.
- **Requisito:** RE-12.
- **Cenário:** todo o ensaio `falhas` passa pela serial USB. RI-08 define o TCP como canal de comandos, com ACK e reinício 20 ms depois, e `!teste_rede` não envia RECUPERAR. Além disso, o critério "volta a NORMAL ou DESABILITADO" é falso em T02 por configuração (NP-01).
- **Evidência:** `firmware/CLAUDE.md` não registra nenhum resultado de RE-12.
- **Confiança:** Confirmado.
- **Como provar:** RECUPERAR pelo TCP, 20 vezes, confirmando que o cliente recebe o ACK antes de a conexão cair.

### MX-03 · Médio · Nenhum teste percebe gravar sem pausar a aquisição

- **Local:** `mu_servico.c:405`; `mu_mock.c:160-173`, em que o armazenamento mock não confere a pausa.
- **Requisito:** RP-06 ("pausando a aquisição durante a gravação"), DEC-36.
- **Cenário:** alguém remove a pausa de `mu_servico_manutencao`, mantendo a checagem de estado. A flash passa a ser gravada com a aquisição ativa, e nada falha.
- **Evidência:** mutação M1, que troca `!mu_proc_pausar(s->proc)` por uma comparação de estado: **120 testes, 0 falhas**. `test_pausa_de_gravacao` chama `mu_proc_pausar` diretamente, sem passar pela manutenção.
- **Confiança:** Confirmado.
- **Como provar:** o `salvar` do mock passa a guardar `mu_proc_pausado` no momento da chamada, e o teste confere esse valor.

### MX-04 · Médio · Os testes de RP-03 não verificam a fronteira nem a corrida

- **Local:** `test_protocolo.c:845-865,868-901`, em especial o comentário de `:884-887`.
- **Requisito:** RP-03.
- **Cenário:** o comentário diz que T_PROC "pode adquirir o slot pendente no meio da publicação seguinte", mas o teste roda em sequência, sem preempção alguma. E a aplicação "na fronteira do quadro" não é observada.
- **Evidência:** mutação M2, que faz a troca de configuração **entre as fases do quadro**, viola RP-03 e dá 120 testes, 0 falhas. Mutação M5, com as leituras em ordem invertida: 0 falhas. Portanto, os dois testes aprovam tanto a versão com defeito (NP-05) quanto a sem.
- **Confiança:** Confirmado. O código atual está certo quanto à fronteira, por inspeção de `mu_proc.c:58-64`; o que falta é o teste.
- **Como provar:** configuração de teste com ganho diferente por versão, conferindo que as 3 fases do mesmo quadro usam a mesma versão; e o gancho de NP-05.

### MX-07 · Médio · Ensaios sem critério automático e sem resultado guardado

- **Local:** `ensaios_bancada.py:8`; `RASTREABILIDADE.md:5-6,10`.
- **Requisito:** todos os "Verificado" que dependem da placa.
- **Cenário:** o script declara que "os limites não são conferidos aqui". O veredito é a leitura de uma pessoa, e nenhum log fica guardado. Para refazer a avaliação, ou para saber em qual firmware ela foi feita, não há registro; alguns números estão em `firmware/CLAUDE.md`, sem o commit correspondente.
- **Evidência:** RE-03, RE-11 e RE-12 não têm resultado registrado em lugar nenhum.
- **Confiança:** Confirmado.
- **Como provar:** procurar no repositório o resultado de cada "Verificado" na placa, com o commit do firmware.

### MX-05 · Baixo · RE-01 "Verificado" sem energização

- **Local:** `ensaios_bancada.py:227-237`; `test_integracao.c:100-106`.
- **Requisito:** RE-01 ("após a energização ou reinicialização"; "nenhum MED_* antes").
- **Cenário:** o ensaio `inicializacao` usa só `!reiniciar`, e nenhum passo liga a placa do zero; também não confere a ausência de MED_* na placa. `test_128_quadros_em_100_ms` compara com um tempo que o mock calcula.
- **Evidência:** os 5 reinícios registrados em `firmware/CLAUDE.md` são por firmware.
- **Confiança:** Confirmado.
- **Como provar:** VT-11 com ciclo de energia e analisador lógico em GPIO22, ou o log do receptor.

### MX-06 · Baixo · RE-10 "Verificado" só com o mock, e o estouro é um indicador forçado

- **Local:** `RASTREABILIDADE.md:46`; `test_deteccao.c:208`; `mu_fonte_adc_real.c:120`.
- **Requisito:** RE-10.
- **Cenário:** "5,7 a 5,9 ms" foi medido com o mock (`firmware/CLAUDE.md:112-115`); não há registro com o ADC real, que para por outro caminho (`adc_continuous_stop`). `!estouro` só liga um indicador: `atrasados > 4` e o quadro inválido nunca foram provocados.
- **Evidência:** `firmware/CLAUDE.md` não traz T11 com o ADC real. A asserção de 5000 us no PC confere só que o mock somou `espera_us` (`mu_mock.c:61`).
- **Confiança:** Confirmado.
- **Como provar:** `falhas` na variante de ADC real, e um T_PROC atrasado de propósito por mais de 3,1 ms.

### MX-08 · Baixo · Tempos no PC que o próprio mock produz

- **Local:** `test_integracao.c:81-97,100-106`; `test_deteccao.c:152,208`.
- **Requisito:** RF-06(a), RD-04, RE-01, RE-10.
- **Cenário:** o laço roda exatamente 76.800 vezes e confere que contou 76.799 intervalos. O tempo vem de `mu_quadros_para_us`, então o intervalo só pode ser 781 ou 782 us, e `<= 1000` em `test_evento_completo` nunca falha. Nenhum desses testes pode reprovar a taxa nem a cadência.
- **Evidência:** a fonte é a mesma conta nos dois lados (`mu_mock.c:74`). Não é defeito do PC, que não mede tempo real, como os cabeçalhos dizem; o defeito é citá-los para critérios de tempo.
- **Confiança:** Confirmado.
- **Como provar:** não aplicável ao PC. A prova é a medição em VT-05 e VT-08.

### MX-09 · Baixo · Testes que citam o requisito sem verificar o critério

- **Requisito e local:**
  - **RF-04**, `test_cadeia.c:265-272`: `trocar_janela_sem_reaquecer` não troca N nem olha `janelaRms`.
  - **RF-01**, `test_integracao.c:109-117`: `fases_identificadas` só compara os códigos que o mock gerou.
  - **RF-06**, `test_cadeia.c:258`: compara `i_rap_ma` com `mu_proc_rms_ma`, a mesma conta nos dois lados.
  - **RF-13, RE-01, RE-03, RE-11**, `test_maquina.c:241,384,405,502`: usam `mu_maquina_publica_periodico`, que **nenhum código de produção chama**. Quem cobre de fato é `test_estados_que_nao_publicam_periodico`, por `mu_telemetria_periodica`.
  - **RF-11**, `test_protocolo.c:378`: confere só que "curto" não aparece em um pacote.
  - **RI-07**, `mu_teste_rede.c:156`: diz verificar "a sequência contínua", mas passa com `recebidos > 0`, mesmo com `saltos > 0`.
- **Cenário:** o teste continua verde enquanto o comportamento citado muda. Exemplo: remover o filtro de estado de `mu_telemetria_periodica` não reprova nenhuma asserção de `mu_maquina_publica_periodico`, porque o firmware não passa por ela.
- **Evidência:** `grep` confirma que esse nome só aparece em `mu_maquina.c`, `mu_maquina.h` e nos testes.
- **Confiança:** Confirmado.
- **Como provar:** ler cada asserção citada; para RI-07, derrubar pacotes no loopback e observar `ok`.

### MX-10 · Baixo · O script não atribui os testes mais fortes

- **Local:** `rastreabilidade.py:143-145`.
- **Requisito:** matriz.
- **Cenário:** quando o ID está no comentário de uma função auxiliar, o teste que a usa não é atribuído. RF-08 não lista `test_degraus_de_1_1_e_0_9_limiar`, e RD-02 não lista `test_resposta_em_frequencia_medida`. A matriz subestima esses itens, ao contrário dos demais achados desta seção.
- **Evidência:** as linhas de RF-08 e RD-02 em `RASTREABILIDADE.md`; os IDs estão nos comentários de `disparos` e `rms_maximo_em`.
- **Confiança:** Confirmado.
- **Como provar:** procurar esses nomes em `RASTREABILIDADE.md`.

## 4. Coerência

### CO-01 · Baixo · Comentários que não batem com o código

- **Requisito:** vários; o cenário é sempre levar o próximo leitor a uma conclusão errada.
- **Evidência e local:**
  - `mu_placa.h:4-7`: "T_TX não envia, só conta" e "T_CFG lê da serial"; hoje há UDP e TCP.
  - `mu_tarefas.c:305`: o log diz "(com o mock)" também com o ADC real, e a string está nas 4 imagens.
  - `mu_config.c:132-135`: afirma segurança que não existe (NP-05).
  - `mu_maquina.c:228-230`: afirma que o pedido "fica valendo"; não é o que acontece (NP-03).
  - `mu_canal.c:10`, `mu_rms.c:35`: `|d| <= 65535` (NP-10).
  - `mu_proc.h:69`: "em ERRO a aquisição não continua"; com o ADC real, DMA e ISR seguem ativos e T_PROC só descarta (sem dano medido).
  - `mu_servico.c:455`, `mu_servico.h:92`: "até 19,6 ms"; `firmware/CLAUDE.md` registra 19,7 e 22,3 ms.
  - `RASTREABILIDADE.md:74`: "6,6 ms"; `firmware/CLAUDE.md` registra 6,3 ms.
- **Confiança:** Confirmado.
- **Como provar:** comparar cada comentário com o trecho citado.

### CO-02 · Baixo · Constantes e textos duplicados que podem divergir

- **Local:**
  - `ATRASO_MAX_QUADROS`: `mu_fonte_adc_real.c:45`, `mu_fonte_adc_mock.c:23`.
  - Nomes de causa: `mu_tarefas.c:215` (`nome_causa`) e `mu_pacote.c:160` (`nome_causa_erro`).
  - 1472: `MU_PACOTE_MAX` e `MU_PACOTE_MOCK_MAX` (`mu_mock.h:20`).
  - 781: `mu_pacote.c:246` e `PERIODO_QUADRO_US`, em `mu_fonte_adc_mock.c:24`.
- **Requisito:** RE-10, RE-11, RI-05.
- **Cenário:** alterar o limite de atraso em uma fonte faz a bancada com mock deixar de representar o ADC real sem que nada acuse. Uma causa nova sai no pacote e aparece como `-` no log. Se `MU_PACOTE_MAX` crescer, `memcpy` em `mu_mock.c:150` passa do fim de `ultimo`.
- **Evidência:** as definições citadas são independentes, sem `_Static_assert` entre elas.
- **Confiança:** Confirmado.
- **Como provar:** alterar uma das cópias e compilar: nenhum erro nem teste acusa.

### CO-03 · Baixo · Dois pontos em que o texto do TR-01 e o código divergem

- **Local:** `mu_maquina.c:129`; `mu_fonte_adc_real.c:110` e `mu_fonte_adc_mock.c:72`.
- **Requisito:** RF-07 e a Tabela de tarefas (RE-10). Pela regra do `CLAUDE.md`, aponto sem editar.
- **Cenário e evidência:**
  1. RF-07 manda inicializar `I_ref` "ao entrar em NORMAL", mas T08 não faz isso (`mu_maquina.c:129`; a Tabela de transições também não pede, e `test_maquina.c:283` confirma a escolha). O código segue a Tabela; o texto de RF-07 precisa ressalvar T08, ou a Tabela precisa mudar.
  2. A Tabela de tarefas diz que ISR_TICK verifica a ausência de quadro por mais de 5 ms. O firmware faz isso no tempo limite de `ulTaskNotifyTake`, em T_PROC, e RE-10 continua atendido.
- **Confiança:** Confirmado.
- **Como provar:** comparar as três fontes citadas.

## 5. Coesão

`mu_nucleo` não tem dependência do IDF: nenhum `#include` de `esp_`, `freertos`, `driver`, `soc`, `hal`, `nvs` ou `lwip`, e nenhum `double`, `float`, `printf` ou `malloc`.

### CS-01 · Baixo · Comandos `!` também são aceitos pelo TCP

- **Local:** `mu_controle.c:59-60`; `Kconfig:4,6-7`.
- **Requisito:** RR-02; PR-10 (sem autenticação).
- **Cenário:** o desvio está em `atender_bytes`, comum aos dois canais. Com a opção ligada, que é o padrão, qualquer máquina na rede envia `!apagar_nvs`, `!travar` ou `!reiniciar`. A ajuda do Kconfig fala só da serial USB.
- **Evidência:** `atender_bytes` é chamada por `atender_tcp` (`mu_controle.c:166`) e pela USB (`:214`), com o mesmo desvio.
- **Confiança:** Confirmado por leitura.
- **Como provar:** `printf '!reiniciar\n' | nc <ip> 5000` no firmware de bancada.

### CS-02 · Baixo · Sem perfil de firmware final; rede falsa não depende da opção de bancada

- **Local:** `mu_rede.c:13-25,119-122`; `sdkconfig.defaults:17`; `Kconfig:4`.
- **Requisito:** RR-02, RI-06.
- **Cenário:** ADC real e bancada desligada exigem compor os arquivos à mão: não há `sdkconfig` versionado para o firmware final. Sem `wifi_local.h`, a compilação passa com credenciais falsas e força `rede sim` (só um aviso no log). O console secundário na USB continua ligado, embora a ajuda do Kconfig cite RR-02.
- **Evidência:** na imagem ADC real sem bancada, `strings` mostra `mu-sem-rede`, `192.168.250.2` e `127.0.0.1`, e `sdkconfig` tem `CONFIG_ESP_CONSOLE_SECONDARY_USB_SERIAL_JTAG=y`.
- **Confiança:** Confirmado.
- **Como provar:** compilar essa variante sem `wifi_local.h`: o resultado é uma imagem "final" sem erro de compilação.

### CS-03 · Baixo · Código morto

- **Local e evidência:**
  - `mu_maquina.c:180`, `mu_maquina_publica_periodico`: nenhum chamador em produção; só os testes (MX-09).
  - `mu_maquina.c:13,200,223`, `ultima_transicao`: escrita por T_PROC e T_CFG, lida só em testes.
  - `mu_teste_rede.c:80-81`: `versao` sem uso.
  - `mu_tarefas.c:63-67,188-193,369-372`, e `mu_fonte_adc_*.c`: desvios de `!pacote`, `!tarefas`, `!sem_adc` e `!estouro` continuam no caminho sem a bancada, inalcançáveis.
- **Requisito:** RR-02, no último caso.
- **Cenário:** sem falha direta; testes de RE-01, RE-03 e RE-11 validam função que a produção não usa, e os desvios seguem no caminho crítico (`mu_fonte_adc_real.c:102,120`).
- **Confiança:** Confirmado.
- **Como provar:** remover esses trechos: a imagem final não muda de comportamento.

### CS-04 · Baixo · Decisão de RE-10 duplicada nas duas fontes de ADC

- **Local:** `mu_fonte_adc_real.c:97-134`; `mu_fonte_adc_mock.c:64-101`.
- **Requisito:** RE-10.
- **Cenário:** a decisão entre pausa, sem quadro, estouro e quadro válido está em duas cópias em `mu_placa`, sem cobertura no PC, e lê o global `mu_sistema`, embora a porta receba `ctx`. Uma alteração em uma cópia não chega à outra, e a medição de RE-10 foi feita só no mock (MX-06).
- **Evidência:** as duas funções `ler_quadro` têm a mesma sequência de testes, e `rodar_qualidade.sh` não compila `mu_placa`.
- **Confiança:** Confirmado.
- **Como provar:** comparar os dois trechos. Levar a decisão para `mu_nucleo` permitiria testá-la no PC.

## Examinado sem achados

**`mu_placa`**
- Anel da ISR: `SLOTS` maior que `ATRASO_MAX_QUADROS`; a leitura e o índice de escrita não colidem dentro do atraso tolerado; o descarte zera notificação e índice dentro da seção crítica.
- Timestamp de 64 bits entre ISR e tarefa: leitura dupla correta. A ISR só usa o que está em IRAM ou DRAM.
- Regra do ponteiro de configuração da etapa 8: T_PER, T_TX e T_PROC não bloqueiam entre `mu_config_ativa` e o uso.
- Estatísticas: cópia em seção crítica em T_LED; os escritores têm prioridade maior, em núcleo único.
- Inversão de prioridade: T_PROC não toma mutex nem faz log; `xRingbufferSend` usa tempo 0. Fora da bancada, T_PROC não bloqueia além da espera do quadro.
- Fila de registros de `mu_servico`: um escritor e um leitor, com a contagem de perdas certa.
- Falhas na iniciação: sem ADC, temporizador, LED ou Wi-Fi, a MU não aborta. Por isso não relato os retornos ignorados de `xTaskCreate` (`mu_tarefas.c:418-422`): sem cenário concreto, com 240 kB de heap livres.
- Configurações de RR-08: tick de 1 kHz, sem gerenciamento de energia, ISR em IRAM, prioridades 24/20/19/17/5 e watchdog de 1 s, nas 4 variantes.
- Pinos no firmware (GPIO0, 1, 2, 7, 8, 21, 22 e 23) conferem com o TR-01 e `docs/CONTEXTO_PROJETO.md`. Atualização de 26/11/2026: o degrau passou do GPIO23 para o GPIO3 (placa só THT, DEC-50).

**`mu_nucleo` e `mu_protocolo`**
- FIR: coeficientes simétricos com soma 32.768, pares da simetria, deslocamento Q15→Q4, histórico.
- Offset, eq. (c3): atualiza antes de subtrair; τ = 4096 / 3840 = 1,067 s, acima de 1 s.
- Ponto fixo dentro da faixa elétrica: `mu_rms_ma`, `mu_corrente_ma`, `mu_rms_remover_ruido`, `limiar`, `mu_detector_alpha_q32` e referência em Q32 não estouram.
- Máquina T01 a T12 contra a Tabela de transições, incluindo a condição de T08 e o FIM_EVENTO atrasado, exceto o que está nos achados.
- Serializador: nenhuma escrita fora do buffer; maior pacote abaixo de 1472 bytes.
- Validação de entrada: `mu_linha_receber`, `inteiro_32_bits`, `id_valido`, `ler_destino`; nada escreve fora do buffer. `CJSON_NESTING_LIMIT` = 8 de fato chega ao cJSON nas 4 variantes (Kconfig e `CMakeLists.txt` do componente).
- `mu_nvs`: CRC cobre os mesmos bytes gravados e lidos, inclusive o preenchimento da estrutura.

**Decisões respeitadas, sem reabrir:** limite 0/4095 de RA-06, limite de 60 ms de RE-05, resposta antes da gravação (só o defeito de PL-04) e as interpretações das etapas 4 e 5.

**Bancada:** com a opção desligada, `nm` confirma a ausência de `mu_bancada_comando`, `mu_teste_*`, `mu_nvs_corromper`, `mu_nvs_apagar`, `mu_rede_forcar`, `mu_fonte_adc_parar`, `mu_fonte_adc_forcar_estouro` e do driver USB. Com o ADC real, `mu_mock` não entra na imagem.

## O que não consegui verificar

- **Tudo em tempo real.** Nada rodou na placa, por instrução. As chances calculadas supõem fase uniforme e não foram medidas. Nenhuma preempção forçada mede a frequência real.
- **Rede real.** Reconexão, o evento `IP_EVENT_STA_GOT_IP` com IP fixo e PL-01 precisam do roteador.
- **Biblioteca C do alvo.** O firmware usa picolibc, e os testes usam glibc. `lround` com `long` de 32 bits no RV32, `sscanf` em `ler_destino` e `%lld` não foram executados no alvo, e os ensaios nunca enviam `destinos`. Valores fora da faixa devem continuar recusados se `lround` saturar; não confirmei.
- **Pilhas.** Não há registro de `usStackHighWaterMark` de T_TX (2560) e T_PER (3072) com o rádio transmitindo.
- **WCET com o rádio transmitindo:** efeito real de PL-07 e margem de `atrasados > 4` (3,1 ms) contra falso ADC_ESTOURO.
- **Estouro real do DMA.** Sem `on_pool_ovf` registrado e sem provocação; `atrasados > 4` é um indicador indireto.
- **USB sem host.** Todos os ensaios têm a USB conectada; não sei o custo do console secundário sem ela (alimentação pela Mini560).
- **Hardware:** saturação real, grampeamento e esquemático. Conferi os pinos contra o TR-01 e o contexto, não contra `hardware/modulo1/`.
- **Seções 5 e 7 do TR-01:** não refiz a RTA nem o pior caso; só usei os números.

## Apêndice A: como refazer as reproduções

Os programas ficaram fora do repositório, pois o pedido era não alterar nada além deste arquivo. Eles compilam `mu_nucleo`, `mu_mock`, `mu_servico` e o cJSON com `gcc`, com os mesmos `-I` de `test/rodar_qualidade.sh`, e um `iniciar` igual ao de `test_protocolo.c`. Todas as preempções são forçadas sem editar o código:

```c
/* NP-05: compilar mu_config.c com -include gancho.h. O gancho chama mu_config_adquirir antes de ler `pendente`. */
#undef atomic_load
#define atomic_load(p) (gancho_antes_de_ler((const volatile void *)(p)), atomic_load_explicit((p), memory_order_seq_cst))
```

| Reprodução | Achado | Técnica |
|---|---|---|
| R1 | NP-05 | Gancho acima |
| R2 | NP-03 | `-Wl,--wrap=mu_detector_alpha_q32`: o invólucro processa o quadro de T07 |
| R2b | NP-04 | Sem gancho: ACK, 1 quadro, manutenção |
| R3 | NP-06 | Sem gancho: T08, depois `mu_telemetria_periodica` |
| R4 e R5 | NP-02, NP-01 | Sem gancho; R5 simula 3 reinícios com `mu_config_carregar` |
| R6 | NP-07 | `-Wl,--wrap=mu_pacote_periodica` |
| R7 | NP-10 | `mu_canal` com tabela de 4068 mV em 4095; degrau de 0 a 4095 |
| R8 | NP-09 | Sem gancho: uma CFG_ESCRITA por valor |
| R9, R9c | NP-08 | `mu_proc.c` com `-include` redefinindo `atomic_store`; R9c varre 43 fases |

| Mutação | Alteração | Resultado |
|---|---|---|
| M1 | `mu_servico_manutencao` sem `mu_proc_pausar` | 120 testes, 0 falhas |
| M2 | `mu_config_adquirir` entre as fases do quadro | 120 testes, 0 falhas |
| M4 | T10 também guarda `habilitado = falso` | 1 falha (`test_desabilitar_em_evento`): esse teste funciona |
| M5 | Leituras de `mu_config_publicar` invertidas | 120 testes, 0 falhas, e R1 deixa de reproduzir |
