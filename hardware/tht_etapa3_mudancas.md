# Placa só com THT – Etapa 3: o que muda no TR-01, no CONTEXTO, nos CLAUDE.md e no firmware

**26/11/2026.** Lista aprovada e **aplicada** pelo usuário no mesmo dia:
- TR-01 editado e `main.pdf` recompilado (54 páginas, sem erros);
- CONTEXTO, `hardware/CLAUDE.md` e firmware atualizados (`PINO_DEGRAU` = GPIO3; `idf.py build` OK).

As mudanças antigas da Seção 7 do levantamento continuam pendentes.

Origem das mudanças:
- placa só com THT e de face única;
- degrau por relé reed Metaltex SH1NAC-5V (K1), acionado pelo Q1 a partir do +5V da USB;
- comando do degrau no **GPIO3** (decisão de 26/11/2026);
- footprints `sctr:*_CNC`.

Detalhes em `tht_etapa1_pecas.md` e `tht_etapa2_esquematico.md`.

Mudanças antigas que continuam pendentes e encostam nos mesmos trechos (Seção 7 do
`etapa1_levantamento.md`): burden 150 Ω, RC 4,7 kΩ/4,7 nF, C_in 22 µF NP, pull-down de 4,7 kΩ, J7/J8 e
entrada externa retirados. Quando um trecho abaixo também tem uma delas, isso vem indicado.

## 1. TR-01 (`latex/secoes/`)

| Local | Texto atual (resumo) | Proposta | Origem |
|---|---|---|---|
| `04_requisitos.tex:919-926`, **RR-06** | "PCB de 2 faces… componentes SMD em 0805, SOIC-8 ou SOT-23-5, diodos THT, face inferior como plano de GND e sem cobre sob a antena" | "PCB de **face única** (cobre só na face inferior), fabricável em CNC a laser, **só com componentes THT** (corpo na face superior e solda na inferior), furos de 0,8 a 1,3 mm com anel ≥ 0,6 mm, plano de GND na face inferior onde couber e sem cobre sob a antena da WeAct." | THT; face única (26/11) |
| `03_descricao_geral.tex:135` | "CNC a laser, 2 faces (RR-06)" | "CNC a laser, face única, só THT (RR-06)" | idem |
| `04_requisitos.tex:267-268`, **RF-15** (enunciado) | "alternar a chave de degrau (GPIO23)…" | "alternar o **relé de degrau (GPIO3)**…" | GPIO3; relé |
| `04_requisitos.tex:273-275`, **RF-15** (critério) | "GPIO23 muda de nível até 30 ms… até 10 ms após o comando; a amplitude… dobra (+100 % ± 10 %)" | Trocar GPIO23 por **GPIO3**. Sugestão de acréscimo: "o contato do relé fecha até 1 ms após o GPIO3 (Metaltex SH); o VT-05 mede a latência a partir do degrau no barramento". | GPIO3; relé |
| `04_requisitos.tex:226-227`, **RF-11** (critério) | "GPIO23 comanda apenas a chave interna de teste" | "GPIO3 comanda apenas o relé interno de teste, por um transistor" | GPIO3; relé |
| `04_requisitos.tex:600-603`, **RI-04** | "conector J7… GPIO23 (comando do degrau)…" | "GPIO3 (comando do degrau)", medido no pino da WeAct. A retirada do J7 já estava pendente (Seção 7). | GPIO3 (+ J7) |
| `07_verificacao.tex:20` | "pulsos de GPIO21, GPIO22 e GPIO23" | "GPIO21, GPIO22 e GPIO3" | GPIO3 |
| `04_requisitos.tex:911-912`, **RR-05** | mapa de pinos da §6.3.5; strapping GPIO4, 5, 9 e 15 | O texto não muda, mas a §6.3.5 muda (ver CONTEXTO). O GPIO8 nos pinos de strapping já estava pendente (K9). | GPIO3 |
| `09_apendices.tex`, tabela de **DEC** | — | Nova DEC: "Placa só THT e de face única; degrau por relé reed Metaltex SH1NAC-5V acionado por 2N3904 no +5V da USB; comando no GPIO3 (26/11/2026)." | decisões de 26/11 |
| `09_apendices.tex`, tabela de **premissas (PR/PA)** | — | Nova premissa: "VBUS da USB entre 4,75 e 5,25 V (bobina do relé: opera com ≤ 3,8 V, máx. 6,0 V)". Nova pendência de bancada: "repique do contato do relé (o datasheet não informa)". | relé |

O `latex/main.pdf` precisaria ser recompilado depois dessas edições.

## 2. `docs/CONTEXTO_PROJETO.md`

