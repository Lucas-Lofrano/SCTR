# Contexto do Projeto Módulo 1 SCTR

## 1. Finalidade deste arquivo

Este arquivo consolida o contexto técnico e as decisões do projeto do Módulo 1 da disciplina Sistemas Computacionais em Tempo Real (SCTR). Ele serve como referência para o desenvolvimento da PCB, do firmware, dos testes e do futuro documento formal de requisitos.

Use este arquivo para distinguir quatro tipos de informação:

- **Requisito obrigatório:** condição definida pelo professor.
- **Decisão de projeto:** escolha já adotada para viabilizar o requisito.
- **Premissa:** hipótese usada nos cálculos e que deve ser revista caso a realidade do projeto mude.
- **Ponto em aberto:** escolha ainda não autorizada como requisito final.

Não transformar uma premissa ou um ponto em aberto em fato sem registrar a decisão e atualizar os cálculos afetados.

## 2. Regra de prioridade das fontes

1. A lista de requisitos fornecida pelo professor para esta oferta da disciplina prevalece sobre qualquer outra fonte.
2. Este contexto registra as interpretações e decisões adotadas a partir daquela lista.
3. A metodologia da disciplina e o exemplo de requisitos são referências de estrutura e de ideias; os seus requisitos só valem quando forem repetidos ou explicitamente adotados aqui.
4. Quando houver conflito entre fontes, registrar o conflito e solicitar uma decisão antes de alegar conformidade.

Em particular, não adotar automaticamente do material antigo a cadência normal de 10 ms, a taxa de 4.800 amostras/s, o protocolo IEC 61850 SV ou a comunicação UDP. A taxa de amostragem adotada é **3.840 amostras/s por canal** (Seção 5.2), escolhida para que as janelas RMS obrigatórias correspondam a números inteiros de meios-ciclos de 60 Hz.

## 3. Objetivo e fronteiras do produto

O produto é uma Unidade de Medição (MU) trifásica composta por PCB, módulos eletrônicos e firmware. A MU mede as correntes de três fases, calcula valores RMS, identifica variações abruptas e publica telemetria para os outros módulos do sistema SCTR.

O Módulo 1 **não decide que existe um curto-circuito** e não aciona atuadores. Ele apenas identifica uma alteração de corrente suficientemente relevante para elevar a frequência de publicação. O Módulo 2 é responsável por confirmar ou descartar a ocorrência elétrica; o Módulo 6 é responsável pela atuação.

### 3.1 Dentro do escopo

- Aquisição das correntes das fases A, B e C.
- Condicionamento, conversão e processamento das amostras.
- Cálculo RMS com janela de 32, 64 ou 128 amostras.
- Detecção configurável de mudança abrupta de corrente.
- Publicação de dados periódicos e de dados de evento.
- Parametrização remota de tempos, habilitação, detector e calibração por canal.
- Evidências de que o projeto preserva o orçamento de tempo do sistema.
- Máquina de estados e testes reproduzíveis.

### 3.2 Fora do escopo inicial

- Medição de tensão; ela é opcional e não integra a linha de base do projeto.
- Classificação de curto-circuito, funções de proteção e comando de abertura ou fechamento.
- Conformidade completa com IEC 61850 Sampled Values. O formato de pacote pode ser JSON ou texto/binário, como permitido pelo professor.
- Operação diretamente ligada à rede elétrica. **Decisão de projeto:** a PCB não possui fonte AC/DC nem qualquer ponto ligado à rede; a única interface com o circuito de potência é o SCT-013, que é isolado.
- Bateria interna e carregador. A alimentação externa pode vir de uma bateria de 9 V, mas ela não faz parte da placa (Seção 6.3.6).
- Interfaces de comunicação cabeadas (Ethernet, CAN, RS-485). **Decisão de projeto:** a comunicação usa somente Wi-Fi.

## 4. Requisitos obrigatórios consolidados

| ID | Requisito | Critério objetivo |
| --- | --- | --- |
| RQ-01 | Medir correntes trifásicas. | Produzir medições identificadas das fases A, B e C. |
| RQ-02 | Calcular RMS. | Permitir janela configurável com `N ∈ {32, 64, 128}` amostras. |
| RQ-03 | Cobrir pelo menos a 10ª harmônica. | A cadeia de aquisição deve ter frequência de Nyquist maior ou igual a 600 Hz para rede de 60 Hz. |
| RQ-04 | Publicar telemetria normal. | Enviar ao menos um pacote contendo RMS e `idMU` em qualquer intervalo contínuo de 100 ms; portanto, `T_normal ≤ 100 ms`. |
| RQ-05 | Publicar telemetria de evento. | Após a detecção de mudança abrupta, emitir um pacote a cada 1 ms enquanto o evento estiver ativo, até a condição de retorno ou comando do Módulo 2. |
| RQ-06 | Detectar mudança abrupta. | Aplicar o detector definido na Seção 7, por fase, sem afirmar que ocorreu curto-circuito. |
| RQ-07 | Permitir parametrização remota. | Alterar remotamente tempos, habilitação/desabilitação e calibração dos canais, com confirmação de aplicação. |
| RQ-08 | Respeitar o orçamento do sistema. | A soma de Módulo 1, Módulo 2 e Módulo 6 não pode ultrapassar 32 ms. |

