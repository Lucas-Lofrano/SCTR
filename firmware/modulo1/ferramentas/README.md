# Ponte e ferramentas de bancada do Módulo 1

```text
WeAct ──cabo USB (/dev/ttyACM0)── notebook: ponte.py ──Ethernet── switch de 6 portas ── PCs dos Módulos 2, 3 e 6
```

Contrato: `docs/interface_serial.md`. Precisa de Python 3 e pyserial (no Fedora, pacote `python3-pyserial`).
Os comandos abaixo partem desta pasta.

| Arquivo | O que é |
|---|---|
| `ponte.py`, `ponte.json`, `ponte_bancada.json` | A ponte, a configuração da integração e a dos ensaios de bancada (127.0.0.1:5001) |
| `receptor_telemetria.py` | Faz o papel dos outros módulos: receptor UDP e cliente TCP |
| `ensaios_bancada.py` | Ensaios na WeAct, através da ponte (registros em `registros/`) |
| `test_ponte.py` | Testes da ponte sem a MU |
| `simulador_mu.py` | MU e ponte simuladas, para os outros módulos testarem sem a placa (ver o `README.md` da raiz, §7.1) |
| `sonda_atraso.py`, `roteiro_atraso_m3.md` | Atraso em fila de cada pacote no PC que recebe, e o roteiro que separa rede e Módulo 3 |

## 1. Ligar no switch

O switch **não tem DHCP**: cada PC, inclusive o notebook, recebe um IPv4 fixo na mesma sub-rede, sem gateway. Os
endereços abaixo são **exemplos**, porque os valores ainda não foram definidos (PA-06). A sub-rede não pode ser a
mesma do Wi-Fi do PC.

| PC | IPv4 (exemplo) | Máscara |
|---|---|---|
| Notebook da ponte | 192.168.10.1 | 255.255.255.0 (`/24`) |
| Módulo 2 | 192.168.10.2 | 255.255.255.0 |
| Módulos 3, 6 | 192.168.10.3, .6 | 255.255.255.0 |

Em Linux com NetworkManager, troque `INTERFACE` pelo nome da placa com fio, que aparece em `nmcli device`, e o
endereço pelo do PC:

```bash
nmcli connection add type ethernet ifname INTERFACE con-name sctr-switch ipv4.method manual ipv4.addresses 192.168.10.1/24 ipv4.never-default yes ipv6.method disabled
```

```bash
nmcli connection up sctr-switch
```

Noutro sistema, configure o IPv4 manual com a mesma máscara. Confira com `ping` entre os PCs.

**Firewall.** O notebook precisa aceitar TCP 5000, e o PC do Módulo 2, UDP 5001. A zona padrão `FedoraWorkstation`
já libera as portas 1025 a 65535; confira com `firewall-cmd --list-all`. Se não liberar:

```bash
sudo firewall-cmd --add-port=5000/tcp
```

### 1.1 Opção: hotspot Wi-Fi no lugar do switch

A MU continua na USB; quem entra no hotspot (de um celular, por exemplo) é o notebook, e os outros módulos entram no
mesmo hotspot. Troque o `"hotspot": null` do `ponte.json` pelo nome e senha da rede:

```json
{"serial": "/dev/ttyACM0", "destinos": ["192.168.43.20:5001"], "porta_tcp": 5000, "porta_bancada": 5002,
 "hotspot": {"ssid": "NomeDoHotspot", "senha": "senha"}}
```

Ao subir, a ponte roda `nmcli device wifi connect` e só continua se o notebook entrar na rede (sem `senha`, rede
aberta). Os IPs vêm do DHCP do hotspot e podem mudar a cada conexão: a ponte mostra o IP do notebook para cada destino
(é o IP que os outros módulos usam no TCP 5000), e os `destinos` são ajustados à mão quando mudarem. Com
`"hotspot": null`, nada disso acontece.

**Broadcast.** Um destino pode ser o broadcast da sub-rede do hotspot (por exemplo `"10.89.5.255:5000"`): todo PC da
sub-rede que escuta essa porta recebe, sem precisar saber os IPs. O broadcast muda junto com a sub-rede que o hotspot
der. No Wi-Fi ele não tem confirmação nem retransmissão e sai na taxa básica do ponto de acesso: em `EVENTO`
(1280 pacotes/s, cerca de 6 Mbit/s) espere perdas e atraso. Não use `255.255.255.255`, que pode sair pela interface
errada.

