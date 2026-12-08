# Roteiro: onde o evento da MU atrasa a caminho do Módulo 3

No encontro de 07/12/2026, o `MED_EVENTO` da MU real apareceu no Módulo 3 bem depois dos pacotes que o simulador do
Módulo 3 gera. O simulador dele (`gabrielgomes16/projeto-scrtr-modulo3`, `simulador/__main__.py`, commit `9eebcda`)
manda 20 `MED_EVENTO`/s, para `127.0.0.1`. A MU manda 1280/s (`README.md` da raiz, §3.2), pelo Wi-Fi do celular. Há dois suspeitos:

| Suspeito | Por quê | Sinal |
|---|---|---|
| **Rede**: fila no Wi-Fi | 1280 pacotes/s × 2 destinos × 2 trechos de ar (notebook → celular → destino) = 5120 quadros/s; a ≈ 255 µs por quadro de ≈ 600 B sem agregação, 5120 × 255 µs ≈ 1,3 s de ar por segundo | a sonda mostra atraso extra alto no `EVENTO`, e o `ping` sobe junto |
| **Módulo 3**: desenho | a cada tique de 100 ms, `redesenhar()` refaz as séries inteiras; a 1280/s elas chegam a 60.000 pontos em 60.000 / 1280 ≈ 47 s | o contador **na fila** da barra do Módulo 3 cresce no evento |

Cada cenário abaixo tira um suspeito da conta. A sonda (`sonda_atraso.py`) recebe a telemetria e mede, por segundo,
quanto cada pacote esperou em fila (o "atraso extra"; ver o cabeçalho do arquivo). Ela usa só a biblioteca padrão: basta
copiá-la para o PC onde for rodar.

## Preparação (vale para todos os cenários)

- WeAct com o firmware atual, ligada por USB ao notebook da ponte, com o sinal do gerador na entrada (o degrau de teste
  dobra a corrente; sem sinal não há evento).
- Módulo 3 no commit `9eebcda` (ou o que o Gabriel estiver usando, anotado na tabela de resultados).
- Comandos daqui partem de `firmware/modulo1/ferramentas/`. Os `ponte_*.json` abaixo são cópias de teste: não altere
  o `ponte.json` versionado.
- Em cada corrida, a mesma sequência:
  1. subir a ponte e o receptor (sonda e/ou Módulo 3);
  2. esperar **10 s** em `NORMAL`;
  3. ligar o degrau (num terminal do notebook da ponte):

     ```bash
     python3 receptor_telemetria.py enviar 127.0.0.1 '{"versao":1,"tipo":"CMD","idMU":"MU-01","idRequisicao":101,"comando":"DEGRAU","parametros":{"acao":"LIGAR"}}'
     ```

  4. esperar **5 s** (6400 `MED_EVENTO` por destino) e desligar:

     ```bash
     python3 receptor_telemetria.py enviar 127.0.0.1 '{"versao":1,"tipo":"CMD","idMU":"MU-01","idRequisicao":102,"comando":"DEGRAU","parametros":{"acao":"DESLIGAR"}}'
     ```

  5. esperar **20 s** em `NORMAL` (para ver se a fila esvazia) e encerrar a sonda com Ctrl+C.

  Os dois comandos devem voltar com ACK em poucos ms. O evento termina `tClearMs` (100 ms) depois do DESLIGAR.

## Cenário A: tudo no mesmo PC (tira a rede da conta)

A ponte, o Módulo 3 e a sonda no mesmo PC, sem Wi-Fi no caminho. Duas formas:

- **A1**, no notebook da ponte: instalar o Módulo 3 (`git clone`, `python3 -m venv`, `pip install -r requirements.txt`,
  que inclui o PySide6 com o WebEngine); ou
- **A2**, no PC do Gabriel: ligar a WeAct por USB nele e rodar lá a ponte (Linux, Python 3 e `pyserial`).

`ponte_a.json` (ajuste `serial` se a porta for outra):

```json
{"serial": "/dev/ttyACM0", "destinos": ["127.0.0.1:8080", "127.0.0.1:8081"], "porta_tcp": 5000, "porta_bancada": 5002, "hotspot": null, "campos_modulo2": null}
```

Em três terminais:

```bash
python3 ponte.py --config ponte_a.json --log ponte_a.log
```

```bash
python3 -m modulo3
```

(na pasta do Módulo 3)

```bash
python3 sonda_atraso.py --porta 8081 --segundos 60 --csv atraso_a.csv
```

Anotar: o maior **na fila** e **fila cheia** da barra do Módulo 3 durante e depois do evento; quanto tempo o gráfico da
MU-01 leva para mostrar o degrau depois do LIGAR (a olho, ou um vídeo do celular com o terminal e a tela juntos); e o
resumo da sonda.