## 5. Premissas e decisões de amostragem

### 5.1 Premissa de frequência elétrica

Os cálculos a seguir usam frequência fundamental `f0 = 60 Hz`, compatível com o contexto brasileiro. Se a demonstração usar outra frequência, recalcular as Seções 5.2 a 5.4 e as janelas temporais.

Um desvio de ±0,1 Hz em relação a 60 Hz produz erro residual de RMS inferior a 0,1 % nas janelas da Seção 5.3, o que é desprezível frente ao erro do ADC.

### 5.2 Taxa adotada para o projeto

**Decisão de projeto:** usar frequência de amostragem efetiva (após a decimação da Seção 5.4) por canal de

```text
fs = 3.840 amostras/s  (64 amostras por ciclo de 60 Hz)
```

**Justificativa.** O valor RMS de uma senoide só é exato quando a janela contém um número inteiro de meios-ciclos. O RQ-02 fixa as janelas em 32, 64 e 128 amostras. Com `fs = 4.800 amostras/s` (taxa considerada anteriormente), essas janelas cobrem 0,4, 0,8 e 1,6 ciclo, e o RMS de uma senoide pura em regime oscilaria conforme a fase de início da janela:

| Janela | Ciclos a 4.800/s | Oscilação teórica do RMS | Ciclos a 3.840/s | Oscilação teórica |
| ---: | ---: | ---: | ---: | ---: |
| 32 | 0,4 | ±12 % | 0,5 | 0 |
| 64 | 0,8 | ±9 % | 1 | 0 |
| 128 | 1,6 | ±3 % | 2 | 0 |

Uma oscilação de ±12 % no RMS rápido provocaria falsos disparos do detector. A taxa de 3.840 amostras/s é a **maior** taxa em que a janela de 32 amostras ainda contém um meio-ciclo inteiro; qualquer taxa maior tornaria a janela rápida menor que meio-ciclo e, portanto, inexata. Taxas menores (por exemplo, 1.920 amostras/s) também seriam exatas, mas aumentariam a latência do detector.

Para a 10ª harmônica:

```text
f10 = 10 × f0 = 10 × 60 Hz = 600 Hz
fNyquist = fs / 2 = 1.920 Hz
```

Como `1.920 Hz > 600 Hz`, a taxa escolhida suporta a 10ª harmônica com margem. A maior harmônica teoricamente observável pelo critério de Nyquist é a 32ª, mas o projeto só declara como requisito a cobertura até a 10ª.

O período entre amostras é:

```text
Ts = 1 / fs = 0,2604 ms
```

### 5.3 Duração das janelas RMS

| Janela `N` | Duração `N / fs` | Ciclos de 60 Hz | Uso previsto |
| ---: | ---: | ---: | --- |
| 32 amostras | 8,333 ms | ½ | Detector rápido e opção de menor latência. |
| 64 amostras | 16,667 ms | 1 | Telemetria RMS com equilíbrio entre estabilidade e latência. |
| 128 amostras | 33,333 ms | 2 | Telemetria RMS mais estável; não deve ser a única base do detector rápido. |

O firmware manterá um buffer circular por fase. A telemetria periódica usará a janela RMS configurada pelo operador. A detecção rápida usará sempre uma janela deslizante de 32 amostras, ainda que a telemetria periódica esteja configurada para 64 ou 128 amostras. Isso evita que a escolha de uma janela longa inviabilize a resposta ao evento.

### 5.4 Aquisição, sobreamostragem e filtro digital

**Decisão de projeto:**

- O ADC interno do ESP32-C6 opera em modo contínuo com DMA, com atenuação de 12 dB (faixa completa de 0 a 3,3 V), uniforme para todos os canais.
- Cada canal é amostrado a `4 × 3.840 = 15.360 amostras/s`. Com 3 canais, a taxa agregada é de 46.080 amostras/s, abaixo do limite de cerca de 83,3 kHz do modo contínuo do ESP32-C6.
- Um filtro FIR passa-baixas de fase linear (estimativa: 17 coeficientes) é aplicado a 15.360 amostras/s, seguido de decimação por 4. Banda passante: 0 a 600 Hz. Banda de rejeição: a partir de 3.240 Hz, que é a primeira faixa que se rebateria sobre 0 a 600 Hz após a decimação.
- O atraso de grupo do FIR é de aproximadamente `8 / 15.360 = 0,52 ms` e entra no orçamento da Seção 10.1.
- O RC analógico da Seção 6.3.3 (fc ≈ 7,2 kHz) atua como anti-aliasing parcial para a taxa sobreamostrada.
- O offset de cada canal (Vmid) é removido no firmware por média de longo prazo. Não usar a média da própria janela RMS para remover offset. (A leitura de Vmid pelo GPIO3 foi retirada do hardware em 01/11/2026.)
- O tamanho do quadro DMA deve corresponder a no máximo 1 ms de amostras, e a avaliação do detector deve ser disparada pela chegada do quadro, para que o atraso de entrega fique contido na parcela de agendamento da Seção 10.1.

