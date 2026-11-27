# Placa só com THT – Etapa 1: peças substitutas e opções para o U2

**26/11/2026.** Nada foi desenhado nem editado no KiCad. Esta etapa só levanta as peças.

Convenções:
- "p." é a página do arquivo PDF (pode diferir do número impresso).
- O estoque e o status de ciclo de vida foram vistos no Mouser Brasil (br.mouser.com) e nos adendos de
  encapsulamento da TI, em 26/11/2026. Isso muda com o tempo; conferir antes de comprar.

## 1. Datasheets baixados (com autorização do usuário)

| Arquivo em `datasheets/` | Origem |
|---|---|
| `SN74AHC4066_TI_SCLS511A.pdf` | ti.com (SCLS511A, rev. fev/2024) |
| `CD74HC4066_CD74HCT4066_TI_SCHS208E.pdf` | ti.com (SCHS208E, rev. jul/2024) |
| `CD4066B_TI.pdf` | ti.com (SCHS051J, rev. ago/2024) |
| `AQY21EH_GE_DIP4_1FormA_Panasonic.pdf` | industry.panasonic.com (ASCTB126E 202601) |
| `Fair-Rite_2743009112.pdf` | docs.fair-rite.com (desenho de catálogo, 12/2019) |
| `KEMET_GoldMax300_C0G_KEM_C1049.pdf` | yageogroup.com, dona da KEMET (C1049, 8/5/2025) |
| `Yageo_MFR.pdf` | yageogroup.com |

**Não baixado:** o catálogo TDK da série FG (`leadmlcc_halogenfree_fg_en.pdf`). O servidor da TDK recusa
download por script (HTTP 403). Os dados da TDK abaixo vêm da página do produto em product.tdk.com.
Para citar página/tabela, preciso que você baixe o PDF pelo navegador e salve em `datasheets/`.

O MCP6002-I/P não precisa de arquivo novo: o `MCP6001-2-4_Microchip_DS20001733L.pdf` já cobre o PDIP-8
(p.1, lista de encapsulamentos; desenho "8-Lead Plastic Dual In-Line (P)" nas p.29–30).

## 2. Tabela peça atual → substituta THT