Leitura:
- A sonda mede o caminho até o socket, que aqui é o mesmo do Módulo 3. Atraso extra baixo (poucos ms) com o Módulo 3
  atrasado = o atraso está **dentro do Módulo 3**. A fila dele, em tempo: **na fila ÷ 1280** s (por exemplo,
  2560 na fila ÷ 1280 = 2 s), mais o tique de até 100 ms.
- Na fila perto de 0 e gráfico em dia: o Módulo 3 aguenta a taxa, e o atraso do encontro veio da rede (cenário B).

## Cenário B: Wi-Fi do celular, sonda no lugar do Módulo 3 (mede a rede)

A rede do encontro: notebook da ponte e PC do Módulo 3 no hotspot do celular. **Feche o Módulo 3** e rode a sonda no PC
dele, na porta 8080 (não dá para os dois escutarem a mesma porta).

`ponte_b.json`, com os IPs do dia (`ip -4 -br addr` em cada PC):

```json
{"serial": "/dev/ttyACM0", "destinos": ["IP_DO_M2:5000", "IP_DO_M3:8080"], "porta_tcp": 5000, "porta_bancada": 5002, "hotspot": null, "campos_modulo2": null}
```

No PC do Módulo 3:

```bash
python3 sonda_atraso.py --porta 8080 --segundos 60 --csv atraso_b1.csv
```

No notebook da ponte, a ponte e, num terminal à parte, o `ping` durante toda a corrida (troque o IP):

```bash
python3 ponte.py --config ponte_b.json --log ponte_b1.log
```

```bash
ping -i 0.2 -s 540 IP_DO_M3
```

Duas corridas:
- **B1**: os 2 destinos, como no encontro (com o PC do Módulo 2 ligado ou não, porque o pacote sai do notebook de
  qualquer jeito; anotar qual).
- **B2**: só `"IP_DO_M3:8080"` em `destinos`. Metade dos quadros no ar: se o atraso cair muito, a causa é o tempo de ar.

Leitura:
- Atraso extra de centenas de ms ou mais nas linhas `EVENTO`, voltando a poucos ms nas `NORMAL` depois, com o `ping`
  subindo junto: **fila no Wi-Fi**.
- `perdidos` subindo no `EVENTO`: a fila encheu e o Wi-Fi passou a descartar. Perda em `MED_EVENTO` aparece também
  como lacuna em `indicePrimeiraAmostra` (`README.md` da raiz, §3.5).
- Atraso extra baixo aqui e alto no cenário A: o problema é só do Módulo 3.

## Cenário C (opcional): switch com cabo

Igual ao B1, com o notebook e o PC do Módulo 3 no switch (IPs fixos, `README.md` desta pasta, §1). Em 03/12/2026,
pelo switch, o receptor no Windows recebeu 33.343 `MED_EVENTO` com 0 lacuna, e o RTT do ping de 560 B foi de no
máximo 2,517 ms. É a referência do que a rede prevista entrega.

## Resultados

| Corrida | Data, commit do M3 | Destinos | Atraso extra no EVENTO (mediana / máx) | Atraso extra no NORMAL depois | Perdidos | Na fila máx. (M3) | Ping máx. | Gráfico após o LIGAR |
|---|---|---|---|---|---|---|---|---|
| A | | 8080 + 8081 locais | | | | | – | |
| B1 | | M2 + M3 | | | | – | | – |
| B2 | | só M3 | | | | – | | – |
| C | | M2 + M3, switch | | | | – | | – |

## Depois do ensaio

| Resultado | Causa | Saídas possíveis |
|---|---|---|
| A ruim | o Módulo 3 não acompanha 1280/s | do lado do Módulo 3: redesenhar só a janela visível ou dizimar o `MED_EVENTO` na tela (decisão do Gabriel) |
| A bom, B ruim, C bom | tempo de ar do Wi-Fi | usar o switch na apresentação (a rede prevista); ou a ponte mandar menos `MED_EVENTO` ao Módulo 3: `dizimar_evento` (README desta pasta, §1.3), **escolhido em 07/12/2026** |
| B2 bem melhor que B1 | idem, com folga para um destino só | idem; tirar destinos do Wi-Fi |

## Conferir a dizimação

Repita o B1 com `"dizimar_evento": {"IP_DO_M3:8080": 32}` no `ponte_b.json` (corrida B3). Na sonda, as linhas
`EVENTO` devem mostrar cerca de 40 pct/s e atraso extra de poucos ms. O `perdidos` da sonda sobe junto com os
dizimados, porque ela conta buraco na `sequencia`: compare com a soma dos `dizimados para IP_DO_M3:8080` dos relatórios da ponte (cada relatório conta só os seus 10 s).
Perda de verdade é a diferença entre os dois. No `ponte.json` da integração, o Módulo 2 também é dizimado (1 a cada 32).