**Verificação pendente:** confirmar que o driver do ADC alcança 15.360 amostras/s por canal com erro desprezível; se a taxa exata não for alcançável, medir a taxa real e registrar o efeito nas janelas.

## 6. Arquitetura de referência

```text
SCT-013-000 A/B/C ─► Burden 180 Ω ─┐
                                    ├─► Jumper SCT/GERADOR ─► RC + grampeamento ─► ADC interno ESP32-C6
Gerador de funções ─► Degrau ─► Buffer ┘                                               │
                                                                                       ▼
                                                      FIR + decimação ─► Buffer circular por fase
                                                                              │
                                                     ┌────────────────────────┴───────────────┐
                                                     ▼                                        ▼
                                             RMS periódico ─► Pacote normal     Detector rápido ─► Pacote de evento
                                                                                              │
Controle remoto ─► Gerenciador de parâmetros ─────────────────────────────────────────► Máquina de estados
                                                                                              │
                                                                                              ▼
                                                                                     Wi-Fi (ESP32-C6)
```

### 6.1 Plataforma e módulos

- **Controlador:** placa WeAct Studio ESP32-C6-Mini (SoC ESP32-C6FH4). Esquemático verificado: cristal de 40 MHz, **sem cristal de 32 kHz** (GPIO0 e GPIO1 livres), regulador próprio de 5 V para 3,3 V (U7), LED RGB WS2812 no GPIO8, botões BOOT e RESET. A placa só será considerada aceita após demonstrar que atende a aquisição, o escalonamento e a comunicação definidos neste contexto.
- **Sensor:** **SCT-013-000** (100 A : 50 mA, relação 2000:1, saída em corrente), com burden na PCB.
- **Conversão A/D:** ADC interno do ESP32-C6, multiplexado. O desvio temporal entre canais adjacentes é de 1/46.080 s ≈ 22 µs (cerca de 0,5° a 60 Hz), irrelevante para o cálculo RMS. Um ADC externo foi descartado por custo.
- **Interface de comunicação:** **somente Wi-Fi**. A escolha ainda precisa ser validada por medição contra a cadência de 1 ms e o orçamento de 32 ms; uma interface sem fio não pode ser tratada como determinística sem medições que comprovem seus limites.

### 6.2 Bancada de testes

A placa suporta as duas abordagens, selecionáveis por fase com jumper:

1. **SCT-013 com carga real:** usar o sensor em torno de um condutor de um aparelho e aumentar a corrente aparente com voltas adicionais no condutor, dentro dos limites seguros do sensor e do experimento.
2. **Gerador de funções:** injetar um sinal conhecido na entrada de teste por meio de garras. Essa abordagem é apropriada para testes reproduzíveis de RMS, harmônicas, detecção e tempo; ela não comprova sozinha o comportamento do SCT-013 nem sua calibração.

**Instrumentos disponíveis:** FNIRSI 2C53P (osciloscópio de 2 canais, 250 MSa/s, 50 MHz, com gerador de 1 saída, 0,1 a 3,0 V) e outros geradores de bancada. Cuidados:

- Os canais do osciloscópio do 2C53P compartilham o terra; as duas pontas de prova e o terra do gerador devem ser ligados ao GND da placa.
- O manual do 2C53P proíbe carregá-lo pela USB do equipamento sob teste; usá-lo na bateria durante os ensaios.
- A amplitude no ponto de teste não deve passar de 1,25 V de pico (2,5 V pico a pico) para ficar dentro do fundo de escala.

## 6.3 Hardware da PCB

### 6.3.1 Faixa de medição e burden

**Decisão de projeto:** fundo de escala de **10 A RMS** por fase (senoidal), com burden de **180 Ω, 1 %**.

```text
R_burden = 1,25 V / (I_rms,max × √2 / 2000)
         = 1,25 / (10 × 1,414 / 2000) = 177 Ω → 180 Ω
```