| Ref. | Atual | Substituta THT (código exato) | Encapsulamento / corpo | Footprint proposto (*) | Datasheet | Disponibilidade |
|---|---|---|---|---|---|---|
| R1–R3 | 150 Ω 1 % 0805 | Yageo **MFR-25FBF52-150R** | Axial, L 6,3 × Ø 2,4 mm, terminal Ø 0,55 mm (`Yageo_MFR.pdf` p.3); 1/4 W a 70 °C, 250 V, ±100 ppm/°C (p.3) | `Resistor_THT:R_Axial_DIN0207_L6.3mm_D2.5mm_P10.16mm_Horizontal` | `Yageo_MFR.pdf` | Mouser BR: 34.716 em estoque. Nacional: Soldafria tem "Resistor de Precisão 150R 1 % 1/4W" (fabricante não informado) |
| R4–R6, R14 | 4,7 kΩ 0805 | Yageo **MFR-25FBF52-4K7** | idem | idem | idem | Mouser BR (série MFR-25 em estoque). Nacional: Soldafria 4K7 1 % |
| R7, R8, R12, R13, R17 | 10 kΩ 0805 | Yageo **MFR-25FBF52-10K** | idem | idem | idem | Mouser BR. Nacional: 10K 5 % é comum (Usinainfo, Eletrogate); **10K 1 % não achei** na lista da Soldafria |
| R9 | 100 Ω 0805 | Yageo **MFR-25FBF52-100R** | idem | idem | idem | Mouser BR. Nacional: 100R 5 % comum; 1 % não confirmado |
| R15, R16 | 1 kΩ 0805 | Yageo **MFR-25FBF52-1K** | idem | idem | idem | Mouser BR. Nacional: Soldafria 1K 1 % |
| C1–C3 | 4,7 nF C0G 0805 | KEMET **C320C472J5G5TA** (C0G, ±5 %, 50 V) | Radial, passo 2,54 mm; corpo L 5,08 × A 5,84 × E 3,18 mm; terminal Ø 0,51 mm (`KEMET…C1049.pdf` p.3); código: J = ±5 %, 5 = 50 V, G = C0G (p.1); 4700 pF existe no C320 a 50 V (p.8); envelhecimento 0 %, DF ≤ 0,1 % (p.4) | `Capacitor_THT:C_Disc_D5.0mm_W2.5mm_P2.50mm` ou footprint próprio com o contorno real | `KEMET_GoldMax300_C0G_KEM_C1049.pdf` | Mouser BR: 867 em estoque. **Nacional: não achei 4,7 nF C0G.** O 4,7 nF multicamadas da Soldafria é ±20 % e não informa o dielétrico (não é C0G) |
| C4, C10 | 10 µF 0805 | TDK **FG16X7R1E106KRT06** (X7R, ±10 %, 25 V) | Radial, passo 2,5 mm; corpo a confirmar no catálogo | `Capacitor_THT:C_Rect_L4.0mm_W2.5mm_P2.50mm` (confirmar corpo) | página do produto TDK; catálogo pendente | Mouser BR: 10.097 em estoque. Nacional: Soldafria "10 µF × 50 V multicamadas" **esgotado** e sem dielétrico informado |
| C5, C6, C9, C11 | 100 nF 0805 | TDK **FG18X7R1H104KNT06** (X7R, ±10 %, 50 V) | Radial, passo 2,5 mm; 4,0 × 5,5 × 2,5 mm (Mouser) | `Capacitor_THT:C_Rect_L4.0mm_W2.5mm_P2.50mm` | idem | Mouser BR: 23.201 em estoque. Nacional: 100 nF multicamadas comum (Soldafria), dielétrico não informado |
| FB1 | Murata BLM21PG221SN1D (0805) | Fair-Rite **2743009112** (ferrite 43, contas em fio) | Axial, corpo Ø 3,5 × 13,8 mm, fio #22 (Ø ≈ 0,64 mm) | footprint próprio em `hardware/lib` (corpo 13,8 mm) | `Fair-Rite_2743009112.pdf` (p.1) | Mouser BR: 23.618 em estoque. Nacional: Soldafria tem "Ferrite Bead Axial 100 MHz" (sem código, **esgotado**) |
| U1 | MCP6002-I/SN (SOIC-8) | Microchip **MCP6002-I/P** | PDIP-8 | `Package_DIP:DIP-8_W7.62mm`; símbolo `Amplifier_Operational:MCP6002-xP` | `MCP6001-2-4_Microchip_DS20001733L.pdf` (já no repositório) | Mouser BR: 5.801 em estoque, US$ 0,45. Nacional: anúncios no Mercado Livre ("MCP6002-I/P Dip8 Microchip", vendedor não verificado) |
| U2 | SN74LVC1G66DBVR (SOT-23-5) | **Escolha do usuário** (Seção 3) | DIP-4 ou DIP-14 | `Package_DIP:DIP-4_W7.62mm` ou `DIP-14_W7.62mm` | Seção 3 | Seção 3 |

(*) Footprint provisório. O passo dos axiais, o furo e o anel dependem das respostas da Seção 5.

**Função equivalente da ferrite:**
- A BLM21PG221SN1 tem 220 Ω ± 25 % a 100 MHz, ou seja, no mínimo 165 Ω (`BLM21P_Murata_copia2011.pdf`, tabela da p.1).
- A 2743009112 tem **≥ 176 Ω a 100 MHz** e ≥ 114 Ω a 25 MHz (`Fair-Rite_2743009112.pdf`, "Electrical specifications").
- O datasheet da Fair-Rite **não dá corrente nominal nem resistência CC**: é um fio #22 de cobre estanhado com
  a ferrite por fora. A corrente do 3V3A é de poucos mA (a conta entra no item 7 da etapa 2).
- A Murata BL01RN1A1D2B (axial, 220 Ω) e a BL01RN1A2A2B, que têm footprint na biblioteca do KiCad, estão
  **obsoletas** no Mouser.