### 1.2 Opção: campos que o Módulo 2 lê

Para teste com o programa do Módulo 2, troque o `"campos_modulo2": null` do `ponte.json` por `{"id": 1}`. A ponte
acrescenta no fim de cada pacote, **sem tirar nenhum campo do contrato**, o que o parser publicado do Módulo 2 exige
(`felipeft2/sctr`, branch `feature`, `9401092`, com o tempo passado para µs): `"id"` (o número do bloco), `"ts"` em
**µs** (o próprio `timestampMonotonicUs`) e `"current"`, a maior das três fases (`rmsA`..`rmsC` na `MED_PERIODICA`, `rmsJanela` no `MED_EVENTO`; `null`
em `ERRO`, e o Módulo 2 recusa o pacote). No `MED_EVENTO` entram também `"rmsA"`, `"rmsB"` e `"rmsC"`.

Em µs, cada `MED_EVENTO` tem um `ts` diferente (781 µs um do outro), e o Módulo 2 não descarta pacote por `ts` repetido.
O Módulo 2 precisa ler o `ts` em µs (`TIMESTAMP_TO_SEC` 1e-6 e `DT_LIM` 2.000.000, os mesmos 2 s): com `DT_LIM` ainda
em 2000, os 50.000 µs entre `MED_PERIODICA` passariam do limite e zerariam a função 51 a cada pacote.

### 1.3 Opção: menos `MED_EVENTO` por destino (`dizimar_evento`)

Em `EVENTO`, cada destino recebe 1280 pacotes/s. No hotspot do celular isso enche o ar e os pacotes passam a esperar
em fila (`roteiro_atraso_m3.md`). Para cada destino, o `ponte.json` pode pedir menos:

```json
{"serial": "/dev/ttyACM0", "destinos": ["IP_DO_M2:5000", "IP_DO_M3:8080"], "porta_tcp": 5000, "porta_bancada": 5002,
 "hotspot": null, "campos_modulo2": null, "dizimar_evento": {"IP_DO_M3:8080": 32}}
```

- No `ponte.json` da integração, os três destinos estão dizimados 1 a cada 32: Módulo 2 (5000), Módulo 4 (5004) e
  Módulo 3 (8080). Em `EVENTO`, saem 3 × 40 = 120 pacotes/s, contra 3 × 1280 = 3840 sem dizimar.
- O destino listado recebe o **1º `MED_EVENTO` de cada evento** (o início aparece sem espera) e depois 1 a cada N.
  Toda `MED_PERIODICA` vai, então o fim do evento também aparece na hora. Os outros destinos recebem tudo.
- Com N = 32: 1280 / 32 = 40 pacotes/s, um a cada 32 × 0,78125 = 25 ms; o Módulo 3 desenha a cada 100 ms, então
  são 4 pontos por tique. Depois do 1º pacote, o próximo vem no máximo (32 − 1) × 0,78125 = 24,2 ms depois.
- A chave precisa ser igual, letra por letra, a um texto de `destinos`.
- **Módulo 2 dizimado** (decisão do usuário em 07/12/2026): a ponte sobe com um aviso no log. O 1º `MED_EVENTO` de
  cada evento vai na hora; depois, a proteção recebe um ponto a cada N × 0,78125 ms (25 ms com N = 32), e não a cada
  0,78 ms. Se esse 1º pacote se perder no Wi-Fi, o próximo vem até 24,2 ms depois, dentro do orçamento de 32 ms
  da cadeia. O efeito no algoritmo do Módulo 2 (funções 50 e 51) é com o colega do Módulo 2.
- Quem recebe vê buracos na `sequencia` e em `indicePrimeiraAmostra` durante o evento: são os dizimados, não perda
  (quem contar perdas pela `sequencia` precisa saber disso). O relatório da ponte mostra
  `dizimados para IP:porta`.
- Sem a chave, ou com N = 1, nada muda.

## 2. Rodar a ponte