| Local | Proposta |
|---|---|
| §6.3.2, diagrama (l.194-199) | `SW = SN74LVC1G66` → `SW = relé reed K1 (Metaltex SH1NAC-5V, contato NA)`. O 10 µF e o R_s de 10 kΩ do diagrama já estavam pendentes (22 µF NP, R_in, R_s = 11 kΩ: K2/K3). |
| §6.3.2, l.205 | "os dois terminais da chave estão em Vmid" → "…do contato do relé…" (o argumento não muda). |
| §6.3.2, l.206 | Novo texto: "O relé é acionado pelo GPIO3 por um 2N3904 (R_base 1,2 kΩ), com a bobina no +5V da USB e 1N4148 de roda-livre. O pull-down de 4,7 kΩ mantém o relé aberto no boot (no reset, o GPIO3 não tem pull). O GPIO3 é medido no pino da WeAct como referência temporal; o contato fecha até 1 ms depois." |
| §6.3.2, l.207 | Manter a nota do 2N7002. Acrescentar que chaves analógicas THT foram avaliadas: SN74AHC4066N e CD74HCT4066E (NRND, sem venda no Brasil), CD4066B (reprova a 3,3 V) e PhotoMOS AQY212EH (sem venda no Brasil). |
| §6.3.4, l.219-221 | "ferrite 0805" → "ferrite THT Fair-Rite 2743009112 (≥ 176 Ω a 100 MHz)". C4 e C10 são MLCC radiais X7R de 10 µF. |
| §6.3.5, tabela (l.223-237) | GPIO 3 → "Comando do relé de degrau (DEGRAU)". GPIO 23 → "Não usado". O GPIO8 nos pinos de strapping e as linhas da UART 16/17 já estavam pendentes (K6/K9, J8 retirado). |
| §6.3.6 (Alimentação) | Acrescentar: "o +5V (pino 5V da WeAct) alimenta só a bobina do relé, ≤ 11,7 mA". |
| §6.3.7, lista de componentes (l.252-285) | Trocar pela lista da Seção 5 abaixo. |
| §6.3.8, l.288 | "2 faces; componentes SMD em 0805, SOIC-8 e SOT-23-5; diodos THT" → "face única (cobre só na inferior); só THT; furo de 0,8 mm para terminais finos, 1,0 mm para barras, 1,1 mm para o botão e 1,3 mm para o jack; anel ≥ 0,6 mm; resistores a 10,16 mm e ferrite a 20,32 mm". |
| §6.3.8, l.290 | "sem cobre embaixo dela nas duas faces" → "sem cobre embaixo dela". A menção ao Mini560 (l.291) já estava pendente. |

## 3. `hardware/CLAUDE.md`

| Local | Proposta |
|---|---|
| l.45-46, escopo do gerador | "com SN74LVC1G66 em paralelo, comando GPIO23 com pull-down 100 kΩ" → "com o contato do relé reed K1 em paralelo (bobina no +5V via Q1 2N3904, R21 1K2, D14 1N4148; comando GPIO3 com pull-down de 4,7 kΩ)" |
| l.60, verificação 3 | "do MCP6002 e do SN74LVC1G66" → "do MCP6002 e do contato do K1" |
| Verificações (novo item 8) | "Acionamento do relé: tensão da bobina com VBUS mínimo, saturação do Q1, diodo de roda-livre, estado no reset (`hardware/calc/verifica_tht.py`)." |
| l.70 | "2 faces" → "face única (só B.Cu)". Junta-se ao conflito já anotado na l.141. |
| l.72 | Com face única, toda a solda fica na face inferior: a frase sobre rotear o THT pela face inferior perde o sentido de exceção e pode virar só a regra. |
| l.74 | "SMD em 0805, SOIC-8 e SOT-23-5; diodos THT" → "Só THT, footprints `sctr:*_CNC` gerados por `hardware/lib/gera_footprints_tht.py` (furo/anel acima; axiais a 10,16 mm, ferrite a 20,32 mm)." |
| "Estado atual" | Nova entrada de 26/11/2026: placa só com THT e o que mudou (U2/C9 saem; K1/Q1/D14/R21 entram; +5V no pino 28; DEGRAU no pino 4). Folha editada por `aplica_tht.py` com o KiCad fechado: ERC 0, `compara_netlist.py` 0 (54 componentes, 27 redes). Cálculos em `hardware/calc/verifica_tht.py`. Placa a atualizar com "Update PCB from Schematic". |

O `CLAUDE.md` da raiz não precisa mudar.

## 4. Firmware (fora do escopo do hardware; regras em `firmware/CLAUDE.md`)

| Local | Proposta |
|---|---|
| `firmware/modulo1/components/mu_placa/mu_saidas.c:15` | `#define PINO_DEGRAU GPIO_NUM_23` → `GPIO_NUM_3`. A lógica não muda: nível alto fecha o relé (como fechava a chave). O GPIO3 não está no padrão do ADC contínuo (canais 0–2). |
| `firmware/modulo1/RASTREABILIDADE.md:35` | "observar GPIO23" → "observar GPIO3" |
| `firmware/modulo1/REVISAO.md:509` | Lista de pinos: 23 → 3 |

## 5. Lista de componentes proposta para a §6.3.7 do CONTEXTO

| Ref. | Componente | Qtd. |
|---|---|---|
| J1–J3 | Jack P2 3,5 mm Same Sky SJ1-3523N, THT | 3 |
| R1–R3 | 150 Ω 1 % 1/4 W, Yageo MFR-25FBF52-150R (burden) | 3 |
| JP1–JP3 | Barra 1 × 3 + shunt (SCT / gerador) | 3 |
| R4–R6, R14 | 4,7 kΩ 1 % 1/4 W, MFR-25FBF52-4K7 (série do ADC; pull-down do GPIO3) | 4 |
| C1–C3 | 4,7 nF C0G 5 % 50 V, KEMET C320C472J5G5TA | 3 |
| D1–D8, D12, D13 | BAT85S, DO-35 | 10 |
| U1 | MCP6002-I/P, PDIP-8 | 1 |
| R7, R8, R12, R13, R17 | 10 kΩ 1 % 1/4 W, MFR-25FBF52-10K | 5 |
| R9 | 100 Ω 1 % 1/4 W, MFR-25FBF52-100R | 1 |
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
| H1–H4 | Furos M2.5 (fora da BOM de compra) | 4 |