| Grandeza | Valor |
| --- | --- |
| Excursão nominal no ADC | 1,65 V ± 1,27 V (0,38 a 2,92 V) |
| Fator de crista máximo antes de saturar a 10 A RMS | ≈ 1,8 |
| Resolução nominal (12 bits, 3,3 V) | ≈ 9 mA por LSB no primário |
| Potência no burden a 10 A | ≈ 4,5 mW |
| Equivalência no ponto de teste | 1 V de pico ↔ 11,1 A de pico no primário; 2,5 V pico a pico ↔ ≈ 9,8 A RMS |

A faixa não é fixada pelos requisitos do professor. Correntes acima de 10 A RMS ou com fator de crista acima de cerca de 1,8 saturam o ADC: a detecção continua funcionando, mas o RMS publicado fica incorreto nesse intervalo. A faixa pode ser alterada trocando apenas o burden.

**Segurança:** com saída em corrente, desplugar o P2 com corrente no primário deixa o secundário do TC aberto. Procedimento obrigatório: nunca desplugar o sensor com a carga ligada, a menos que o datasheet confirme proteção interna.

### 6.3.2 Entrada do gerador e circuito de degrau

```text
GEN ──C_in 10 µF──X──R_s 10 kΩ──B──► buffer (MCP6002-B) ──► barramento de teste ──► jumpers das fases
                   │              │
                   └─ SW ─────────┤   SW = contato NA do relé reed K1 (Metaltex SH1NAC-5V) em paralelo com R_s
                                  │
                              R_b 10 kΩ
                                  │
                                 Vmid
```

- Acoplamento CA: o terra do gerador vai no GND da placa e o sinal é recentrado em Vmid. Isso evita curto-circuito da polarização quando o gerador e o PC são aterrados.
- Corte do acoplamento: cerca de 0,8 Hz (SW aberta) e 1,6 Hz (SW fechada).
- **Degrau controlado:** com SW aberta, o barramento recebe 50 % do sinal do gerador; com SW fechada, 100 %. O degrau é de +100 % e não causa salto de nível CC, porque os dois terminais do contato do relé estão em Vmid.
- O relé é acionado pelo GPIO3 por um 2N3904 (resistor de base de 1,2 kΩ), com a bobina no +5V da USB (pino 5V da WeAct) e um 1N4148 de roda-livre. O pull-down de 4,7 kΩ mantém o relé aberto durante o boot (no reset, o GPIO3 não tem pull interno). O botão é lido pelo GPIO7, e o firmware aplica o degrau ao detectar o botão ou ao receber um comando remoto. O GPIO3 é medido no pino da WeAct como referência temporal para o osciloscópio (VT-05); o contato fecha até 1 ms depois.
- Um transistor 2N7002 chaveando para GND foi avaliado e descartado: o sinal no ponto de chaveamento é bipolar ou centrado em Vmid, o que causaria condução do diodo de corpo ou um salto de nível CC a cada acionamento.
- Placa só com THT (26/11/2026): o SN74LVC1G66 não existe em THT. Também foram avaliadas e descartadas as chaves SN74AHC4066N e CD74HCT4066E (NRND e sem venda no Brasil), CD4066B (reprova a 3,3 V: V_IH de 3,5 V e R_on até 1,2 kΩ) e o PhotoMOS AQY212EH (sem venda no Brasil). Detalhes em `hardware/tht_etapa1_pecas.md`.
- Diodos BAT85 no nó B protegem a entrada do buffer. A entrada de teste tolera até cerca de ±10 V sem dano; a escala nominal continua sendo 2,5 V pico a pico no barramento.

### 6.3.3 Condicionamento por fase (A, B e C)

- Jack P2 → burden de 180 Ω entre o terminal do TC e Vmid (o burden fica sempre ligado ao jack).
- Jumper de 3 pinos: seleciona o sinal do burden ou o barramento de teste.
- 1 kΩ em série + 22 nF C0G para GND no pino do ADC (fc ≈ 7,2 kHz; atenuação de ≈ 0,35 % em 600 Hz). O capacitor também serve de reservatório de carga para o ADC SAR.
- Grampeamento com 2 × BAT85 (para 3V3A e para GND) após o resistor de 1 kΩ.

### 6.3.4 Referência Vmid e alimentação analógica

- Divisor 2 × 10 kΩ a partir do 3V3A, com 100 nF, seguido de buffer MCP6002-A. Saída com resistor de isolação de 100 Ω e 10 µF.
- A corrente do TC circula apenas na malha TC–burden; o buffer não fornece a corrente de medição.
- **3V3A:** derivado do 3V3 da WeAct por ferrite THT Fair-Rite 2743009112 (≥ 176 Ω a 100 MHz) + 10 µF + 100 nF, para isolar o ruído do Wi-Fi. Os 10 µF (C4 e C10) são MLCC radiais X7R.

### 6.3.5 Mapa de pinos do ESP32-C6

