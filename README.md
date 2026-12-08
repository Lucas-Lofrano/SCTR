# SCTR – Módulo 1: Merging Unit de corrente trifásica

Guia de integração para quem recebe os dados do Módulo 1 ou o comanda pela rede (Módulos 2, 3 e 6). Este documento diz
**o que chega na rede, em que formato, com que frequência**, e como mandar comandos e configuração. O formato é o do
Apêndice "Formato dos pacotes" do TR-01 ([latex/main.pdf](latex/main.pdf)), que prevalece em caso de divergência; o
contrato da USB está em [docs/interface_serial.md](docs/interface_serial.md).

Os exemplos de pacote deste documento foram gerados pelo próprio serializador do firmware
([mu_pacote.c](firmware/modulo1/components/mu_nucleo/mu_pacote.c)): são os bytes que a MU produz.

## Sumário

1. [Visão geral do caminho](#1-visão-geral-do-caminho)
2. [O que precisa ser configurado](#2-o-que-precisa-ser-configurado)
3. [Telemetria (UDP)](#3-telemetria-udp)
4. [Comandos e configuração (TCP)](#4-comandos-e-configuração-tcp)
5. [Tempos e vazão](#5-tempos-e-vazão)
6. [Casos especiais que o receptor precisa tratar](#6-casos-especiais-que-o-receptor-precisa-tratar)
7. [Como testar a integração](#7-como-testar-a-integração)
8. [Exemplos de código](#8-exemplos-de-código)

---

## 1. Visão geral do caminho

A MU (ESP32-C6 na WeAct) **não tem IP nem placa de rede**. Ela fala só pela USB com um notebook, onde roda a ponte
([ponte.py](firmware/modulo1/ferramentas/ponte.py)). É a ponte que aparece na rede.

```text
                         USB-C (serial CDC)                         Ethernet
 ┌──────────────┐  uma mensagem JSON por linha  ┌──────────────────┐         ┌──────────────┐     ┌─────────────┐
 │  MU (WeAct   │ ────────────────────────────▶ │ notebook-ponte   │ ──────▶ │ switch de 6  │ ──▶ │ PC Módulo 2 │ UDP 5001
 │  ESP32-C6)   │ ◀──────────────────────────── │ ponte.py         │ ◀────── │ portas, sem  │ ──▶ │ PC Módulo 3 │
 └──────────────┘                               │ IPv4 fixo        │         │ DHCP         │ ──▶ │ PC Módulo 6 │
                                                └──────────────────┘         └──────────────┘     └─────────────┘
```

| Sentido | Transporte | Quem abre | Endereço |
|---|---|---|---|
| Telemetria (`MED_PERIODICA`, `MED_EVENTO`) | **UDP**, um objeto JSON por datagrama | a ponte envia | para cada `IP:porta` da lista `destinos` do [ponte.json](firmware/modulo1/ferramentas/ponte.json) (padrão: porta **5001**) |
| Comandos e configuração (`CMD`, `CFG_ESCRITA`) e as respostas | **TCP**, um objeto JSON por linha | o seu PC conecta | **IP do notebook-ponte, porta 5000** |
| Comandos de bancada (`!…`) | TCP | só o próprio notebook | 127.0.0.1:5002 (não acessível pelo switch) |

Para os outros módulos, a ponte é transparente: ela repassa a linha da MU sem interpretar o JSON da telemetria e
devolve cada resposta à conexão que fez o pedido.

---

## 2. O que precisa ser configurado

### 2.1 Firmware da MU: nada

**Não é preciso mudar nada no código do firmware para integrar.** A MU não tem IP, porta nem lista de destinos (tudo
isso saiu do firmware em 03/12/2026, DEC-51 e DEC-52). O único identificador dela, `idMU` (padrão `"MU-01"`), muda pela
rede com uma `CFG_ESCRITA` (§4.4), sem recompilar.

Um ponto opcional: o firmware gravado hoje tem os comandos de bancada ligados (`CONFIG_MU_BANCADA_SERIAL=y` em
[sdkconfig](firmware/modulo1/sdkconfig)). Isso **não afeta** os outros módulos: esses comandos só entram pela porta
local 5002 do notebook, e a ponte descarta qualquer linha `!` que chegue pelo TCP 5000. Desligá-los é só para a versão
final, se o professor pedir.

### 2.2 Ponte: a lista de destinos em `ponte.json`

O arquivo do repositório é o da integração de 07/12/2026 (hotspot `Halo`, broadcast em 10.89.5.255 nas portas 5000,
5004 e 8080, as três dizimadas 1 a cada 32); o `ponte_bancada.json`, ao lado dele, aponta para o próprio notebook (`127.0.0.1:5001`) e serve para
ensaio local. **Para integrar noutra rede, troque `destinos` pelos IPs dos PCs que vão receber a telemetria**, o
Módulo 2 primeiro:

```json
{"serial": "/dev/ttyACM0", "destinos": ["192.168.10.2:5001"], "porta_tcp": 5000, "porta_bancada": 5002}
```

| Chave | O que é | Observação |
|---|---|---|
| `serial` | Porta da MU no notebook | `/dev/ttyACM0` na WeAct |
| `destinos` | Lista de `"IP:porta"` que recebem a telemetria por UDP | **Só IP numérico** (a ponte recusa nome, para não consultar DNS a cada pacote). Pelo menos um. Cada destino recebe uma cópia de cada pacote. Pode ser o broadcast da sub-rede (ex.: `10.89.5.255:5000`), nunca `255.255.255.255`. |
| `porta_tcp` | Porta TCP onde a ponte aceita `CMD` e `CFG_ESCRITA` | 5000 (RI-08); escuta em todas as interfaces |
| `porta_bancada` | Porta dos comandos `!` | 5002, só em 127.0.0.1 |
| `hotspot` | `null`, ou `{"ssid": ..., "senha": ...}` para a ponte pôr o notebook no hotspot Wi-Fi ao subir | IPs por DHCP do hotspot; ver [ferramentas/README.md](firmware/modulo1/ferramentas/README.md), §1.1 |
| `campos_modulo2` | `null`, ou `{"id": 1}` para a ponte acrescentar `id`, `ts` (µs) e `current` (maior fase) em cada pacote | Só para teste com o Módulo 2; ver [ferramentas/README.md](firmware/modulo1/ferramentas/README.md), §1.2 |
| `dizimar_evento` | Opcional: `{"IP:porta": N}`; esse destino recebe o 1º `MED_EVENTO` de cada evento e depois 1 a cada N (todas as `MED_PERIODICA`) | Para um enlace lento (hotspot do celular). No 1º destino (Módulo 2), a ponte sobe com um aviso: a proteção passa a ver um ponto a cada N × 0,78 ms. Os buracos na `sequencia` desse destino são os dizimados, não perda. Ver [ferramentas/README.md](firmware/modulo1/ferramentas/README.md), §1.3 |

Cada módulo pode escolher a própria porta UDP: basta pô-la no destino dele (por exemplo `"192.168.10.6:6000"`).
Depois de editar, reinicie a ponte (`python3 ponte.py`, na pasta [firmware/modulo1/ferramentas](firmware/modulo1/ferramentas)).

### 2.3 Rede: IPv4 fixo em todos os PCs (no sistema, não no código)

O switch não tem DHCP nem roteador. Cada PC, inclusive o notebook-ponte, recebe um IPv4 fixo na mesma sub-rede, sem
gateway. Os endereços abaixo são os usados no ensaio pelo switch de 03/12/2026; o PA-06 do TR-01 pede que os valores
definitivos sejam registrados quando o switch for montado.

| PC | IPv4 | Máscara |
|---|---|---|
| Notebook-ponte (Módulo 1) | 192.168.10.1 | 255.255.255.0 (`/24`) |
| Módulo 2 | 192.168.10.2 | 255.255.255.0 |
| Módulos 3 e 6 | 192.168.10.3 e 192.168.10.6 (sugestão) | 255.255.255.0 |

A sub-rede não pode ser a mesma do Wi-Fi do PC. No Linux com NetworkManager (troque `INTERFACE` pelo nome da placa com
fio, de `nmcli device`, e o endereço pelo do PC):

```bash
nmcli connection add type ethernet ifname INTERFACE con-name sctr-switch ipv4.method manual ipv4.addresses 192.168.10.2/24 ipv4.never-default yes ipv6.method disabled
```

```bash
nmcli connection up sctr-switch
```

No Windows: Configurações de rede → adaptador Ethernet → IPv4 manual, com o IP e a máscara da tabela, sem gateway.

### 2.4 Firewall

| PC | Precisa aceitar |
|---|---|
| Notebook-ponte | TCP 5000 (entrada). No Fedora: `sudo firewall-cmd --add-port=5000/tcp` |
| Cada receptor de telemetria | UDP na porta do seu destino (5001 por padrão) |

No ensaio de 03/12/2026, o PC Windows do Módulo 2 precisou de uma regra de entrada para UDP 5001 restrita a
192.168.10.0/24. Confira a conectividade com `ping` entre os PCs antes de tudo.

---

## 3. Telemetria (UDP)

### 3.1 Como o datagrama chega

- **Origem:** IP do notebook-ponte. A porta de origem é efêmera (escolhida pelo sistema, uma por destino): **não filtre
  pela porta de origem**.
- **Destino:** cada `IP:porta` de `destinos`. Todos recebem os mesmos bytes.
- **Conteúdo:** **exatamente um objeto JSON por datagrama**, em ASCII (subconjunto do UTF-8), **sem `\n` no fim**, sem
  cabeçalho, sem compressão. Basta `json.loads(datagrama)`.
- **Tamanho:** de cerca de 300 B (`MED_PERIODICA`) a no máximo 663 B (`MED_EVENTO`), sempre abaixo dos 1472 B de RI-11:
  não há fragmentação IP. Um buffer de leitura de 2048 B basta.
- **Entrega:** UDP, sem confirmação nem retransmissão. As perdas são detectadas pelo campo `sequencia` (§3.5).
- A ponte só repassa linhas completas (começam por `{`, terminam em `}` e têm `"tipo":"MED_` nos primeiros 40 bytes);
  log, respostas e linhas cortadas nunca vão para o UDP.

### 3.2 Quando cada tipo sai

| Estado da MU | O que sai no UDP | Frequência |
|---|---|---|
| `INICIALIZACAO` (até ~0,43 s depois do boot) | nada | – |
| `DESABILITADO` (`habilitado` = falso) | **nada** | – |
| `NORMAL` | `MED_PERIODICA` | 1 a cada `tNormalMs` (padrão 50 ms → 20 pacotes/s; faixa 1 a 90 ms) |
| `EVENTO` (detector disparou) | `MED_EVENTO` (substitui a periódica) | 1 a cada quadro de 781,25 µs → **1280 pacotes/s** |
| `ERRO` (falha de aquisição ou configuração inválida na NVS) | `MED_PERIODICA` com `"estado":"ERRO"` e RMS `null` | 1 a cada `tNormalMs` |

A amostragem é de 3840 amostras/s por fase (f_s), em quadros de 3 amostras: 3 / 3840 s = 781,25 µs por quadro, daí os
1280 `MED_EVENTO`/s. Com f₀ = 60 Hz, as janelas de RMS de 32, 64 e 128 amostras cobrem 0,5, 1 e 2 ciclos.

### 3.3 `MED_PERIODICA`

Exemplo (303 B), em `NORMAL`:

```json
{"versao":1,"tipo":"MED_PERIODICA","idMU":"MU-01","sequencia":1042,"timestampMonotonicUs":123456789,"estado":"NORMAL","janelaRms":64,"rmsA":2.310,"rmsB":2.280,"rmsC":2.350,"iref":{"A":2.305,"B":2.279,"C":2.351},"saturado":[],"versaoConfig":8,"pacotesDescartados":0,"causaErro":null,"causaReinicio":null}
```

Em `ERRO`, nada é apresentado como medição (RE-11):

```json
{"versao":1,"tipo":"MED_PERIODICA","idMU":"MU-01","sequencia":1043,"timestampMonotonicUs":123456789,"estado":"ERRO","janelaRms":64,"rmsA":null,"rmsB":null,"rmsC":null,"iref":{"A":null,"B":null,"C":null},"saturado":[],"versaoConfig":8,"pacotesDescartados":0,"causaErro":"ADC_SEM_QUADRO","causaReinicio":null}
```

| Campo | Tipo | Significado |
|---|---|---|
| `versao` | inteiro | Versão do formato: sempre `1` |
| `tipo` | texto | `"MED_PERIODICA"` |
| `idMU` | texto | Identificador da MU (padrão `"MU-01"`) |
| `sequencia` | inteiro 32 bits sem sinal | Contador **comum aos dois tipos MED_**, +1 a cada pacote gerado (inclusive os descartados na origem). Volta a 0 quando a MU reinicia |
| `timestampMonotonicUs` | inteiro 64 bits | Instante do último quadro usado, em µs, no relógio monotônico da MU (desde o boot; **não é hora do dia**) |
| `estado` | texto | `"NORMAL"` ou `"ERRO"` |
| `janelaRms` | inteiro | N usado no RMS: 32, 64 ou 128 amostras |
| `rmsA`, `rmsB`, `rmsC` | número ou `null` | RMS da janela de N amostras, por fase, em **ampères com 3 casas**; `null` em `ERRO` |
| `iref` | objeto `{"A","B","C"}` | Corrente de referência do detector por fase (média móvel exponencial), em A; valores `null` em `ERRO` |
| `saturado` | lista de `"A"`, `"B"`, `"C"` | Fases com alguma amostra no limite do ADC na janela; `[]` se nenhuma (sempre `[]` em `ERRO`) |
| `versaoConfig` | inteiro | Versão da configuração em uso (§4.4) |
| `pacotesDescartados` | inteiro | Total de pacotes que a MU gerou e não conseguiu escrever na USB, desde o boot (§3.5) |
| `causaErro` | texto ou `null` | Em `ERRO`: `"AUTODIAGNOSTICO_ADC"`, `"CFG_INVALIDA"`, `"ADC_SEM_QUADRO"` ou `"ADC_ESTOURO"`; senão `null` |
| `causaReinicio` | texto ou `null` | **Só no primeiro pacote depois do boot**: `"ENERGIA"`, `"SOFTWARE"`, `"WATCHDOG"`, `"BROWNOUT"` ou `"OUTRO"`; depois, `null` |

### 3.4 `MED_EVENTO`

Exemplo (540 B, o tamanho típico):

```json
{"versao":1,"tipo":"MED_EVENTO","idMU":"MU-01","sequencia":1044,"timestampMonotonicUs":123457570,"estado":"EVENTO","fasesDisparadas":["A"],"fasesAtivas":["A"],"rmsRapido":{"A":5.870,"B":2.290,"C":2.340},"janelaRms":64,"rmsJanela":{"A":4.120,"B":2.285,"C":2.348},"iref":{"A":2.305,"B":2.279,"C":2.351},"limiar":{"A":0.576,"B":0.570,"C":0.588},"periodoNominalUs":781,"indicePrimeiraAmostra":31203,"amostras":{"A":[7.912,8.105,8.214],"B":[-3.101,-3.012,-2.915],"C":[-0.402,-0.611,-0.815]},"saturado":[],"versaoConfig":8,"pacotesDescartados":0}
```

| Campo | Tipo | Significado |
|---|---|---|
| `versao`, `tipo`, `idMU`, `sequencia`, `timestampMonotonicUs` | – | Como na `MED_PERIODICA`; `tipo` = `"MED_EVENTO"` |
| `estado` | texto | Sempre `"EVENTO"` |
| `fasesDisparadas` | lista | Fases que dispararam **desde o início do evento** (acumulativo) |
| `fasesAtivas` | lista | Fases acima do limiar **neste quadro** (instantâneo) |
| `rmsRapido` | objeto | RMS de 32 amostras por fase, em A |
| `janelaRms`, `rmsJanela` | inteiro, objeto | N e RMS de N amostras por fase, em A |
| `iref` | objeto | Corrente de referência **congelada** no disparo, por fase, em A |
| `limiar` | objeto | Limiar L_p aplicado por fase, em A (motivo do disparo) |
| `periodoNominalUs` | inteiro | Sempre `781` (período do quadro, 781,25 µs) |
| `indicePrimeiraAmostra` | inteiro 32 bits | Índice da primeira amostra deste pacote no contador de amostras da MU (3840 por segundo). Pacotes consecutivos avançam **+3** |
| `amostras` | objeto `{"A":[3],"B":[3],"C":[3]}` | As 3 amostras instantâneas do quadro, por fase, em A, com sinal, em ordem de tempo |
| `saturado`, `versaoConfig`, `pacotesDescartados` | – | Como na `MED_PERIODICA` |

O evento termina sozinho quando todas as fases ficam abaixo da histerese por `tClearMs` (padrão 100 ms), ou pelo
comando `FIM_EVENTO`; a MU volta a mandar `MED_PERIODICA`.

**Tamanho máximo:** 663 B, só com corrente acima de 100 A e ganho de calibração perto de 2 (PR-13). A vazão no pior
caso, por destino, é 1280 × 663 = 848.640 B/s de carga útil; com os 42 B de cabeçalho Ethernet + IP + UDP,
1280 × 705 × 8 = 7,2 Mbit/s. No caso típico, 1280 × (540 + 42) × 8 = 6,0 Mbit/s. Os dois cabem num enlace de
100 Mbit/s.

### 3.5 Detectar perda, descarte e reinício

| Situação | Como aparece | O que fazer |
|---|---|---|
| Pacote perdido na rede ou na ponte | `sequencia` salta mais que 1, e `pacotesDescartados` não aumentou na mesma medida | Contar como perda (RA-03 só pede registro) |
| Pacote descartado na própria MU (USB sem leitor ou recusa do driver, cerca de 1 em 96.000 linhas) | `sequencia` salta, e `pacotesDescartados` aumenta do mesmo tanto | Perda explicada na origem |
| MU reiniciou | `timestampMonotonicUs` volta (o 1º pacote sai a ~0,43 s do boot), `sequencia` recomeça perto de 0 e `causaReinicio` vem preenchido | Zerar o estado do receptor. Não usar só a sequência: o [receptor_telemetria.py](firmware/modulo1/ferramentas/receptor_telemetria.py) considera reinício o relógio voltando mais de 100 ms |
| Lacuna de amostras num evento | `indicePrimeiraAmostra` ≠ anterior + 3 entre dois `MED_EVENTO` seguidos | Houve pacote perdido no meio do evento |

`timestampMonotonicUs` serve para medir intervalos entre pacotes da MU. Ele não está sincronizado com o relógio de
nenhum PC.

---

## 4. Comandos e configuração (TCP)

### 4.1 Conexão

- Conecte em **TCP, IP do notebook-ponte, porta 5000**.
- **No máximo 2 conexões ao mesmo tempo** (RI-08). A terceira é aceita e fechada na hora. Prefira uma conexão
  persistente por módulo.
- A ponte liga keepalive TCP na conexão: 60 s sem tráfego, 3 sondas a cada 10 s. Uma conexão morta libera a vaga em até
  90 s.
- **Leia as respostas.** A ponte não espera um cliente lento: se o buffer de envio da conexão encher, ela derruba a
  conexão.

### 4.2 Enquadramento

- Uma mensagem por linha, terminada em `\n` (`\r\n` também é aceito).
- **A linha precisa começar exatamente por `{`.** Espaço, BOM ou qualquer outro caractere antes faz a ponte descartar a
  linha, sem resposta.
- No máximo **1024 bytes contando o `\n`**. Uma linha maior é cortada pela ponte, e a MU responde NACK
  `FORMATO_INVALIDO` com `idRequisicao` `null`.
- Ritmo: no máximo **uma mensagem a cada 10 ms**, somando os clientes (PR-07). Acima disso a MU continua respondendo,
  mas com atraso (DEC-46).
- Linhas começadas por `!` (comandos de bancada) são descartadas nessa porta.

### 4.3 Respostas, `idRequisicao` e reenvio

- Toda mensagem aceita pela ponte recebe uma resposta na mesma conexão: `CMD_RESPOSTA` para `CMD` (e para linha
  malformada), `CFG_RESPOSTA` para `CFG_ESCRITA`.
- `idRequisicao` é escolhido pelo cliente (**inteiro de 0 a 4.294.967.295**) e volta igual na resposta. É por ele que a
  ponte acha a conexão de destino. Use valores diferentes para pedidos em andamento ao mesmo tempo.
- Prazo na MU: **10 ms** da recepção ao envio da resposta, ou **35 ms** se a mensagem chegar durante uma gravação na
  NVS (RP-04, DEC-44). Ida e volta medida no notebook, pela ponte: 0,82 a 1,80 ms.
- **Sem resposta em 1 s, reenvie a mesma linha.** A ponte esquece o pedido depois de 1 s, e uma linha enviada com a MU
  desconectada é descartada sem resposta. Reenviar é seguro: a mesma `versaoConfig` recebe ACK sem reaplicar (RP-05).
- Formato da resposta (campos sempre nesta ordem):

```json
{"versao":1,"tipo":"CMD_RESPOSTA","idMU":"MU-01","idRequisicao":77,"resultado":"ACK","causa":null,"estado":"NORMAL","timestampMonotonicUs":123460002}
{"versao":1,"tipo":"CFG_RESPOSTA","idMU":"MU-01","idRequisicao":12,"resultado":"ACK","causa":null,"versaoConfigAplicada":9,"persistida":false,"estado":"NORMAL","timestampMonotonicUs":123470310}
```

| Campo | Significado |
|---|---|
| `resultado` | `"ACK"` ou `"NACK"` |
| `causa` | `null` no ACK; no NACK, uma das causas da §4.6 |
| `estado` | Estado da MU **na hora do envio da resposta** (por exemplo, o ACK de `FIM_EVENTO` sai com `"EVENTO"`, porque a transição vale no quadro seguinte) |
| `versaoConfigAplicada` | Só em `CFG_RESPOSTA`: versão em uso depois do pedido (também no NACK) |
| `persistida` | Só em `CFG_RESPOSTA`: `true` se essa versão já está gravada na NVS (§4.4) |
| `timestampMonotonicUs` | Instante do envio, no relógio da MU |

Campos obrigatórios em toda mensagem: `"versao":1`, `"tipo"`, `"idMU"` (igual ao da MU) e `"idRequisicao"`. Faltou
algum ou veio com tipo errado: NACK `FORMATO_INVALIDO`. Campos desconhecidos são ignorados.

### 4.4 `CFG_ESCRITA`

```json
{"versao":1,"tipo":"CFG_ESCRITA","idMU":"MU-01","idRequisicao":12,"versaoConfig":9,"parametros":{"nPeriodico":128,"tNormalMs":50,"deltaIRel":0.25,"calibracao":{"A":{"ganho":1.020,"offsetRms":0.000}}}}
```

`parametros` leva **qualquer subconjunto** dos parâmetros abaixo. A MU junta os valores enviados à configuração atual e
valida o resultado inteiro: se algo estiver fora da faixa, responde NACK e **não muda nada** (RP-02). A configuração
aceita vale de uma vez, na fronteira do próximo quadro (RP-03).

| Parâmetro | Tipo | Faixa válida | Inicial |
|---|---|---|---|
| `habilitado` | booleano | `true` / `false` | `true` |
| `idMU` | texto | 1 a 16 caracteres ASCII visíveis, sem `"` nem `\` | `"MU-01"` |
| `tNormalMs` | inteiro | 1 a 90 | 50 |
| `tEventoMs` | inteiro | só 1 | 1 |
| `nPeriodico` | inteiro | 32, 64 ou 128 | 64 |
| `deltaIAbs` | número (A) | 0 < x ≤ 10 | 0,5 |
| `deltaIRel` | número | 0 ≤ x ≤ 10 | 0,5 |
| `iMin` | número (A) | 0 < x ≤ 10 | 1,0 |
| `hAbs` | número (A) | 0 ≤ x < `deltaIAbs` | 0,25 |
| `hRel` | número | 0 ≤ x < `deltaIRel` (ou 0) | 0,25 |
| `tClearMs` | inteiro | 1 a 10.000 | 100 |
| `tauRefMs` | inteiro | 10 a 60.000 | 1000 |
| `calibracao.<A\|B\|C>.ganho` | número | 0,5 a 2,0 | 1,0 |
| `calibracao.<A\|B\|C>.offsetRms` | número (A) | 0 a 0,5 | 0,0 |

Os parâmetros do detector (`deltaI*`, `iMin`, `h*`, `tClearMs`, `tauRefMs`) são provisórios até a medição de ruído
(PA-03). Um `destinos` enviado é ignorado: os destinos ficam na ponte (§2.2).

**Regra da versão** (`versaoConfig`, inteiro de 32 bits sem sinal):

| `versaoConfig` enviada | Resultado |
|---|---|
| maior que a atual | valida e aplica; ACK com `versaoConfigAplicada` = a nova |
| igual à atual | **ACK sem reaplicar nada**, mesmo que os parâmetros sejam outros (é tratada como retransmissão) |
| menor que a atual | NACK `VERSAO_ANTIGA` |

A versão atual vem em todo pacote de telemetria (`versaoConfig`). Para mudar algo, envie `versaoConfig` = atual + 1. A
versão inicial de uma MU com a NVS vazia é 0.

**Persistência:** a configuração aceita vale na RAM logo após o ACK, mas **só é gravada na NVS em `DESABILITADO`** (ou
em `ERRO`, DEC-43). Em `NORMAL` ou `EVENTO`, ela se perde num reinício. A resposta sai antes da gravação, então
`persistida` é `false` na primeira vez; reenviar a mesma linha devolve `true` quando a gravação terminou. Para guardar
uma configuração: desabilite (`"habilitado":false`), envie a configuração, reenvie até `persistida` = `true` e depois
habilite. Uma `CFG_ESCRITA` com `"habilitado":true` enviada em `DESABILITADO` só passa a valer depois de gravada.

Outras regras:

- `"habilitado":false` durante `EVENTO` recebe NACK `EM_EVENTO`, e nada muda (RE-09).
- Em `INICIALIZACAO`, toda `CFG_ESCRITA` recebe NACK `ESTADO_INVALIDO`.
- Depois de trocar `idMU`, as mensagens seguintes precisam usar o novo nome (senão, NACK `IDMU_DIFERENTE`), e a
  telemetria passa a sair com ele.

**Consulta sem efeito:** uma `CFG_ESCRITA` com `"versaoConfig":0` e `"parametros":{}` não altera nada e devolve o
`estado` e a `versaoConfigAplicada` atuais (ACK se a versão for 0, NACK `VERSAO_ANTIGA` se for maior; em
`INICIALIZACAO`, NACK `ESTADO_INVALIDO`). Serve para saber se a
MU está viva quando não há telemetria (por exemplo, em `DESABILITADO`).

### 4.5 `CMD`

```json
{"versao":1,"tipo":"CMD","idMU":"MU-01","idRequisicao":77,"comando":"FIM_EVENTO","parametros":{}}
{"versao":1,"tipo":"CMD","idMU":"MU-01","idRequisicao":78,"comando":"DEGRAU","parametros":{"acao":"LIGAR"}}
```

| `comando` | `parametros` | Efeito | Estados em que é aceito |
|---|---|---|---|
| `FIM_EVENTO` | `{}` (opcional) | Encerra o evento e volta a `NORMAL`; a referência passa a ser o RMS rápido atual | só `EVENTO` |
| `RECUPERAR` | `{}` (opcional) | Reinicia a MU por software para sair de `ERRO` | só `ERRO` |
| `DEGRAU` | `{"acao":"LIGAR"}` ou `{"acao":"DESLIGAR"}` | Aciona o relé de degrau de teste da placa | `DESABILITADO`, `NORMAL`, `EVENTO` |

Fora desses estados: NACK `ESTADO_INVALIDO`. Depois do ACK de `RECUPERAR`, a MU reinicia: a telemetria volta com a
sequência recomeçada e `"causaReinicio":"SOFTWARE"`.

### 4.6 Causas de NACK

| `causa` | Quando |
|---|---|
| `FORMATO_INVALIDO` | JSON malformado, campo obrigatório ausente ou de tipo errado, `versao` ≠ 1, `tipo` desconhecido, linha acima de 1024 B. Se o `idRequisicao` não pôde ser lido, a resposta vem com `"idRequisicao":null` |
| `IDMU_DIFERENTE` | `idMU` não é o da MU |
| `COMANDO_DESCONHECIDO` | `comando` fora de `FIM_EVENTO`, `RECUPERAR`, `DEGRAU` |
| `ESTADO_INVALIDO` | Comando ou configuração não aceitos no estado atual (§4.4 e §4.5) |
| `EM_EVENTO` | `"habilitado":false` em `EVENTO` |
| `VERSAO_ANTIGA` | `versaoConfig` menor que a atual |
| `FORA_DE_FAIXA: <parâmetro>` | Valor fora da faixa. `<parâmetro>` é o nome do campo; na calibração, `ganhoA`, `offsetRmsB` etc. |

---

## 5. Tempos e vazão

| Item | Valor | Fonte |
|---|---|---|
| Intervalo entre `MED_EVENTO` | ≤ 1 ms exigido (RD-04); 781,25 µs nominal; máximo medido 851 µs | ensaios de 03/12/2026 |
| Intervalo entre `MED_PERIODICA` | `tNormalMs`, até 100 ms no pior caso (RD-05) | TR-01 |
| Parcela do Módulo 1 no orçamento de 32 ms | 18 ms, até o pacote sair do switch | DEC-53 |
| Saldo para os Módulos 2 e 6 | **14 ms** | DEC-53 |
| Da fila na MU à saída do switch (RD-09, limite 6 ms) | ≤ 4,27 ms medido (≤ 1,755 ms até o `sendto` + RTT de 2,517 ms inteiro na ida) | ensaio pelo switch, 03/12/2026 |
| Do degrau à saída do switch | ≤ 11,5 ms medido (orçamento 18 ms) | idem |
| Telemetria no receptor Windows, pelo switch | 33.343 `MED_EVENTO`, 0 lacuna, 0 inválido | idem |
| Resposta a `CMD`/`CFG_ESCRITA` na MU | ≤ 10 ms (≤ 35 ms durante gravação na NVS) | RP-04, DEC-44 |

**Buffer de recepção UDP:** em `EVENTO` chegam até 848.640 B/s. Se o programa do receptor parar por alguns
milissegundos (coletor de lixo, gravação em disco), o buffer do socket precisa segurar os pacotes. O
`receptor_telemetria.py` pede 4 MB (`SO_RCVBUF`), o que cobre 4.194.304 / 848.640 = 4,9 s de `EVENTO` no pior tamanho.
Recomenda-se o mesmo nos receptores dos outros módulos, e ler o socket numa thread que só recebe e enfileira.

---

## 6. Casos especiais que o receptor precisa tratar

- **Silêncio não é falha.** Em `DESABILITADO` e `INICIALIZACAO` não sai telemetria. Use a consulta da §4.4 para
  diferenciar MU desabilitada de ponte parada.
- **Ponte parada e religada** (ou porta USB reaberta): a MU continua medindo e contando a sequência, e descarta o que
  não consegue escrever (`pacotesDescartados`). Quando a ponte volta, chegam primeiro até ~25 pacotes antigos que
  ficaram no buffer do driver USB (sequência em ordem, timestamps antigos) e depois um salto de sequência até os
  pacotes novos. Na fronteira, de 1 a 7 pacotes somem sem entrar em `pacotesDescartados` (medido em 03/12/2026).
- **Cabo USB desconectado:** a MU desliga (só é alimentada pela USB). Na volta, ela reinicia com
  `"causaReinicio":"ENERGIA"`.
- **Pacote fora de ordem:** num switch isolado não é esperado, mas o receptor deve tolerar (a `sequencia` diz a ordem).
- **Estado `ERRO`:** a telemetria continua (`MED_PERIODICA` com RMS `null` e `causaErro`). Só sai por `RECUPERAR` ou
  reinício.
- **Compatibilidade:** confira `versao` = 1 e ignore campos que não conhece. Não dependa da ordem das chaves, embora o
  serializador sempre use a ordem dos exemplos.

---

## 7. Como testar a integração

Todos os scripts estão em [firmware/modulo1/ferramentas](firmware/modulo1/ferramentas) e usam só Python 3 (a ponte
precisa também do pyserial). Detalhes em [firmware/modulo1/ferramentas/README.md](firmware/modulo1/ferramentas/README.md).

### 7.1 Simulador do Módulo 1, sem a placa nem o notebook-ponte

[simulador_mu.py](firmware/modulo1/ferramentas/simulador_mu.py) faz, na rede, o papel do notebook-ponte com a MU
ligada. Ele roda **no próprio PC dos Módulos 2 a 6** (Linux ou Windows, Python 3.8 ou mais novo, só a biblioteca
padrão: basta copiar o arquivo):

- envia `MED_PERIODICA` e `MED_EVENTO` por UDP, no formato byte a byte do firmware (conferido contra `mu_pacote.c`), com
  1280 `MED_EVENTO`/s durante um evento;
- aceita `CMD` e `CFG_ESCRITA` no TCP 5000 e responde com as regras da MU: faixas, `versaoConfig`, `persistida`, todas
  as causas de NACK, estados e transições T01 a T12, limite de 1024 B e de 2 conexões.

```bash
python3 simulador_mu.py
```

Sem opções, a telemetria vai para `127.0.0.1:5001` e o TCP escuta na porta 5000 de todas as interfaces: o programa do
módulo usa `127.0.0.1` (ou o IP deste PC) no lugar do IP do notebook-ponte. Para outros receptores, repita
`--destino`:

```bash
python3 simulador_mu.py --destino 127.0.0.1:5001 --destino 192.168.10.6:6000
```

Os sinais são senoides de 60 Hz, com 2,3 A RMS por fase (`--corrente`) e ruído. Com ele rodando, digite no terminal:

| Comando | O que simula |
|---|---|
| `degrau` | Liga ou desliga o degrau de +100 % (o mesmo do `CMD DEGRAU` e do botão): dispara um evento; ao desligar, o evento termina sozinho depois de `tClearMs` |
| `corrente 5` ou `corrente 2 2 8` | Muda o RMS das fases, em A (uma mudança brusca também dispara evento) |
| `erro` ou `erro estouro` | Leva a MU a `ERRO` (`ADC_SEM_QUADRO` ou `ADC_ESTOURO`); sai com `CMD RECUPERAR` |
| `reiniciar [energia\|software\|watchdog\|brownout\|outro]` | Reinicia a MU: `sequencia` volta a 0 e o 1º pacote traz `causaReinicio` |
| `ponte 5` | Ponte parada por 5 s: os pacotes são descartados e contados em `pacotesDescartados` |
| `perda 0.01` | Perde 1 % dos datagramas, como perda na rede (sem contar em `pacotesDescartados`) |
| `saturar A` / `saturar` | Marca fases em `saturado` / limpa |
| `nvs_corrompida` | No próximo reinício, a MU vai a `ERRO` com `CFG_INVALIDA` |
| `estado`, `sair` | Mostra o estado e a configuração / encerra |

Diferenças em relação à MU real:
- O tempo não é real. O PC manda os pacotes em pequenas rajadas para manter 1280 `MED_EVENTO`/s na média, e os
  timestamps são os nominais. No notebook de desenvolvimento, o intervalo de chegada ficou entre 0,34 e 1,13 ms; no
  Windows, use Python 3.11 ou mais novo, que tem `time.sleep` de alta resolução. Não use o simulador para medir RD-04
  nem RD-09.
- O RMS e o detector seguem as fórmulas do firmware, mas em ponto flutuante (diferenças de 1 mA).
- A NVS fica na memória: uma configuração gravada vale nos reinícios simulados, não entre execuções.
- A ponte parada só descarta e conta. Os pacotes antigos que a USB entrega quando a ponte volta (§6) não são
  reproduzidos.
- Custo: cerca de 9 % de um núcleo em `NORMAL` e 17 % em `EVENTO`, medido num notebook com Linux.

### 7.2 Com a MU e a ponte de verdade

No PC do receptor (Linux ou Windows), escutando a porta UDP do destino e conferindo formato, sequência e intervalos:

```bash
python3 receptor_telemetria.py escutar --porta 5001 --segundos 60
```

De qualquer PC do switch, mandando uma `CFG_ESCRITA` e o degrau de teste (liga, espera 1 s, desliga):

```bash
python3 receptor_telemetria.py exemplo 192.168.10.1
```

Ou uma linha qualquer:

```bash
python3 receptor_telemetria.py enviar 192.168.10.1 '{"versao":1,"tipo":"CFG_ESCRITA","idMU":"MU-01","idRequisicao":1,"versaoConfig":0,"parametros":{}}'
```

Os dois comandos também funcionam contra o simulador: troque o IP pelo do PC onde ele roda (`127.0.0.1` no mesmo PC).

### 7.3 Só a ponte, sem a placa

No notebook, uma MU falsa num pseudo-terminal manda uma `MED_PERIODICA` a cada 50 ms (com os campos do Apêndice, mas
valores zerados) e responde ACK a toda linha JSON, sem os campos `estado` e `versaoConfigAplicada`. Serve para testar a
própria ponte; para os outros módulos, o simulador da §7.1 é mais completo. Copie o caminho que ela imprime para
`"serial"` no `ponte.json` e suba a ponte:

```bash
python3 test_ponte.py --mu-falsa
```

---

## 8. Exemplos de código

Receptor UDP mínimo em Python (só biblioteca padrão):

```python
import json
import socket

sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
sock.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 4 * 1024 * 1024)
sock.bind(("0.0.0.0", 5001))

ultima_sequencia = None
while True:
    dados, origem = sock.recvfrom(2048)
    pacote = json.loads(dados)  # um objeto JSON por datagrama, sem \n
    if pacote.get("versao") != 1:
        continue
    seq = pacote["sequencia"]
    if ultima_sequencia is not None and seq > ultima_sequencia + 1:
        print(f"faltaram {seq - ultima_sequencia - 1} pacotes "
              f"(descartados na MU até agora: {pacote['pacotesDescartados']})")
    ultima_sequencia = seq

    if pacote["tipo"] == "MED_PERIODICA" and pacote["estado"] == "NORMAL":
        print("RMS A/B/C:", pacote["rmsA"], pacote["rmsB"], pacote["rmsC"])
    elif pacote["tipo"] == "MED_EVENTO":
        print("EVENTO nas fases", pacote["fasesDisparadas"], "RMS rápido:", pacote["rmsRapido"])
```

Cliente TCP mínimo, com reenvio e casamento pelo `idRequisicao`:

```python
import json
import socket
import time

PONTE = ("192.168.10.1", 5000)


class ClienteMU:
    def __init__(self, endereco):
        self.conexao = socket.create_connection(endereco, timeout=2.0)
        self.conexao.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        self.buffer = b""
        self.proximo_id = 1

    def _linha(self, prazo):
        """Uma linha da ponte, ou None se o prazo passar."""
        while b"\n" not in self.buffer:
            restante = prazo - time.monotonic()
            if restante <= 0:
                return None
            self.conexao.settimeout(restante)
            try:
                dados = self.conexao.recv(4096)
            except socket.timeout:
                return None
            if not dados:
                raise ConnectionError("a ponte fechou a conexão (já havia 2 clientes?)")
            self.buffer += dados
        linha, self.buffer = self.buffer.split(b"\n", 1)
        return linha

    def pedir(self, mensagem, tentativas=3):
        mensagem = {"versao": 1, "idRequisicao": self.proximo_id, **mensagem}
        self.proximo_id += 1
        linha = json.dumps(mensagem, separators=(",", ":")).encode() + b"\n"  # começa por '{'
        for _ in range(tentativas):
            self.conexao.sendall(linha)
            prazo = time.monotonic() + 1.0  # a ponte esquece o pedido em 1 s
            while (resposta := self._linha(prazo)) is not None:
                pacote = json.loads(resposta)
                if pacote.get("idRequisicao") == mensagem["idRequisicao"]:
                    return pacote
                # resposta atrasada de um pedido anterior: ignorar
        raise TimeoutError("a MU não respondeu (ponte sem a MU?)")


mu = ClienteMU(PONTE)
consulta = mu.pedir({"tipo": "CFG_ESCRITA", "idMU": "MU-01", "versaoConfig": 0, "parametros": {}})
print("estado:", consulta["estado"], "versão:", consulta["versaoConfigAplicada"])
print(mu.pedir({"tipo": "CFG_ESCRITA", "idMU": "MU-01",
                "versaoConfig": consulta["versaoConfigAplicada"] + 1, "parametros": {"tNormalMs": 20}}))
```

Reenviar a mesma linha (mesmo `idRequisicao` e mesma `versaoConfig`) é seguro: se a primeira chegou, a segunda recebe
ACK sem reaplicar. Já um `CMD` `DEGRAU` reenviado aciona o relé de novo, o que é inofensivo para `LIGAR`/`DESLIGAR`.