**Dielétricos mantidos:**
- C1–C3 continuam C0G.
- C4 e C10 continuam cerâmicos (X7R). O C4 não muda de tipo, então a ESR continua a de um MLCC. Mesmo assim, a
  estabilidade do buffer Vmid (item 5) é refeita na etapa 2.
- Se você preferir eletrolítico para o C4/C10 (mais fácil de achar no Brasil), a ESR muda e o item 5 precisa
  considerar isso. Alternativa sem datasheet baixado: Panasonic ECA-1EM100 (10 µF/25 V, 5 × 11 mm, passo 2,0 mm;
  Mouser BR com pedido em aberto).

**Peças que já eram THT (só conferência):**

| Ref. | Footprint na folha | Pad / furo | Situação |
|---|---|---|---|
| C8 (22 µF/50 V NP) | `Capacitor_THT:C_Radial_D6.3mm_H11.0mm_P2.50mm` | Ø 1,6 / 0,8 mm | THT, ok |
| D1–D8, D12, D13 (BAT85S) | `Diode_THT:D_DO-35_SOD27_P7.62mm_Horizontal` | Ø 1,6 / 0,8 mm | THT, ok |
| J1–J3 (SJ1-3523N) | `Connector_Audio:Jack_3.5mm_CUI_SJ1-3523N_Horizontal` | oval 1,2 × 2,2 / **fenda 0,4 × 1,4 mm** + 1,2 mm sem cobre | THT, mas veja o ponto 2 abaixo |
| JP1–JP3, TP3 (barras) | `Connector_PinHeader_2.54mm:…` | Ø 1,7 / 1,0 mm | THT, ok |
| TP1 (laço GEN) | `TestPoint:TestPoint_Loop_D3.80mm_Drill2.0mm` | Ø 3,6 / 2,0 mm | THT, ok |
| SW1 | `Button_Switch_THT:SW_PUSH_6mm` | Ø 2,0 / 1,1 mm | THT, ok |
| U3 (WeAct) | `sctr:WeAct_ESP32-C6-Mini` | 2,2 / 1,0 mm | THT, ok |
| H1–H4 | `MountingHole:MountingHole_2.7mm_M2.5_Pad` | Ø 5,4 / 2,7 mm | ok |

Dois pontos para você decidir:
1. **Anel.** A regra assumida na Seção 6 do levantamento é anel ≥ 0,6 mm (pad = furo + 1,2 mm). Vários
   footprints padrão do KiCad ficam abaixo disso:
   - DO-35, radial e DIP: (1,6 − 0,8)/2 = 0,4 mm;
   - barras: (1,7 − 1,0)/2 = 0,35 mm;
   - botão: (2,0 − 1,1)/2 = 0,45 mm.

   Se a regra continuar valendo, esses footprints precisam de versões com pad maior em `hardware/lib/`.
2. **Jack SJ1-3523N.** O footprint do KiCad usa **fendas** de 0,4 × 1,4 mm nos terminais T, S e R. Uma broca
   comum não faz fenda. A Seção 6 do levantamento previa furo redondo de 1,3 mm para o jack. Isso também pede um
   footprint próprio, conferido com o `SJ1-352XN_SameSky.pdf`.

## 3. U2: o SN74LVC1G66 não existe em THT

O SN74LVC1G66 só sai em encapsulamentos SMD: DBV, DCK, DRL, DRY, DSF e YZP
(`SN74LVC1G66_TI_SCES323R.pdf`, adendo de encapsulamentos, p.21). Não há versão THT da mesma peça. As opções em DIP estão abaixo.

### 3.1 Critérios e contas comuns

**Degrau (RF-15).** O critério de aceitação no `latex/secoes/04_requisitos.tex` é "+100 % ± 10 %".
A chave fica em paralelo com R_s, e a razão de ganhos é:

  razão = (R_g + R_in + R_s + R_b) / (R_g + R_in + R_b + R_on‖R_s)