| GPIO | Uso |
| --- | --- |
| 0 | ADC – fase A |
| 1 | ADC – fase B |
| 2 | ADC – fase C |
| 3 | Comando do relé de degrau (DEGRAU) e ponto de teste |
| 7 | Botão do degrau (pull-up interno) |
| 8 | LED RGB da WeAct: estado NORMAL / EVENTO / ERRO |
| 21, 22 | Pontos de teste de tempo |
| 23 | Não usado |
| 12, 13 | USB (não usar) |
| 16, 17 | UART de log |
| 4, 5, 9, 15 | Pinos de strapping: sem carga externa |

### 6.3.6 Alimentação

**Decisão de projeto:** duas fontes, combinadas no pino 5V da WeAct.

1. **USB-C da WeAct** (5 V), passando pela proteção U4 da própria placa.
2. **Entrada externa de 9 a 18 V CC** (fonte de bancada ou bateria de 9 V): borne → PTC 500 mA → 1N5819 (polaridade) → TVS P6KE22A (tensão de trabalho de 18,8 V) → 100 µF/25 V → Mini560 5 V → 1N5819 → jumper EXT → pino 5V.

- O Mini560 5 V aceita tipicamente de 7 a 20 V, conforme o fabricante. A faixa de 9 a 18 V tem margem nos dois limites.
- Uma bateria de 9 V alcalina perde a regulação perto do fim da carga, quando a sua tensão menos a queda do 1N5819 fica abaixo de cerca de 7 V.
- A queda do 1N5819 na saída do Mini560 coloca o caminho externo (≈ 4,6 a 4,7 V) abaixo da tensão normal da USB, de modo que a USB assume a carga quando estiver ligada.
- O jumper EXT permite desligar a entrada externa quando a USB estiver conectada a um PC, até que o comportamento do U4 seja confirmado (Seção 12).
- Os 3,3 V vêm do regulador da WeAct. A carga analógica adicional é desprezível.
- O +5V (pino 5V da WeAct) alimenta só a bobina do relé de degrau: no máximo 11,7 mA.

### 6.3.7 Lista de componentes

Placa só com THT (26/11/2026). Códigos de compra e datasheets em `hardware/tht_etapa1_pecas.md`.

| Ref. | Componente | Qtd. |
| --- | --- | ---: |
| J1–J3 | Jack P2 3,5 mm Same Sky SJ1-3523N, THT | 3 |
| R1–R3 | 150 Ω 1 % 1/4 W, Yageo MFR-25FBF52-150R (burden) | 3 |
| JP1–JP3 | Barra 1 × 3 + shunt (SCT / gerador) | 3 |
| R4–R6, R14 | 4,7 kΩ 1 % 1/4 W, MFR-25FBF52-4K7 (série do ADC; pull-down do GPIO3) | 4 |
| C1–C3 | 4,7 nF C0G 5 % 50 V, KEMET C320C472J5G5TA | 3 |
| D1–D8, D12, D13 | BAT85S, DO-35 | 10 |
| U1 | MCP6002-I/P, PDIP-8 (buffers Vmid e barramento de teste) | 1 |
| R7, R8, R12, R13, R17 | 10 kΩ 1 % 1/4 W, MFR-25FBF52-10K | 5 |
| R9 | 100 Ω 1 % 1/4 W, MFR-25FBF52-100R (isolação do buffer Vmid) | 1 |
| R15, R16 | 1 kΩ 1 % 1/4 W, MFR-25FBF52-1K | 2 |
| R21 | 1,2 kΩ 1 % 1/4 W, MFR-25FBF52-1K2 (base do Q1) | 1 |
| C4, C10 | 10 µF X7R 25 V radial, TDK FG16X7R1E106KRT06 | 2 |
| C5, C6, C11 | 100 nF X7R 50 V radial, TDK FG18X7R1H104KNT06 | 3 |
| C8 | 22 µF/50 V eletrolítico bipolar (NP), radial | 1 |
| K1 | Relé reed Metaltex SH1NAC-5V (SIP, 1 NA) | 1 |
| Q1 | 2N3904, TO-92 | 1 |
| D14 | 1N4148, DO-35 | 1 |
| FB1 | Ferrite Fair-Rite 2743009112 (axial) | 1 |
| SW1 | Botão tátil 6 × 6 mm THT | 1 |
| TP1, TP3 | Laço de fio (GEN) e pino 1 × 1 (BUS_TESTE) | 1 cada |
| U3 | WeAct ESP32-C6-Mini + 2 barras fêmea 1 × 15 | 1 |
| H1–H4 | Furos M2.5 (fora da lista de compra) | 4 |

### 6.3.8 Fabricação e layout