Em `ponte.json`, ponha em `destinos` o IP e a porta de cada receptor, **o Módulo 2 primeiro**. Só IP numérico. O
arquivo do repositório é o da integração de 07/12/2026: hotspot `Halo`, broadcast da sub-rede 10.89.5.0/24 nas portas
5000 (Módulo 2), 5004 (Módulo 4) e 8080 (Módulo 3), os três dizimados 1 a cada 32 (§1.3), com os campos do Módulo 2. Os ensaios de bancada
usam o `ponte_bancada.json`, que aponta para o próprio notebook (127.0.0.1:5001):

```bash
python3 ponte.py --config ponte_bancada.json
```

```json
{"serial": "/dev/ttyACM0", "destinos": ["192.168.10.2:5001"], "porta_tcp": 5000, "porta_bancada": 5002}
```

```bash
python3 ponte.py
```

Para com Ctrl-C. A tela mostra o log da MU e as mensagens da ponte (`ponte: …`), que vão também para
`ponte_<data>_<hora>.log` (`--log` muda o nome; `--config`, o arquivo). Abrir a ponte não reinicia a MU. Num reinício
por software (`!reiniciar`) a porta continua aberta e o boot aparece no log; se o cabo sair ou a porta cair, a ponte a
reabre sozinha. **Para gravar com o `idf.py`, pare a ponte**: a porta tem um dono só.

Ao fechar e reabrir a porta, de 1 a 5 linhas da fronteira somem sem entrar em `pacotesDescartados`: a que estava em
trânsito no fechamento e as que o pyserial joga fora no `open` (`registros/20261203_abertura_porta_d0f3417.log`).
Leve isso em conta nos ensaios que param a ponte (RE-13, RA-03). Com a porta aberta, nada disso acontece.

A cada 10 s sai uma linha com telemetria/s, log/s, perdas pela sequência, `pacotesDescartados` da MU e o tempo
**serial→sendto** (média, máximo e quantos passaram de 1 ms).

Esse tempo vai de quando a leitura entrega a linha ao Python até depois do `sendto` do último destino. **Não inclui**
a espera na MU, a USB, o tempo até o Linux acordar a ponte nem a fila da placa de rede: não é a parcela inteira do
RD-09, que se mede de ponta a ponta com os timestamps da MU.

## 3. Outros módulos (simuladores)

No PC do Módulo 2 (copie `receptor_telemetria.py`, que só usa a biblioteca padrão):

```bash
python3 receptor_telemetria.py escutar --porta 5001 --segundos 60
```

De qualquer PC do switch, uma CFG_ESCRITA e um degrau de exemplo, ou linhas suas:

```bash
python3 receptor_telemetria.py exemplo 192.168.10.1
```

```bash
python3 receptor_telemetria.py enviar 192.168.10.1 '{"versao":1,"tipo":"CMD","idMU":"MU-01","idRequisicao":77,"comando":"RECUPERAR","parametros":{}}'
```

A ponte aceita 2 conexões TCP ao mesmo tempo; a 3ª é fechada.

## 4. Ensaios de bancada

Com a ponte rodando com `--config ponte_bancada.json` (o `ponte.json` é o da integração), noutro terminal do notebook
(sem outro cliente no TCP 5000):

```bash
python3 ensaios_bancada.py formato eventos
```

Os `!` vão pela porta de bancada (5002, só em 127.0.0.1), que devolve o log; CMD e CFG_ESCRITA vão pelo TCP 5000.
`falhas`, `reparo_nvs` e `nvs` também leem a telemetria: `destinos` precisa incluir `127.0.0.1:5001` (ou a porta de
`--porta-udp`), sem outro receptor nela. O firmware precisa ser o de bancada (`CONFIG_MU_BANCADA_SERIAL`).

`latencia` mede o RD-09 (do degrau ao primeiro MED_EVENTO no receptor) e também lê a telemetria. `ponte_parada`
(RE-13, RA-02, RA-03) sobe e para a própria ponte, sempre com o `ponte_bancada.json`. Por isso só roda pelo nome, sozinho e com a sua ponte parada:

```bash
python3 ensaios_bancada.py ponte_parada
```

## 5. Sem a placa

Testes da ponte com uma MU falsa num pty (UDP, TCP, destino das respostas, reabertura da serial e a taxa de
EVENTO), cerca de 20 s:

```bash
python3 test_ponte.py
```

Para ensaiar o switch sem a placa, rode a MU falsa, copie o caminho que ela imprime para `"serial"` no `ponte.json`
e suba a ponte:

```bash
python3 test_ponte.py --mu-falsa
```