com R_g = 50 Ω, R_in = 1 kΩ, R_s = 11 kΩ e R_b = 10 kΩ (levantamento, K3).

- Numerador: 0,05 + 1 + 11 + 10 = 22,05 kΩ.
- Para ficar em +90 % ou mais: R_on‖R_s ≤ 22,05/1,9 − 11,05 = 0,555 kΩ, ou seja, **R_on ≤ ≈ 585 Ω**.

**Controle (GPIO23).**
- ESP32-C6: V_OH ≥ 0,8 × VDD = 2,64 V, medido com carga de alta impedância.
- I_OH típica de 40 mA com V_OH ≥ 2,64 V (PAD_DRIVER = 3).
- Pull-up interno de 45 kΩ típico (`esp32-c6_datasheet_en_v1.5.pdf`, Tab. 5-4, p.65).
- No reset, com o pull-down R14 de 4,7 kΩ: 3,3 × 4,7/(45 + 4,7) = **0,31 V** (K10).

**Sinal (nós X e B).**
- Em operação, os dois lados da chave ficam em Vmid = 1,65 V ± 1,06 V de pico (2,12 Vpp a 10 A RMS), ou seja,
  de 0,59 a 2,71 V.
- No pior caso de sobretensão (gerador a ±10 V), os BAT85S grampeiam X e B entre −0,39 V e 3,69 V (K3).

**Correção do enunciado.** A chave é comandada pelo **GPIO23** (pino 16 da WeAct; RF-15; `circuito.py`, rede
DEGRAU), não pelo GPIO3. O GPIO3 está sem uso desde 01/11/2026.

### 3.2 Comparação