- PCB caseira em CNC a laser, face única (cobre só na face inferior), só com componentes THT: furo de 0,8 mm para terminais finos, 1,0 mm para barras, 1,1 mm para o botão e 1,3 mm para o jack; anel de pelo menos 0,6 mm; resistores com passo de 10,16 mm e ferrite com 20,32 mm.
- Usar a face inferior como plano de GND e minimizar vias, que serão feitas manualmente.
- Manter a antena da WeAct para fora da borda da placa ou sem cobre embaixo dela.
- Manter as trilhas analógicas (burden, RC, Vmid) curtas e afastadas da antena e do Mini560.

## 7. Detector de mudança abrupta

### 7.1 Responsabilidade

O detector é um mecanismo de triagem. Sua saída significa apenas `mudança_abrupta_detectada`; ela não significa `curto_circuito_confirmado`.

### 7.2 Grandezas calculadas

Para cada fase `p ∈ {A, B, C}`, calcular o RMS rápido a cada 1 ms sobre as últimas 32 amostras (meio-ciclo a 3.840 amostras/s):

```text
Irms_rapido,p[k] = sqrt((1 / 32) × Σ(i_p[n]²))
```

onde a soma contém as 32 amostras mais recentes disponíveis no buffer da fase `p`, já sem offset.

Manter `Iref,p`, a referência estável de cada fase. Ela só pode ser atualizada no estado NORMAL. Durante um evento, a referência deve permanecer congelada para não mascarar a alteração detectada.

### 7.3 Regra de entrada no modo de evento

Para cada fase, calcular:

```text
D_p = |Irms_rapido,p - Iref,p|
L_p = max(DeltaI_abs, DeltaI_rel × max(Iref,p, I_min))
```

O detector dispara quando existir ao menos uma fase `p` com `D_p ≥ L_p` em **duas avaliações consecutivas**, separadas por 1 ms.

Os parâmetros `DeltaI_abs`, `DeltaI_rel` e `I_min` são configuráveis remotamente. Não definir valores numéricos finais antes de medir o ruído real da cadeia de aquisição com a faixa da Seção 6.3.1.

### 7.4 Regra de retorno

O modo de evento termina quando ocorrer a primeira das condições abaixo:

1. Chega um comando válido do Módulo 2 para encerrar a telemetria de evento; ou
2. Todas as fases ficam abaixo do limiar de retorno durante `T_clear` contínuo:

```text
D_p ≤ max(H_abs, H_rel × max(Iref,p, I_min))
```

Os limiares de retorno `H_abs` e `H_rel` devem ser menores que os limiares de disparo correspondentes. Essa histerese impede alternância rápida entre os estados NORMAL e EVENTO.

### 7.5 Dados obrigatórios no pacote de evento

Cada pacote de evento deve informar, no mínimo:

- `idMU`;
- sequência e timestamp monotônico;
- tipo `evento`;
- fases que acionaram o detector;
- valores RMS rápidos das três fases;
- amostras instantâneas ou o conjunto de amostras definido para o pacote;
- parâmetros ou motivo que causou o disparo;
- estado atual da MU.

## 8. Comunicação e pacotes

### 8.1 Regras independentes do transporte

- Cada pacote deve conter `idMU` único e versão de formato.
- Pacotes periódicos devem conter RMS das três fases.
- A contagem de sequência deve aumentar monotonicamente por MU, permitindo identificar perdas e reordenação.
- Timestamps devem ser monotônicos no dispositivo; relógio de parede é complementar e não substitui o contador monotônico nas medições de latência.
- Configurações devem ser aplicadas de forma atômica entre ciclos de processamento, nunca parcialmente durante um cálculo RMS.

### 8.2 Formato inicial sugerido em JSON

Pacote periódico:

```json
{
  "versao": 1,
  "tipo": "periodico",
  "idMU": "MU-01",
  "sequencia": 1042,
  "timestampMonotonicUs": 123456789,
  "rmsA": 2.31,
  "rmsB": 2.28,
  "rmsC": 2.35,
  "janelaRms": 64,
  "estado": "NORMAL"
}
```

Pacote de evento:

```json
{
  "versao": 1,
  "tipo": "evento",
  "idMU": "MU-01",
  "sequencia": 1043,
  "timestampMonotonicUs": 123457789,
  "estado": "EVENTO",
  "fasesDisparadas": ["A"],
  "rmsRapido": {"A": 5.87, "B": 2.29, "C": 2.34},
  "limiarAplicado": {"absoluto": null, "relativo": 0.25},
  "intervaloMs": 1
}
```

`null` indica parâmetro não utilizado no modo de limiar correspondente. Os nomes de campos poderão ser substituídos por formato binário somente depois de preservar as mesmas informações sem ambiguidade.

### 8.3 Parametrização remota

O serviço de configuração deve aceitar, confirmar e versionar pelo menos estes parâmetros:

| Grupo | Parâmetros mínimos |
| --- | --- |
| Operação | `habilitado`, `idMU`, `0 < T_normal ≤ 100 ms`, `0 < T_evento ≤ 1 ms` |
| RMS | `N_periodico ∈ {32,64,128}` |
| Detector | `DeltaI_abs`, `DeltaI_rel`, `I_min`, `H_abs`, `H_rel`, `T_clear` |
| Calibração | ganho e offset independentes dos canais A, B e C |

O dispositivo deve responder com ACK ou NACK contendo a versão da configuração aplicada. Configurações inválidas devem gerar NACK com causa legível e não podem alterar os valores em uso.

## 9. Máquina de estados

```mermaid
stateDiagram-v2
    [*] --> INICIALIZACAO
    INICIALIZACAO --> ERRO: autodiagnostico ou configuracao invalida
    INICIALIZACAO --> DESABILITADO: habilitado = falso
    INICIALIZACAO --> NORMAL: configuracao valida e habilitado = verdadeiro

    DESABILITADO --> NORMAL: comando habilitar valido
    NORMAL --> DESABILITADO: comando desabilitar valido
    NORMAL --> EVENTO: detector dispara em uma ou mais fases
    EVENTO --> NORMAL: comando de encerramento do Modulo 2
    EVENTO --> NORMAL: condicao de retorno por T_clear

    NORMAL --> ERRO: falha de aquisicao ou parametro inconsistente
    EVENTO --> ERRO: falha de aquisicao ou parametro inconsistente
    ERRO --> INICIALIZACAO: reinicializacao ou comando de recuperacao
```

| Estado | Ações permitidas |
| --- | --- |
| INICIALIZACAO | Validar hardware, parâmetros, buffers e comunicação; não publicar dados de medição válidos antes da conclusão. |
| DESABILITADO | Manter comunicação de controle disponível; não publicar telemetria de medição. |
| NORMAL | Amostrar, atualizar referência estável, calcular RMS periódico e publicar com `T_normal ≤ 100 ms`. |
| EVENTO | Congelar referência, executar detector a cada 1 ms e publicar pacotes de evento a cada 1 ms. |
| ERRO | Registrar causa, sinalizar diagnóstico e impedir dados de medição apresentados como válidos. |

O LED RGB da WeAct (GPIO8) indica o estado atual.

## 10. Justificativa temporal preliminar

### 10.1 Meta interna do Módulo 1

**Meta de projeto:** do início de uma mudança detectável até a colocação do primeiro pacote de evento na fila da interface de comunicação, o Módulo 1 deve consumir no máximo **12 ms**. A meta anterior de 10 ms foi revista porque a janela rápida exata (meio-ciclo) dura 8,333 ms.

| Parcela | Limite planejado | Observação |
| --- | ---: | --- |
| Alinhamento da primeira amostra após a mudança | 0,260 ms | No pior caso, a mudança ocorre logo após uma amostragem. |
| Atraso de grupo do FIR de decimação | 0,521 ms | 17 coeficientes a 15.360 amostras/s; confirmar após o projeto do filtro. |
| Janela RMS rápida de 32 amostras | 8,333 ms | Meio-ciclo de 60 Hz; pior caso, com a janela inteira preenchida após a mudança. |
| Agendamento e confirmação do detector | 2,000 ms | Até 1 ms para a primeira avaliação (inclui a entrega do quadro DMA) e 1 ms para a segunda, que define o disparo. |
| Montagem e enfileiramento do pacote | 0,333 ms | Deve ser medido no firmware. |
| **Total interno do Módulo 1** | **11,447 ms** | Não inclui atraso imprevisível do meio de comunicação. |

Esta tabela é uma meta de engenharia, não uma prova de que o sistema completo já atende 32 ms. Para a prova completa, a comunicação escolhida, o Módulo 2 e o Módulo 6 devem fornecer seus tempos máximos medidos.

### 10.2 Orçamento de integração

Arredondando a meta interna para 12 ms, restam:

```text
32 ms - 12 ms = 20 ms
```

para transmissão, Módulo 2, Módulo 6 e seus atrasos de interface. A integração só poderá declarar conformidade quando:

```text
T_M1 + T_rede_1_2 + T_M2 + T_rede_2_6 + T_M6 ≤ 32 ms
```

for demonstrado com timestamps monotônicos ou instrumento externo. Se o Wi-Fi não sustentar limites máximos repetíveis, ele não poderá ser a interface usada para comprovar este requisito, e a decisão de comunicação da Seção 6.1 deverá ser reaberta.

### 10.3 Cadência de evento

O intervalo entre os pacotes no estado EVENTO deve ser medido entre os instantes de enfileiramento ou de transmissão na interface escolhida. A condição de aceitação é:

```text
T_evento,max ≤ 1 ms
```

Média de intervalo não basta: devem ser avaliados máximo, mínimo, desvio e perdas sob carga.

## 11. Critérios de validação

