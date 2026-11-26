# Hardware – Etapa 1: fontes, conflitos e informações necessárias

**Revisão 2 (23/10/2026).** Incorpora as respostas do usuário à revisão 1: arquivos da WeAct, medição do
PA-01, datasheets e decisões K1 a K9. Nada foi desenhado. O TR-01 e o CONTEXTO **não foram editados**; as
mudanças que eles precisam estão na Seção 7.

Status das decisões:
- **Decidida**: o usuário delegou a decisão ou a confirmou.
- **Proposta**: aguarda aprovação.

---

## 1. Fontes

| Fonte | Situação |
|---|---|
| TR-01 `latex/main.pdf` | v1.1 de 23/10/2026; coerente com `latex/secoes/` (conferido por amostragem na rev. 1). |
| `docs/CONTEXTO_PROJETO.md` | Revisão de 20/10/2026. Atrás do TR-01 nos pontos listados na Seção 7. |
| WeAct (`docs/referencias/WeActStudio_ESP32-C6-MINI/`) | Esquemático (o arquivo foi movido para esta pasta e é idêntico ao anterior), contorno `ESP32C6-MINI Board Shape 外形.pdf` e modelo 3D `3D.step`. **As fotos mencionadas não foram encontradas no repositório.** |
| ESP32-C6 | Os arquivos adicionados eram versões **preliminares**: datasheet v0.5 e TRM v0.3, ambos de 2023. Movi-os para `datasheets/ESP32-C6/_obsoletos/` e baixei as atuais da Espressif: **datasheet v1.5** (a mesma versão citada no TR-01) e **TRM v1.2**. Mantive o Hardware Design Guidelines v1.0, porque a versão atual só existe em HTML. |
| Componentes | Baixados para `datasheets/` (lista na Seção 5). |

**Arquivos em `datasheets/`:**
- `ESP32-C6/esp32-c6_datasheet_en_v1.5.pdf`, `esp32-c6_technical_reference_manual_en_v1.2.pdf`, `esp32-c6_hardware_design_guidelines_en_v1.0.pdf`
- `SCT-013-000_YHDC.pdf`
- `SCT-013_familia_YHDC.pdf`: folha da família SCT-013 (todos os modelos, desenho do plugue, esquema com TVS). Adicionada em 29/10/2026.
- `SCT013-0333V_YHDC.pdf`: versão de saída 0,333 V (outro produto; só consulta). Adicionada em 29/10/2026.
- `MCP6001-2-4_Microchip_DS20001733L.pdf`
- `SN74LVC1G66_TI_SCES323R.pdf`
- `BAT85S_Vishay_85513.pdf`
- `1N5817-1N5819_Vishay_88525.pdf`
- `P6KE6.8A-P6KE540A_Vishay_88369.pdf`
- `MF-R_Bourns.pdf`
- `BLM21P_Murata_copia2011.pdf`: cópia de 2011 hospedada por terceiros; não achei o PDF atual da Murata.
- `SJ1-352XN_SameSky.pdf`
- `B3F_Omron.pdf`
- `Mini560/Mini560_5V_GogoTronics_testes.pdf` e `.html`: **não existe datasheet oficial** do módulo. O relatório de testes de um vendedor é a única fonte citável. A folha de outro vendedor (DE077–DE080, que diz entrada de 7 a 32 V) não pôde ser baixada; o domínio não resolveu.

**Sem datasheet nesta etapa:** o eletrolítico bipolar de 22 µF, o eletrolítico de 100 µF, o borne, as barras de pinos e os resistores e capacitores 0805 do kit. São peças genéricas; os limites delas serão conferidos na etapa 4 com a peça comprada.

---

## 2. WeAct ESP32-C6-Mini: dados mecânicos

