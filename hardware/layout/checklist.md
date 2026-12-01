# Layout – Etapa 3: checklist final

**27/11/2026**, revisado em **01/12/2026** (Seção 8). Placa `hardware/modulo1/sctr_mod1.kicad_pcb`. Imagens:
`roteamento.png` (cobre) e `serigrafia.png` (documentação). Etapas anteriores: `posicionamento.md` e `roteamento.md`.

## 1. ERC, DRC e paridade

| Conferência | Resultado |
|---|---|
| `kicad-cli sch erc --severity-all` | **0 violações** |
| `kicad-cli pcb drc --schematic-parity` – ligações abertas | **0** |
| Paridade com o esquemático | **0** |
| Trilhas e vias | só B.Cu, todas de 0,5 mm, **nenhuma via** |
| Isolação | **0 violações**. Os pads a 2,54 mm (U3, JP1–JP3, TP3) passaram a 2,1 mm (decisão do usuário, 27/11/2026): 2,54 − 2,1 = 0,44 mm entre pads, com anel de 0,55 mm (`hardware/layout/pads_barras.py`) |
| Serigrafia | **0 avisos** (01/12/2026, Seção 8). Eram 133, de desenhos dos footprints e de referências. A serigrafia é só documentação: a CNC não grava |

## 2. Footprints × datasheets

Regra dos furos: furo ≥ maior dimensão do terminal + 0,2 mm, anel ≥ 0,6 mm (furo + 1,2 mm).

| Ref. | Footprint | Furo / pad | Terminal e passo (fonte) | Situação |
|---|---|---|---|---|
| R1–R9, R12–R17, R21 | `R_Axial_DIN0207…P10.16mm…_CNC` | 0,8 / 2,0 | MFR-25: Ø 0,55 ± 0,05; corpo 6,3 ± 0,5 × Ø 2,4 ± 0,2 (`Yageo_MFR.pdf`, tabela de dimensões) | OK |
| D1–D8, D12, D13 | `D_DO-35…P7.62mm…_CNC` | 0,8 / 2,0 | BAT85S: Ø 0,6 máx.; corpo 3,9 máx. (`BAT85S_Vishay_85513.pdf`, desenho DO-35) | OK |
| D14 | idem | 0,8 / 2,0 | 1N4148: Ø 0,55 máx. (`1N4148_Vishay_81857.pdf`, desenho DO-35) | OK |
| U1 | `DIP-8_W7.62mm_CNC` | 0,8 / 2,0 | PDIP-8: b 0,014–0,022″ (0,36–0,56 mm); e = 0,100″; fileiras a 0,300″ (`MCP6001-2-4…DS20001733L.pdf`, desenho 8-Lead PDIP) | OK |
| Q1 | `TO-92_Inline_Wide_CNC` (passo 2,54) | 0,8 / 2,0 | 2N3904: D 0,407–0,533; **passo G de 1,15–1,39 mm no terminal reto e de 2,40–2,80 mm no terminal dobrado** (`2N3903_2N3904_onsemi.pdf`, Case 29-11) | **Atenção**: comprar a versão com terminal dobrado (embalagem ammo pack, ex.: 2N3904RLRMG) ou abrir os terminais à mão |
| C1–C3 | `C_Rect_L5.08mm_W3.18mm_P2.54mm_KEMET_C320_CNC` | 0,8 / 2,0 | C320: passo 0,100″ (2,54); L 5,08 × A 5,84 × E 3,18; terminal 0,51 (`KEMET…C1049.pdf` p.3) | OK. Embaixo da WeAct (5,84 mm de altura); se não couber sob a barra fêmea, montar deitado (usuário) |
| C4, C10 | `C_Rect_L5.5mm_W3.5mm_P2.50mm_TDK_FG16_CNC` | 0,8 / 2,0 | FG16: passo 2,5; L 5,5 × E 3,5 máx. (página do produto TDK) | **Sem PDF em `datasheets/`**: o servidor da TDK bloqueia download por script. Baixar pelo navegador para citar página |
| C5, C6, C11 | `C_Rect_L4.0mm_W2.5mm_P2.50mm_CNC` | 0,8 / 2,0 | FG18: passo 2,5; 4,0 × 5,5 × 2,5 (página do produto TDK) | idem |
| C8 | `C_Radial_D6.3mm_H11.0mm_P2.50mm_CNC` | 0,8 / 2,0 | Eletrolítico bipolar genérico, Ø 6,3 × 11 mm | **Peça genérica, sem datasheet**: conferir passo e diâmetro na peça comprada |
| FB1 | `Ferrite_Axial_FairRite_2743009112_P20.32mm_CNC` | 0,8 / 2,0 | Fio #22 (Ø ≈ 0,64); corpo Ø 3,5 × 13,8 (`Fair-Rite_2743009112.pdf` p.1; o PDF é imagem, os valores vêm de `tht_etapa1_pecas.md`) | OK (folga de 0,16 mm no furo) |
| K1 | `Relay_SPST_Metaltex_SH_SIL_CNC` | 0,8 / 2,0 | SIP 20 × 5 × 7,5; pinos 1/3/5/7 a 5,08; terminal 0,5 × 0,25 (`Metaltex_SH_rele_reed.pdf`; PDF em imagem, conferido na etapa THT) | OK |
| SW1 | `SW_PUSH_6mm_CNC` | 1,1 / 2,3 | B3F: 6,5 × 4,5 mm entre terminais (`B3F_Omron.pdf`, desenho; o mesmo do footprint padrão do KiCad) | OK |
| J1–J3 | `Jack_3.5mm_CUI_SJ1-3523N_Horizontal_CNC` | 1,3 / 2,5 + guias de 1,2 sem cobre | Terminais 1,0 × 0,2 (diagonal 1,02); S a 3,5 mm da frente do corpo; guias Ø 0,90 (`SJ1-352XN_SameSky.pdf` p.2) | OK; entalhe na borda para o bico |
| JP1–JP3, TP3 | `PinHeader_1x0N_P2.54mm_Vertical_CNC` | 1,0 / 2,1 | Barra genérica, pino quadrado de 0,64 mm (diagonal 0,91) | OK; anel de 0,55 mm e 0,44 mm entre pads |
| U3 | `WeAct_ESP32-C6-Mini` | 1,0 / 2,1 | Barras fêmea 1 × 15, filas a 17,73 mm (`docs/referencias/WeActStudio_ESP32-C6-MINI/3D.step`) | OK; anel de 0,55 mm e 0,44 mm entre pads |
| TP1 | `TestPoint_Loop_D3.80mm_Drill2.0mm` | 2,0 / 3,6 | Laço de fio genérico | Furo de 2,0 mm aceito pelo usuário |
| H1–H4 | `MountingHole_2.7mm_M2.5_Pad` | 2,7 / 5,4 | Parafuso M2.5 | Decisão do usuário |