| ID | Evidência exigida |
| --- | --- |
| VT-01 | Três sinais de corrente identificados, um por fase, com amostras e RMS publicados corretamente. |
| VT-02 | Testes para `N = 32`, `64` e `128`, comparando RMS calculado com valor de referência conhecido, incluindo a ausência de oscilação do RMS em regime senoidal. |
| VT-03 | Cobertura da 10ª harmônica: (a) seno de 600 Hz pelo gerador, para a resposta da cadeia; (b) dente de serra de 60 Hz, cuja 10ª harmônica vale cerca de 10 % da fundamental; (c) carga real com harmônicas pelo SCT-013, para verificar a resposta do sensor. |
| VT-04 | Log de pacotes periódicos demonstrando intervalo máximo de 100 ms. |
| VT-05 | Degrau pelo circuito da Seção 6.3.2: canal 1 do osciloscópio no barramento de teste e canal 2 no ponto de teste de enfileiramento do pacote, demonstrando disparo, latência do primeiro pacote e intervalos máximos de 1 ms. |
| VT-06 | Testes de limiar, histerese e `T_clear`, incluindo o encerramento por comando válido do Módulo 2. |
| VT-07 | Atualização remota de todos os grupos de parâmetros, com ACK/NACK e sem corromper um ciclo de medição. |
| VT-08 | Medição de cada parcela temporal da expressão de integração da Seção 10.2. |
| VT-09 | Calibração de cada fase, com registro de ganho, offset, instrumento de referência e erro obtido. |
| VT-10 | Alimentação: operação pela USB, pela entrada externa de 9 a 18 V e pelas duas ao mesmo tempo, sem retorno de corrente para a USB. |

## 12. Pontos em aberto e condição para fechá-los

| Item | Estado atual | O que é necessário para decidir |
| --- | --- | --- |
| Comportamento do U4 da WeAct | Aberto. Componente sem marcação; jumper de solda ao lado está aberto. | Medir a queda de tensão entre o VBUS da USB e o pino 5V (Seção 6.3.6). Queda de 0,2 a 0,4 V indica diodo, que bloqueia retorno. Queda próxima de zero indica ligação direta: manter o jumper EXT aberto sempre que a USB estiver num PC. |
| Taxa real do ADC | Aberto. | Medir se o driver alcança 15.360 amostras/s por canal e registrar o erro. |
| Ruído real da cadeia e valores do detector | Aberto. | Medir o ruído em repouso e com Wi-Fi ativo; então definir `DeltaI_abs`, `DeltaI_rel`, `I_min`, `H_abs`, `H_rel` e `T_clear`. |
| Resposta em frequência do SCT-013-000 | Aberto. | Ensaio VT-03 (c). |
| Desempenho do Wi-Fi | Aberto. | Medir se sustenta pacote a cada 1 ms e o orçamento da Seção 10.2. |
| Medição de tensão | Opcional e fora da linha de base. | Só adicionar com requisitos próprios de segurança, isolamento e calibração. |

**Pontos fechados nesta revisão:** fonte de sinal (SCT-013-000 e gerador, ambos na placa); modelo e faixa do sensor (10 A RMS, burden 180 Ω); conversor A/D (interno do ESP32-C6); anti-aliasing (RC de 7,2 kHz + FIR de decimação); transporte (somente Wi-Fi); alimentação (USB-C + entrada externa de 9 a 18 V via Mini560; sem AC/DC e sem bateria interna); taxa de amostragem (3.840 amostras/s).

## 13. Referências de contexto

- Lista atual de requisitos fornecida pelo professor, registrada na conversa do projeto.
- `Metodologia.pdf`, material da disciplina; usada como referência de escopo e entrega, não como fonte prioritária de requisitos temporais.
- `Modelo requisitos - exemplo modulo1.docx`, usado como referência para cenários, pacote de evento, parametrização e máquina de estados; inconsistências internas não foram incorporadas como requisito.
- `prompt_guide.md`, usado como referência de organização: objetivo explícito, contexto delimitado, premissas declaradas e saída verificável.
- `ESP32_C6_MINI_Sch.pdf`, esquemático da WeAct Studio ESP32-C6-Mini.
- Manual do FNIRSI 2C53P (osciloscópio, multímetro e gerador).
- Documentação do ESP-IDF para o ADC do ESP32-C6 (modo contínuo e atenuação).

## 14. Regra para futuras alterações

Qualquer alteração em `fs`, janela RMS, transporte, sensor, burden, limiares ou orçamento temporal deve atualizar, no mesmo conjunto de mudanças:

1. a Seção 5, 6.3 ou 10 afetada;
2. a máquina de estados, se houver nova transição;
3. o formato do pacote, se campos mudarem;
4. os testes de validação correspondentes; e
5. o futuro documento formal de requisitos.