| | A. SN74AHC4066N | B. CD74HCT4066E a 5 V | C. AQY212EH (PhotoMOS) | D. CD4066BE |
|---|---|---|---|---|
| Fabricante / encapsulamento | TI, PDIP-14 (4 chaves) | TI, PDIP-14 (4 chaves) | Panasonic, DIP-4 (1 chave, saída MOSFET) | TI, PDIP-14 |
| Status | **NRND** (`SCLS511A` p.16) | **NRND** (`SCHS208E` p.13) | Ativo | Ativo (`CD4066B_TI` p.19) |
| Alimentação | 3V3A (faixa de 1 a 5,5 V; p.4) | **+5 V** do pino 5V da WeAct (HCT: 4,5–5,5 V; p.5). Hoje o pino 28 está com X | **Nenhuma**: o LED de entrada é acionado pelo GPIO23 via resistor | 3,3 V fora de especificação útil (veja R_on) |
| R_on no ponto de uso | 3 V: ≤ 150 Ω a 25 °C e ≤ 190 Ω de −40 a 85 °C; pico (V_I de 0 a V_CC) ≤ **225 Ω** (p.4, Tab. 5.5) | 4,5 V, pico (V_CC a GND): ≤ **118 Ω** de −40 a 85 °C (p.7, Tab. 10) | ≤ **2,5 Ω** (I_F = 5 mA; p.3) | Só especificado a V_DD ≥ 5 V: ≤ 1050 Ω a 25 °C, ≤ 1200 Ω a 85 °C (p.7). **Sem dado a 3,3 V** |
| Faixa do sinal | 0 a V_CC (p.4); máx. abs. −0,5 a V_CC + 0,5 = **3,8 V** (p.3) | 0 a V_CC = 5 V (p.5); máx. abs. −0,5 a **5,5 V** (p.4) | Carga até 60 V (máx. abs.) / 48 V (recomendado), CA ou CC (p.3–4). **Sem relação com a alimentação** | 0 a V_DD (p.4) |
| Folga no pior caso (−0,39 a 3,69 V) | +0,11 V / −0,11 V (igual ao SN74LVC1G66) | **+1,81 V** / −0,11 V | Folga total | — |
| Corrente nos diodos de E/S | ±50 mA (p.3); grampeamento ≤ 7,6 mA (K3) | ±25 mA (I_OK, p.4) | Não se aplica | — |
| Nível do controle | V_IH ≥ 0,7 × V_CC = 2,31 V; V_IL ≤ 0,3 × V_CC = 0,99 V (p.4). GPIO: 2,64 V ≥ 2,31 V ✓; 0,31 V ≤ 0,99 V ✓. **Mesma folga do SN74LVC1G66** | V_IH ≥ 2,0 V; V_IL ≤ 0,8 V (p.7). 2,64 V ≥ 2,0 V ✓; 0,31 V ≤ 0,8 V ✓ | I_F para ligar ≤ 3,0 mA (p.3); recomendado de 5 a 30 mA (p.4). Com R = 150 Ω: I_F mín. = (2,64 − 1,5)/150 = **7,6 mA**; I_F máx. = 3,3/150 = **22 mA** (V_F ≤ 1,5 V, p.3). Reset: 0,31 V, abaixo da condução do LED (V_F típ. 1,14 V a 5 mA) → aberto ✓ | V_IH ≥ 3,5 V a V_DD = 5 V (p.5): **o GPIO de 3,3 V não liga** |
| Degrau (razão) | 225 Ω → 22,05/(11,05 + 0,2205) = **1,956 (+95,6 %)**; com 150 Ω: +96,9 % | 118 Ω → 22,05/(11,05 + 0,1167) = **1,975 (+97,5 %)** | 2,5 Ω → **1,995 (+99,5 %)**, igual ao atual | 1050 Ω → 1,836 (**+83,6 %, reprova**) |
| Tempo de comutação | ≤ 15 ns a 3,3 V (p.5) | ns | Liga em ≤ **4 ms** (I_F = 5 mA); desliga em ≤ 1,0 ms (p.3) | — |
| Salto de nível CC | Não: os dois lados ficam em Vmid; diafonia controle → sinal de 20 mV típ. em 3 V (p.6), transitória | Igual a A | Não: a entrada é isolada (5000 V rms) e não injeta carga pelo controle | — |
| Peças extras | C9 continua (desacoplamento); 3 chaves sem uso com controle em GND e E/S em GND | C9 vai para +5 V; liga o pino 28 (5V) da WeAct; 3 chaves sem uso | **R série de 150 Ω** (novo); **C9 sai** (sem alimentação) | — |
| Disponibilidade | Mouser BR: 1.428 em estoque (US$ 0,90). **Não achei em loja nacional** | Mouser BR: 1.751 em estoque (US$ 0,73). **Não achei em loja nacional** (o 74HC4066 da Saravati, a R$ 2,30, é **HC**, não HCT) | Mouser BR: 13.821 em estoque (US$ 1,81). **Não achei em loja nacional** (só AliExpress) | Fácil no Brasil (Soldafria, como HCF4066BEY da ST; Mercado Livre) |

**Descartadas antes da tabela:**
- **CD74HC4066E** a 3,3 V: R_on e V_IH só estão especificados a 2, 4,5, 6 e 9 V (`SCHS208E`, p.6). A 3,3 V não há
  limite para citar. A 5 V, V_IH ≥ 3,15 V a 4,5 V (p.6), acima dos 2,64 V do GPIO. Também é NRND.
- **TS12A4514P** (TI, PDIP-8, 2–12 V): o Mouser lista como "End of Life… DISC-BY-MFG-7/24", com 136 peças
  restantes. Não baixei o datasheet.
- **TLP222A** (Toshiba, DIP-4): **obsoleto** no Mouser.
- **CD4066BE** (coluna D): é a mais fácil de achar, mas reprova no nível lógico e no degrau.

**Ressalvas por opção:**
- **A (SN74AHC4066N):** troca mais direta. Mesmo trilho, mesmos limites de tensão e a mesma lógica do SN74LVC1G66.
  O degrau cai de +99,5 % para +95,6 % no pior caso, ainda dentro de ±10 %. R_on varia com o sinal (180 Ω de
  pico × 150 Ω, p.4), o que dá uma não linearidade pequena com a chave fechada: R_on‖R_s é no máximo 2 % de
  11,05 kΩ. Riscos: NRND e compra só no exterior.