| Dado | Valor | Fonte |
|---|---|---|
| Contorno | 45,087 × 20,597 mm | `Board Shape` p.1 (cotas) |
| Barras | 2 × 15 pinos, passo 2,54 mm | `3D.step` (furos em x = 64,288…99,848 mm) |
| Distância entre filas (centro a centro) | **17,73 mm**, não 17,78 mm (0,7") | `3D.step`: y = −95,80 e −113,53 mm |
| Furo da WeAct | Ø 0,965 mm (raio 0,4826 mm) | `3D.step` |
| 1º furo (GND) até a borda do lado da USB | ≈ 1,7 mm | `Board Shape` p.1, medido na imagem (±0,1 mm) |
| Último furo (IO0/IO23) até a borda do lado da antena | ≈ 7,8 mm | idem |
| Faixa sem cobre da antena (na própria WeAct) | ≈ 3,9 mm a partir da borda da antena | `Board Shape` p.2 |
| USB-C | Na extremidade oposta à antena (lado dos pinos GND/5V/3V3) | `Board Shape` p.1 |

O PDF de contorno é impresso com escala de 0,9939. Nele o passo aparece como 2,524 mm, então as posições
dos furos vêm do STEP.

**Consequência para a PCB:**
- O footprint das barras fêmea é 2 × 1×15 a 17,73 mm.
- A ponta da antena fica para fora da borda da placa ou sobre uma área sem cobre nas duas faces (RR-06).
- A USB-C precisa ficar acessível na outra ponta.

---

## 3. PA-01 (U4 da WeAct): medição

Medição do usuário: **≈ 5,1 V dos dois lados do jumper de solda aberto**, com a USB ligada. A queda VBUS → 5V é
≈ 0 V. Pelo critério do PA-01, isso **não é um diodo comum**, que daria 0,2 a 0,4 V. O U4 pode ser uma ligação
direta ou uma chave ativa (tem pino GND), que pode ou não bloquear corrente reversa.

**Teste que falta (seguro, sem PC):**
1. Desligar o cabo USB.
2. Aplicar 5 V no pino 5V da WeAct (fonte de bancada com limite de 100 mA).
3. Medir a tensão no lado VBUS do jumper de solda.
   - ≈ 0 V: o U4 bloqueia o retorno, e o RS-04 se resolve.
   - ≈ 5 V: o U4 conduz ao contrário. O jumper EXT continua obrigatório (aberto sempre que a USB estiver num PC).

**Até esse teste:** o jumper EXT e o 1N5819 de saída ficam no projeto como estão (RS-04).

---

## 4. Decisões K1 a K10

### K1. Barras da WeAct — **Decidida**
Barras fêmea **1×15**, a 17,73 mm (Seção 2).

### K4. Burden e faixa do ADC — **Decidida: 150 Ω** (aprovada pelo usuário)
- A faixa útil do ADC a 12 dB (ATTEN3) é de **0 a 3300 mV, com erro total de ±40 mV** (datasheet v1.5, Tab. 5-6, p.66).
- O fundo de escala vem da referência interna; o Vmid vem do 3V3A (= 3V3A/2).

Com 180 Ω e fator de crista 1,8 a 10 A: V_pico = 1,8 × 10 × 180/2000 = 1,620 V.

| 3V3A | Vmid | Máx. (burden +1 %) | Mín. |
|---|---|---|---|
| 3,20 V | 1,600 V | 3,236 V | **−0,036 V (satura)** |
| 3,30 V | 1,650 V | 3,286 V | 0,014 V |
| 3,40 V | 1,700 V | 3,336 V | 0,064 V |

Não há margem para o erro de ±40 mV nem para a tolerância do 3V3A, então o critério do RI-01 (códigos de 1 a
4094) não é garantido.

**Decisão: burden de 150 Ω, 1 %.**
- V_pico = 1,8 × 10 × 150/2000 = **1,350 V**, faixa de 0,300 a 3,000 V (≈ 300 mV de margem em cada lado).
- Com o 3V3A entre 3,2 e 3,4 V: de 0,236 a 3,064 V.
- Senoide de 10 A RMS: 10·√2·150/2000 = 1,061 V de pico, ou **2,12 Vpp**.
- K = 2000/150 = **13,33 A/V**.
- Resolução: (3300/4095 mV)/150 Ω × 2000 = 10,7 mA de primário por LSB (antes 8,95). Irrelevante diante da tolerância de 10 %.

### K2. Corte do acoplamento CA (RI-03) — **Decidida**
- Troca de C_in de 10 µF X7R por um **eletrolítico bipolar (NP) de 22 µF / 50 V**, THT.
  - Um NP não sofre perda de capacitância com a polarização CC, como o X7R.
  - Aceita ±10 V somados aos 1,65 V de Vmid.
- Com a nova topologia do K3 (R_g = 50 Ω, R_in = 1 kΩ, R_b = 10 kΩ):
  - SW fechada: f_c = 1/(2π · 11,05 kΩ · 22 µF) = **0,655 Hz**.
  - Com C −20 %: 0,818 Hz. Margem de 2× sobre 1,6 Hz.
  - SW aberta: f_c = 1/(2π · 22,05 kΩ · 22 µF) = 0,328 Hz.

### K3. Proteção da entrada do gerador a ±10 V (RS-05) — **Decidida**
Topologia nova:

```text
GEN ─ R_in 1 kΩ ─ C_in 22 µF NP ─ X ─┬─ R_s (10 kΩ + 1 kΩ = 11 kΩ) ─┬─ B ─ R_p 10 kΩ ─ MCP6002-B (+) ─ BUS_TESTE
                                     │                               │
                                     └──── SW (SN74LVC1G66) ─────────┤
                     BAT85S ×2 em X (para 3V3A e GND)                ├─ R_b 10 kΩ ─ VMID
                                                                     └─ BAT85S ×2 em B (para 3V3A e GND)
```

- **R_in** limita a corrente de grampeamento. Sem ele, só a saída do gerador limitaria.
- **Grampeamento em X** protege o terminal da chave que ficava solto com SW aberta.
- **R_s = R_in + R_b** mantém o degrau exato: a razão de ganhos é 1 + R_s/(R_g + R_in + R_b).
  - Ganho com SW aberta: 10/22,05 = 0,4535.
  - Ganho com SW fechada: 10/11,05 = 0,9050.
  - Razão 1,9955, ou **+99,5 %** (o RF-15 pede +100 % ± 10 %).
- **R_p** limita a corrente na entrada do MCP6002. O limite é de ±2 mA e VSS − 1 V a VDD + 1 V (DS20001733L, p.3).

Pior caso, +10 V de pico no GEN:
- X sem grampeamento iria a 1,65 + 10 = 11,65 V.
- I = (11,65 − 3,3 − 0,4)/1,05 kΩ = **7,6 mA**.
- Vf do BAT85S ≤ 0,39 V nessa corrente (máx. 0,40 V a 10 mA; BAT85S, p.1).
- V_X ≤ 3,69 V. O limite do SN74LVC1G66 é **VCC + 0,5 = 3,8 V**, com ±50 mA nos diodos de E/S (SCES323R, Tab. 5.1, p.5).
- O lado negativo é simétrico: V_X ≥ −0,39 V, e o limite é −0,5 V.
- Dissipação em R_in: (7,6 mA)² · 1 kΩ / 2 = 29 mW, abaixo dos 125 mW de um 0805.

Os 7,6 mA de grampeamento entram no 3V3A, que é ligado ao 3V3 pela ferrite. O ESP32-C6 consome mais que isso
em operação, então o 3V3 não sobe. A conta completa fica para a etapa 4.

- O SN74LVC1G66 é alimentado pelo **3V3A**, o mesmo trilho dos grampos.
- Nova escala do barramento: com SW fechada, 2,12 Vpp no barramento (10 A RMS) exigem 2,34 Vpp no gerador.

### K5. Grampeamento dos canais × limite de 3,6 V — **Decidida**
- **Resistor série de 4,7 kΩ + 4,7 nF C0G** no lugar de 1 kΩ + 22 nF.
  - f_c = 1/(2π · 4,7 kΩ · 4,7 nF) = **7205 Hz** (antes 7234 Hz).
  - Atenuação em 600 Hz: 0,345 %.
- O limite no pino é VIH máx. = VDD + 0,3 V = 3,6 V (datasheet v1.5, Tab. 5-4, p.65), que bate com o RS-05.
- **Caso de projeto de sobrecorrente: 20 A RMS no primário (2× o fundo de escala)**, aprovado pelo usuário.

| Primário | Nó do burden | 1 kΩ: corrente / pino | 4,7 kΩ: corrente / pino |
|---|---|---|---|
| 20 A | 3,77 V | 0,21 mA / 3,565 V | **0,05 mA / 3,540 V** |
| 100 A (nominal do SCT) | 12,26 V | 8,6 mA / 3,695 V | 1,8 mA / 3,641 V |

Premissas da tabela: 3V3A = 3,3 V; Vf máximo do BAT85S, interpolado entre 0,24 V a 0,1 mA, 0,32 V a 1 mA e
0,40 V a 10 mA (BAT85S, p.1).

- Até 20 A o pino fica dentro do limite, com folga.
- A 100 A ele passaria 41 mV no Vf máximo do datasheet. Isso fica como **risco residual**, com a regra de procedimento: **não passar de 20 A no primário**.
- Erro de carga do ADC (capacitor de amostragem contra 4,7 nF): conferir na etapa 4.

### K6. Log — **Decidida (sugestão do usuário)**
- **Log pela USB Serial/JTAG** do ESP32-C6, nos GPIO12/13 ligados à USB-C da WeAct (datasheet v1.5, p.25). Não precisa de hardware.
- **J8 opcional (1×3: GPIO16 = U0TXD, GPIO17 = U0RXD, GND)** como alternativa barata (datasheet v1.5, Tab. 2-2 e IO MUX).
- Consequências:
  - Muda o texto do RI-05 e da §6.3.5.
  - Com o log ligado num PC, a placa fica aterrada pelo PC e alimentada pela USB. O jumper EXT fica aberto até o teste do PA-01.

### K7. Pontos de teste — **Decidida**
- **Laços de fio** para as garras: GEN e GND.
- **Pinos de 1 via** em BUS_TESTE, VMID, 3V3A, ADC_A, ADC_B, ADC_C e GND (2 pinos, perto dos sinais analógicos).
- J7 (GPIO21/22/23/GND) continua como está.

### K8. Faixa trocável só pelo burden (RA-05) — **Decidida**
- Novo parâmetro remoto **`rBurdenOhm`** (proposta: de 10 a 1000 Ω; inicial 150), com K = 2000/`rBurdenOhm` na eq. (c4).
- Assim, trocar o burden não exige reprogramar. Mudança no TR-01 (Seção 7).

### K9. Pinos de strapping — **Decidida**
- São **GPIO4, 5, 8, 9 e 15** (datasheet v1.5, p.25 e Seção 3).
- O GPIO8 já tem pull-up de 10 kΩ e o WS2812 na própria WeAct. A placa **não liga nada** no GPIO8 nem nos outros pinos de strapping.

### K10. Pull-down do GPIO23 (novo) — **Decidida: 4,7 kΩ** (aprovada pelo usuário)
- O GPIO23 (pino 28 do QFN32, SDIO_DATA3) tem **pull-up interno ativo durante o reset** (datasheet v1.5, Tab. 2-2, p.17), de 45 kΩ típico (Tab. 5-4, p.65).
- Com o pull-down de 100 kΩ do CONTEXTO, o controle do SN74LVC1G66 fica em 3,3 × 100/145 = **2,28 V**.
  - Isso está entre VIL máx. = 0,3·VCC = 0,99 V e VIH mín. = 0,7·VCC = 2,31 V (SCES323R, p.6): **estado indefinido no boot**.
- **Decisão: pull-down de 4,7 kΩ.** Dá 0,31 V com 45 kΩ e 0,79 V mesmo que o pull-up fosse de 15 kΩ.
- Com o GPIO em nível alto, gasta 3,3/4,7 kΩ = 0,7 mA.

---

## 5. Peças escolhidas (preliminar; a BOM final é da etapa 4)

| Função | Peça | Encapsulamento | Datasheet |
|---|---|---|---|
| Buffers Vmid e barramento | MCP6002-I/SN | SOIC-8 | Microchip DS20001733L |
| Chave do degrau | SN74LVC1G66DBVR (alt.: 74LVC1G66GV, Nexperia) | SOT-23-5 | TI SCES323R |
| Grampeamento (6 + 2 + 2 = **10**) | BAT85S (alt.: BAT85, Nexperia, DO-34) | DO-35 THT | Vishay 85513 |
| Polaridade / "OU" | 1N5819 | DO-41 THT | Vishay 88525 |
| TVS | P6KE22A (unidirecional) | DO-15 THT | Vishay 88369 |
| PTC | Bourns MF-R050 (0,5 A hold / 1,0 A trip / 60 V) | radial 5,1 mm | Bourns MF-R |
| Conversor | Mini560 5 V (entrada testada de 7 a 20 V) | módulo | Gogo:Tronics |
| Ferrite 3V3A | Murata BLM21PG221SN1D (220 Ω @ 100 MHz, 2 A) | 0805 | Murata BLM21P |
| C_in | Eletrolítico bipolar (NP) 22 µF / 50 V | radial THT | genérico |
| C de entrada | Eletrolítico 100 µF / 25 V | radial THT | genérico |
| Jack do SCT | Same Sky SJ1-3523N (estéreo, 3 contatos) | THT | SJ1-352XN |
| Botão | Omron B3F-1000 ou 6×6 equivalente | THT | Omron B3F |
| Borne | 2 vias, passo 5,08 mm (KF301/KRE) | THT | genérico |
| Barras | Fêmea 1×15 (×2); macho 1×3 (×3) e 1×2 + shunts; macho 1×4 (J7); 1×3 (J8) | 2,54 mm | genérico |
| R e C 0805 | Do kit do usuário: 150 Ω, 4,7 kΩ, 10 kΩ, 1 kΩ, 100 Ω, 0 Ω, 4,7 nF, 100 nF, 10 µF | 0805 | — |

**Disponibilidade no Brasil:**
- As buscas só retornaram distribuidores internacionais (Digi-Key, LCSC, Arrow, RS, Farnell). **Não consegui confirmar estoque em lojas brasileiras.**
- Os CIs (MCP6002, SN74LVC1G66) e a ferrite são vendidos por Mouser, Digi-Key e LCSC, que enviam ao Brasil.
- As peças genéricas (BAT85, 1N5819, P6KE22A, PTC 0,5 A, Mini560, jack P2, borne KRE, botão 6×6, barras) costumam estar em lojas e marketplaces nacionais. Se o modelo exato não aparecer, a etapa 4 confere o substituto.

**SCT-013-000:**
- O `SCT-013-000_YHDC.pdf` diz "Φ3.5 3-core plug", mas **não diz quais contatos levam o secundário**.
- **Atualização (29/10/2026), pela `SCT-013_familia_YHDC.pdf` (p.1):**
  - Pinagem: o desenho do plugue indica, do corpo para a ponta, "L Output", "Vacancy" e "K Output". O secundário
    fica entre a **ponta (K) e o corpo (L)**, e o **anel fica vazio**. Bate com o esquemático (J1–J3: T = secundário,
    S = VMID). Ainda conferir por continuidade no sensor comprado, porque o desenho é pequeno.
  - Com isso, os R18–R20 (0 Ω DNP do anel) foram **retirados** da folha em 01/11/2026 (decisão do usuário); o anel
    de J1–J3 recebe marcador de não conexão. Se a continuidade mostrar outra pinagem, o anel é ligado por fio.
  - Proteção interna: o modelo de saída em corrente tem um **TVS entre K e L** ("current output type built-in
    protective diode"). A tensão do TVS não é informada. **Manter a regra** de não desplugar o P2 com carga.
  - Janela: **13 mm × 13 mm** (limita o número de voltas do condutor nos ensaios; depende do diâmetro externo do fio).
  - Rigidez dielétrica (carcaça × saída): **1000 V CA/1 min** nesta folha; 6000 V CA/1 min no `SCT-013-000_YHDC.pdf`.
    Citar o valor menor.
  - Modelos de saída em tensão (SCT-013-005 a -060 e -000V, "0-1V", com resistor interno): a folha não diz se 1 V é
    RMS ou pico, nem o valor do resistor. Usar um deles exigiria retirar R1–R3 e mudaria RI-01, RS-02 e RA-05.
    **Mantido o SCT-013-000**; trocar de modelo seria decisão do usuário.
- A não linearidade de ±3 % vale de 10 a 120 % da corrente nominal (confirmado na `SCT-013_familia_YHDC.pdf`), ou
  seja, de 10 a 120 A no SCT-013-000. Toda a faixa do projeto (0 a 10 A) fica **abaixo da região especificada**;
  a calibração (VT-09) cobre isso, dentro da tolerância de 10 % do RMS.

---

## 6. Regras de fabricação assumidas (CNC a laser) — **premissas a confirmar antes do layout (etapa 5)**

| Item | Valor assumido |
|---|---|
| Placa | FR-4 1,6 mm, cobre de 35 µm nas 2 faces, sem furo metalizado, sem máscara |
| Trilha | 0,5 mm (sinal); 0,3 mm mínimo só na saída do SOT-23-5/SOIC-8; 1,0 mm (3V3/5V); 1,2 mm (entrada externa) |
| Isolação | 0,4 mm padrão; 0,3 mm mínimo local; 0,5 mm do plano de GND |
| Furos | 0,8 mm (BAT85S); 1,0 mm (barras, 1N5819); 1,1 mm (P6KE22A); 1,3 mm (borne, jack, PTC, laços) |
| Anel | ≥ 0,6 mm (pad = furo + 1,2 mm), porque a solda é de um lado só |
| Via | Furo de 0,8 mm, pad de 1,6 mm, fio de 0,6 mm soldado nas 2 faces; nenhuma sob componente |
| Alinhamento entre faces | ±0,2 mm |
| Serigrafia | Texto em cobre na face superior onde houver espaço; a camada de serigrafia do KiCad fica como documentação |

---

## 7. Mudanças a apontar no TR-01 e no CONTEXTO (não editados)

| Documento / item | Mudança | Origem |
|---|---|---|
| TR-01 RI-01; CONTEXTO §6.3.1 | Burden 180 → **150 Ω**; excursão 1,65 ± 1,06 V (senoide de 10 A), ± 1,35 V (FC 1,8) | K4 |
| TR-01 eq. (c4), Tab. de parâmetros, RP-01; CONTEXTO §8.3 | K = 2000/`rBurdenOhm`; novo parâmetro `rBurdenOhm` | K8 |
| TR-01 RI-03; CONTEXTO §6.2 e §6.3.1 | Escala nominal do barramento 2,5 Vpp → **2,12 Vpp ↔ 10 A RMS** (2,5 Vpp passa a valer 11,8 A) | K4 |
| TR-01 RR-04; CONTEXTO §6.3.3 | RC 1 kΩ/22 nF → **4,7 kΩ/4,7 nF C0G** | K5 |
| CONTEXTO §6.3.2 e §6.3.7 | R_in 1 kΩ, grampeamento em X, R_s 11 kΩ, R_p 10 kΩ, C_in 22 µF NP, BAT85S ×10, pull-down de 4,7 kΩ | K2, K3, K10 |
| TR-01 RR-05; CONTEXTO §6.3.5 | Strapping: GPIO4, 5, **8**, 9, 15 | K9 |
| TR-01 RI-05; CONTEXTO §6.3.5 | Log pela USB Serial/JTAG; GPIO16/17 só no J8 opcional | K6 |
| CONTEXTO §6.3.7 | J5/J6 1×15; TPs; J8 | K1, K6, K7 |
| TR-01 Apêndice de premissas | Nova premissa: sobrecorrente de projeto de 20 A RMS no primário | K5 |
| CONTEXTO §12 / TR-01 PA-01 | Queda VBUS→5V ≈ 0 V medida; falta o teste reverso | Seção 3 |
| `CLAUDE.md` (raiz) | Caminho do esquemático: `docs/referencias/WeActStudio_ESP32-C6-MINI/ESP32_C6_MINI_Sch.pdf` | arquivos movidos |
| CONTEXTO §6.3.1 (Segurança) | O datasheet confirma um TVS interno no SCT-013-000, sem tensão especificada; manter o procedimento de não desplugar com carga, citando `SCT-013_familia_YHDC.pdf` | Seção 5 (SCT-013-000) |
| CONTEXTO §6.3.3; TR-01 RI-01 | Pinagem do P2 pela folha da família: secundário em ponta e corpo, anel vazio | Seção 5 (SCT-013-000) |
| CONTEXTO §6.2 | Janela do SCT de 13 × 13 mm para as voltas adicionais; faixa de 0–10 A abaixo da região de linearidade especificada (10–120 A) | Seção 5 (SCT-013-000) |
| TR-01 RF-02 e texto da eq. (c3); CONTEXTO §5.4, §6.3.4, §6.3.5 e §6.3.7 | Canal Vmid no GPIO3 (R10, R11, C7) **retirado** em 01/11/2026 (decisão do usuário): offset só pela média móvel exponencial com τ ≥ 1 s; GPIO3 sem uso; taxa agregada fica em 46.080 amostras/s (some a opção de 61.440) | Decisão de 01/11/2026 |
| CONTEXTO §6.3.7 | Sem pinos de teste além de TP1 (GEN) e TP3 (BUS_TESTE): medir em pads e terminais (ex.: terminais THT dos BAT85S para ADC_x e 3V3A, corpo do jack para VMID) | Ajustes de 27/10/2026 |
| TR-01 RS-03, RS-04, §3 (descrição geral), Tab. de rastreabilidade; CONTEXTO §6.3.6, §12 | Entrada externa 9–18 V (J4, PTC, 1N5819, P6KE22A, 100 µF, Mini560, jumper EXT) **retirada**: alimentação só pela USB-C da WeAct. RS-03 e RS-04 deixam de se aplicar (sem entrada externa nem retorno para a USB) | Decisão de 26/11/2026 |
| TR-01 RI-04, VT-04/VT-05; CONTEXTO §6.3.5, §6.3.7 | Conector J7 **retirado**: GPIO21, GPIO22 e GPIO23 medidos direto nos pinos da WeAct (o firmware não muda). A garra de terra do gerador fica sem ponto dedicado | Decisão de 26/11/2026 |
| TR-01 RI-05; CONTEXTO §6.3.7 | J8 (UART opcional) **retirado**: log e comunicação serial só pela USB Serial/JTAG | Decisão de 26/11/2026 |

---

## 8. Pendências do usuário

1. ~~K4, K10 e o caso de sobrecorrente de 20 A~~: aprovados.
2. ~~Formato do esquemático (etapa 2)~~: **instruções para desenhar no KiCad** (netlist folha a folha), escolhido pelo usuário.
3. Fazer o **teste reverso do U4** (Seção 3) quando possível. Não bloqueia o esquemático.
4. Informar a **tolerância dos resistores do kit** (1 % ou 5 %; o burden pede 1 %) e se o kit tem **4,7 nF C0G/NP0** e qual a tensão nominal dos 10 µF.
5. Quando o SCT chegar: confirmar por continuidade que o secundário está na ponta e no corpo do P2, com o anel
   vazio (como indica a `SCT-013_familia_YHDC.pdf`).
6. Quando medir o 2C53P: dizer se os 3,0 V do gerador são de pico ou pico a pico, e a impedância de saída.