## 3. Serigrafia (`hardware/layout/serigrafia.py`; só documentação)

- **A / B / C** no corpo de J1 / J2 / J3 (J1 → ADC_A/GPIO0, J2 → ADC_B/GPIO1, J3 → ADC_C/GPIO2).
- **SCT** (pinos 1–2) e **GER** (pinos 2–3) ao lado de cada jumper JP1–JP3.
- **GEN** junto do TP1.
- **GND (garra)** na borda esquerda, onde o plano de GND chega à borda. A garra morde a borda e encosta no cobre de
  baixo. Alternativa: o parafuso do H3, que tem pad de GND.
- **NÃO DESCONECTAR / SCT COM CARGA** na área livre à esquerda da WeAct.
- **Lucas Lofrano / 12221ECP007** (autor e matrícula, pedido do usuário em 01/12/2026), em duas linhas de 1,2 mm na
  área sem cobre ao lado da antena, entre o H1 e o aviso acima.

## 4. RR-06 → layout → como verificar

| Item do RR-06 | Na placa | Verificação |
|---|---|---|
| Face única, cobre só em B.Cu | Nenhuma trilha nem zona em F.Cu; área de regra `Face_unica_F.Cu` + `sctr_mod1.kicad_dru` | DRC (regras de face única) |
| Só THT, corpo em cima | 54 footprints THT em F | Inspeção |
| Furos de 0,8–1,3 mm e anel ≥ 0,6 mm | 0,8 / 1,0 / 1,1 / 1,3 com anel de 0,6, **exceto as barras a 2,54 mm (anel de 0,55)**. **Fora da faixa**: 1,2 (guias do jack, sem cobre), 2,0 (TP1) e 2,7 (furos M2.5) | Seção 2 |
| Plano de GND em B.Cu | Zona GND_B, um pedaço só com os 27 pads de GND; ligação sólida. Desde o roteamento de 01/12/2026 não há trilha de GND: o plano faz todas as ligações | DRC: 0 abertos; `roteamento/ilhas_gnd.py` |
| Sem cobre sob a antena | Zona da antena do footprint (B.Cu e F.Cu) + área sem cobre ao lado dela (x 106,5–121,9; y 50–77,5) | DRC e inspeção |

## 5. Pendências (decisão do usuário)

1. ~~Altura do corpo da barra fêmea~~: o usuário decidiu manter C1–C3 embaixo da WeAct; se não couberem, eles são
   montados deitados (27/11/2026).
2. **2N3904**: terminal dobrado (passo de 2,54) ou abrir os terminais.
3. **Catálogo TDK (FG16/FG18)**: baixar pelo navegador e salvar em `datasheets/`.
4. **Garra de GND**: borda esquerda (marcada) ou parafuso do H3.

## 6. Mudanças a apontar (não editadas)