- **B (CD74HCT4066E a 5 V):** tem mais folga de sobretensão e a lógica TTL, que aceita os 3,3 V. Exige uma rede
  nova (+5 V da USB, pino 28 da WeAct) e uma trilha a mais. A faixa de 4,5 a 5,5 V do HCT depende do VBUS (o
  PA-01 mediu ≈ 5,1 V). V_IL ≤ 0,8 V contra 0,31 V no reset: folga de 0,49 V, menor que a da opção A
  (0,68 V). Também é NRND e só se compra no exterior.
- **C (AQY212EH):**
  - É a melhor eletricamente: R_on desprezível, sem alimentação, sem limite ligado ao 3V3A e com o controle
    isolado. O item 3 da chave passa a ser trivial.
  - Custo: **o degrau no barramento atrasa até 4 ms** em relação ao GPIO23. O RF-15 mede o tempo do GPIO23
    ("muda de nível até 30 ms"), e o VT-05 usa o próprio barramento no canal 1 do osciloscópio. A latência
    medida não muda, mas o GPIO23 deixa de ser a referência exata do degrau.
  - A transição também não é instantânea: o MOSFET entra em condução ao longo do t_on.
  - Fuga com a chave aberta: ≤ 1 µA a 60 V (p.3), ou seja, R_off ≥ 60 MΩ ≫ R_s.
  - A capacitância de saída aparece só em gráfico típico (Fig. 12-1/12-2, p.6). Confiro na etapa 2.
  - Puxa até 22 mA do GPIO23. O ESP32-C6 só dá I_OH típica (40 mA). Com R = 220 Ω: I_F mín. =
    (2,64 − 1,5)/220 = 5,2 mA e máx. = 3,3/220 = 15 mA. Fica dentro dos 5–30 mA recomendados e reduz a carga
    no GPIO; proponho **220 Ω** se você escolher esta opção.
- **Fora de THT puro:** manter o SN74LVC1G66 soldado num adaptador SOT-23 → DIP. Todas as contas atuais ficam
  como estão, mas ainda exige soldar um SOT-23, que é o que se quer evitar.

### 3.3 Alternativas com peças compradas no Brasil (pedido de 26/11/2026)

Datasheets adicionais, baixados com autorização: `Metaltex_SH_rele_reed.pdf` (metaltex.com.br, 1 página),
`2N3903_2N3904_onsemi.pdf` e `1N4148_Vishay_81857.pdf`.

**E. Relé reed Metaltex SH1NAC-5V acionado por transistor.** A Metaltex é fabricante brasileira (São Paulo).

Circuito:
- Contato NA (pinos 1–7) no lugar da chave, em paralelo com R_s.
- Bobina (pinos 3–5) entre o +5 V da USB (pino 28 da WeAct) e o coletor de um 2N3904.
- 1N4148 em antiparalelo com a bobina.
- Base do 2N3904 no GPIO23 por R_B = 1,5 kΩ. O R14 (pull-down de 4,7 kΩ) continua.

Limites e contas:
- **Contato.** R ≤ 0,15 Ω (inicial); 0,5 A, 200 V, 10 W; isolação contato–bobina de 1500 V; opera em ≤ 1 ms e
  desopera em ≤ 0,5 ms (`Metaltex_SH_rele_reed.pdf`, "Características gerais").
  - Degrau: 22,05/(11,05 + 0,00015) = **1,995 (+99,5 %)**, igual ao atual.
  - O contato é metálico e isolado. **Não há limite ligado ao 3V3A nem ao 5 V**: a sobretensão em X e B
    (−0,39 a 3,69 V) é irrelevante para ele (item 3 trivial).
  - Com os dois lados em Vmid não há salto CC, e a bobina é isolada do sinal.
- **Bobina.** 5 V nominal, máximo contínuo de 6,0 V, opera com ≤ 3,8 V, desopera com ≥ 0,5 V, 500 Ω ± 10 %
  (tabela "Especificações de bobina").
  - VBUS de 4,75 a 5,25 V: faixa da norma USB, **premissa sem datasheet no repositório**; o PA-01 mediu ≈ 5,1 V.
  - V_bobina ≥ 4,75 − 0,2 = 4,55 V ≥ 3,8 V ✓, e ≤ 5,25 V ≤ 6,0 V ✓.
  - Corrente da bobina: de 4,75/550 = 8,6 mA a 5,25/450 = **11,7 mA**.
- **Transistor.** 2N3904: V_CE(sat) ≤ 0,2 V e V_BE(sat) ≤ 0,85 V com I_C = 10 mA e I_B = 1 mA (p.2); I_C ≤ 200 mA
  e V_CEO = 40 V (p.1).
  - Para garantir a saturação (β forçado ≈ 10): R_B ≤ (2,64 − 0,85)/1 mA = 1,79 kΩ. Escolhido **1,5 kΩ**.
  - I_B mín. = (2,64 − 0,85)/1,5 k = 1,19 mA. Corrente no GPIO ≤ 3,3/1,5 k = 2,2 mA.
- **Reset.** O GPIO23 fica em 0,31 V (K10), abaixo da condução da base: o relé fica aberto ✓.
- **Diodo.** 1N4148: V_RRM = 100 V, V_R = 75 V, I_F(AV) = 150 mA (p.1). Recebe ≤ 11,7 mA na abertura ✓.

Custos:
- Rede nova de +5 V (o pino 28 da WeAct hoje está com X) e 3 peças a mais: transistor, diodo e R_B.
- O C9 sai, porque não há CI para desacoplar.
- O contato fecha até 1 ms depois do GPIO23. **O datasheet não informa o tempo de repique.**
  - O VT-05 mede a partir do barramento; o RF-15 só exige o tempo do GPIO23. O critério do RF-15 não muda.
  - Com o diodo de roda-livre, a desoperação fica mais lenta que os 0,5 ms do datasheet (que não diz se foi
    medida com diodo). Conferir na bancada.
- Footprint: `Relay_THT:Relay_SPST_StandexMeder_SIL_Form1A`, com pads 1/3/5/7 a 5,08 mm, igual à pinagem do SH.
  Conferir a função dos pinos no símbolo. Furo de 0,7 mm, para terminais de 0,5 × 0,25 mm.

Disponibilidade:
- Eletropeças: SH1NAC-5V a R$ 18,97.
- Mercado Livre: SH1NAC-5V e equivalentes, de R$ 17 a R$ 18 a unidade.
- 2N3904 e 1N4148: comuns (Usinainfo, Baú da Eletrônica, Eletrogate, Mamute). O fabricante dessas lojas
  normalmente não é informado; os limites acima são da onsemi e da Vishay e devem ser conferidos com a peça
  comprada.

**F. CD4066BE a 5 V com as 4 chaves em paralelo e transistor inversor.**

Circuito:
- O CD4066B é alimentado pelo +5 V.
- As 4 chaves ficam em paralelo, entre X e B.
- Os 4 controles vão juntos ao coletor de um 2N3904, com pull-up de 10 kΩ para o +5 V.
- Base no GPIO23 por 10 kΩ.
- O R14 deixa de ser pull-down e vira **pull-up de 10 kΩ para o 3V3**.

Contas:
- **R_on.** A 5 V, cada chave tem R_on ≤ 1050 Ω a 25 °C e ≤ 1200 Ω a 85 °C, com V_is de V_SS a V_DD
  (`CD4066B_TI.pdf` p.7). Quatro em paralelo: ≤ 300 Ω.
  - Degrau: 22,05/(11,05 + 0,292) = **1,944 (+94,4 %)** ✓.
  - Com uma chave só daria +81,8 % e reprovaria.
- **Controle.** V_IHC ≥ 3,5 V (p.5) e V_ILC ≤ 1 V (p.8) a V_DD = 5 V.
  - Transistor saturado: coletor ≤ 0,2 V ≤ 1 V ✓.
  - Transistor cortado: coletor ≈ 5 V ≥ 3,5 V ✓.
  - **Lógica invertida:** GPIO23 alto = chave aberta.