| Documento / item | Mudança proposta |
|---|---|
| TR-01 **RR-06** | Acrescentar: trilha mínima de 0,5 mm e isolação mínima de 0,4 mm (CNC, usuário 27/11/2026); **sem vias**; entalhes na borda para o bico dos jacks (cortados à mão); área sem cobre ao lado da antena. Corrigir a faixa de furos: guias do jack de 1,2 mm (sem cobre), TP1 de 2,0 mm e furos M2.5 de 2,7 mm. Anel de 0,55 mm (pad de 2,1 mm) nas barras a 2,54 mm, para manter 0,44 mm entre pads |
| TR-01 **rastreabilidade (RR-06)** | Verificação: DRC sem erros (exceto os aceitos) e paridade 0, citando `hardware/layout/checklist.md` |
| CONTEXTO **§6.3.8** | "Minimizar vias, que serão feitas manualmente" → **sem vias**. Tirar a menção ao **Mini560** (retirado em 26/11/2026). Acrescentar: placa 80 × 80 mm com 4 furos M2.5; trilha 0,5 / isolação 0,4; entalhes dos jacks; área sem cobre ao lado da antena; plano de GND com ligação sólida |
| CONTEXTO **§5 / testes com gerador** | Ponto da garra de GND do gerador: borda esquerda da placa (plano exposto) ou parafuso do H3; TP1 (GEN) no centro da placa; TP3 (BUS_TESTE) embaixo do U1 |
| `hardware/CLAUDE.md` | "Restrições de fabricação": trilha 0,5 / isolação 0,4 confirmadas, sem vias, todas as redes a 0,5 mm; anel ≥ 0,6 mm, exceto nas barras a 2,54 mm (pad 2,1 / anel 0,55). "Estado atual": etapas 1–3 do layout, scripts em `hardware/layout/` e o Freerouting 2.5.0 (fora do repositório) |

## 7. Arquivos de fabricação

`hardware/fab/` (gerado por `hardware/fab/gera_fab.sh`; detalhes em `hardware/fab/README.md`): Gerber de B.Cu, contorno
e serigrafia; furação Excellon com mapa; cobre 1:1 em PDF/SVG (vista de cima e espelhado); desenho de montagem; BOM
em CSV e interativa.

## 8. Revisão de 01/12/2026 (roteamento do usuário, commit `9597fb0`)

O usuário destravou e refez parte das trilhas no KiCad. Depois disso o DRC mostrava 1 ligação aberta e os mesmos
133 avisos de serigrafia de antes (já existiam no master anterior; não vieram do novo roteamento).

**Ligação aberta: ilha do plano de GND.** O novo roteamento não tem trilhas de GND. A região entre U1, JP1–JP3 e K1,
com o emissor do Q1 (Q1.1) e o R14.2, ficou cercada por trilhas de outras redes e separada do resto do plano. O
plano só passa num vão de 0,5 + 0,5 + 0,5 = 1,5 mm (isolação, largura mínima, isolação). Dois vãos estavam quase lá;
as trilhas que os fechavam foram afastadas (`hardware/layout/liga_gnd.py`):

| Trilha | Mudança | Vão antes → depois |
|---|---|---|
| SEL_C (R6.2 → JP3.2) | trecho horizontal de y = 107,2 para 107,6 (mesma diagonal de 45° no fim) | R15.2 (borda em 105,6) até a trilha: 107,2 − 0,25 − 105,6 = 1,35 mm → 107,6 − 0,25 − 105,6 = **1,75 mm** |
| Coletor do Q1 (Q1.3 → D14.2/K1.5) | trecho horizontal de y = 89,6 para 88,6, saindo do Q1.3 em 45° | trilha até o K1.7 (borda em 91,0): 91,0 − (89,6 + 0,25) = 1,15 mm → 91,0 − (88,6 + 0,25) = **2,15 mm** |

Resultado: um pedaço só com os 27 pads de GND (`roteamento/ilhas_gnd.py`), DRC com 0 ligações abertas.

**Serigrafia.**
- `hardware/lib/gera_footprints_tht.py` passou a recortar cada traço da F.SilkS a 0,1 mm da borda dos pads
  aumentados (resistores, DO-35, C_Rect 4 × 2,5 e jack). Também manda o bico do jack (fora da placa, no entalhe)
  para Dwgs.User e tira o "K" da serigrafia do DO-35; o catodo continua marcado pela faixa, e o "K" continua na
  F.Fab.
- `hardware/layout/atualiza_desenhos.py` copia esses desenhos da biblioteca para os footprints da placa. Pads,
  posições e campos não mudam, e o DRC não acusa diferença entre a placa e a biblioteca.
- `hardware/layout/posiciona_refs.py` reposicionou as 32 referências que encostavam em pads ou em outros desenhos.
  Cada uma vai primeiro para dentro do contorno da própria peça, ao longo do corpo, com 1,0 mm de altura; D13, D14 e
  FB1 ficaram com 0,8 mm, o mínimo das regras. Onde não cabe (C1–C3, C6, C11, JP1–JP3, Q1, TP3), a referência fica
  ao lado, fora do pátio das outras peças.

**Conferência final:** ERC 0; DRC `--severity-all` com **0 violações (nem avisos)**, 0 ligações abertas e paridade 0;
`compara_netlist.py` 0 divergências. Furação igual à anterior (162 furos). Pacote `hardware/fab/` regerado.