- **Reset.** O pull-up externo dá I_B = (3,3 − 0,85)/(10 k + 10 k) = 0,12 mA para I_C = 5/10 k = 0,5 mA.
  - β forçado ≈ 4, contra h_FE ≥ 40 a 0,1 mA (p.2): saturado → chave aberta ✓.
  - Em operação com o GPIO alto: I_B ≥ (2,64 − 0,85)/10 k = 0,18 mA.
- **Sinal.** Faixa de V_SS − 0,5 a V_DD + 0,5 = 5,5 V (p.4): de −0,39 a 3,69 V, ok. Corrente
  recomendada ≤ 10 mA (p.4); só passa sinal (< 0,2 mA).

Custos:
- Rede de +5 V.
- Muda a lógica do firmware e o R14 (de pull-down para pull-up). Isso altera a §6.3.2 do CONTEXTO, que
  pede pull-down.
- Transistor e 2 resistores a mais; o C9 vai para o +5 V.

Disponibilidade:
- No Brasil o CD4066 é fácil, mas a Soldafria vende o **HCF4066BEY (ST)**, não o da TI. Se for esse, os
  limites acima precisam vir do datasheet da ST (não baixado).

**Descartadas (sem datasheet baixado; posso confirmar se quiser):**
- **MOSFET discreto (2N7000/BS170):**
  - Com a fonte no sinal (Vmid ± 1,06 V), o V_GS disponível com o gate em 3,3 V cai a 3,3 − 2,71 = 0,59 V no
    pior caso, abaixo do limiar de MOSFETs de sinal comuns.
  - Com o gate em 5 V sobra ≈ 2,3 V, ainda sem garantia.
  - Um MOSFET só também conduz pelo diodo de corpo quando o sinal inverte. Seriam 2 MOSFETs costas com costas
    e um driver flutuante, que é o que o PhotoMOS já faz por dentro.
- **JFET (J111/J113):** para cortar, precisa de V_GS negativo em relação ao canal em 1,65 V, ou seja, de uma
  fonte negativa.
- **LED + LDR (vactrol caseiro):** R_on, tempo e temperatura mal especificados.

## 4. Verificações da etapa 2 que dependem desta escolha

- Item 3: limites da chave escolhida durante sobretensão em X e B (feito acima em forma resumida; a etapa 2
  traz a conta completa e o script em `hardware/calc/`).
- Item 4: RC do ADC com 4,7 kΩ 1 % (MFR-25) e 4,7 nF ± 5 % C0G (C320). f_c nominal = 7205 Hz; refazer com as
  tolerâncias.
- Item 5: buffer Vmid com o C4 FG16 X7R (ESR de MLCC, curva típica da TDK).
- Item 6: degrau com o R_on da chave escolhida e as tolerâncias de R_s/R_b/R_in.
- Burden: a 100 A no primário (fora do caso de projeto de 20 A), a corrente secundária de 50 mA daria
  0,05² × 150 = 0,375 W, acima de 1/4 W. A 20 A: 0,01² × 150 = 15 mW. Mantém-se a regra de não passar de 20 A.

## 5. Perguntas para fixar os footprints (antes da etapa 2)

1. **Passo dos axiais** (resistores MFR-25, corpo de 6,3 mm): 7,62 mm ou 10,16 mm? E da ferrite (corpo de
   13,8 mm): 17,78 mm ou 20,32 mm?
2. **Furo.** Os terminais são de Ø 0,51 mm (C320), 0,55 mm (MFR-25), ≈ 0,64 mm (ferrite, fio #22), 0,5 mm
   (DIP) e 1,0 mm (barras). A Seção 6 do levantamento assumia 0,8 mm para terminais finos e 1,0 mm para barras.
   Continuam valendo?
3. **Anel mínimo**: continua ≥ 0,6 mm (pad = furo + 1,2 mm)? Se sim, faço versões com pad maior em
   `hardware/lib/` para DIP, DO-35, radiais, barras e botão (Seção 2, ponto 1).
4. **Jack**: furo redondo de 1,3 mm no lugar das fendas de 0,4 × 1,4 mm?
