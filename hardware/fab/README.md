# Fabricação – Módulo 1

Gerado por `gera_fab.sh` a partir de `hardware/modulo1/sctr_mod1.kicad_pcb` (27/11/2026; regerado em 01/12/2026 com o
roteamento novo). A placa está conferida em `hardware/layout/checklist.md`: ERC 0, DRC 0 (sem avisos) e paridade 0.

## Placa

- 80 × 80 mm, FR-4 de face única: cobre só na face de baixo (B.Cu), sem vias e sem furo metalizado.
- Trilha mínima de 0,5 mm (todas as trilhas têm 0,5 mm) e isolação mínima de 0,4 mm. O plano de GND fica a 0,5 mm
  das outras redes.
- **Três entalhes na borda de baixo**, de 4,4 × 2,4 mm, em frente a J1–J3, para o bico do jack. Cortar à mão; eles
  estão no contorno (`Edge_Cuts`).
- Os componentes ficam em cima e a solda embaixo.

## Arquivos

| Arquivo | Uso |
|---|---|
| `gerber/sctr_mod1-B_Cu.gbl` | Cobre (face de baixo), **visto de cima**, como todo Gerber. O programa da CNC faz o espelhamento, se precisar |
| `gerber/sctr_mod1-Edge_Cuts.gm1` | Contorno com os entalhes |
| `gerber/sctr_mod1-F_Silkscreen.gto` | Serigrafia (só documentação; a CNC não grava) |
| `furos/sctr_mod1-PTH.drl`, `furos/sctr_mod1-NPTH.drl` | Furação Excellon em mm. "PTH" é o nome do KiCad para furo com pad; nenhum é metalizado |
| `furos/*-drl_map.pdf`, `furos/relatorio_furos.txt` | Mapa e contagem dos furos |
| `cobre/B_Cu_vista_de_cima_1x1.{pdf,svg}` | Cobre em escala 1:1, preto = cobre, furos em branco no tamanho real |
| `cobre/B_Cu_espelhado_vista_de_baixo_1x1.{pdf,svg}` | O mesmo, espelhado: como a face de baixo é vista ao gravar ou transferir a imagem por cima dela |
| `montagem/montagem_face_de_cima.pdf` | Desenho de montagem (corpos, referências e serigrafia) |
| `bom_sctr_mod1.csv` | Lista de peças agrupada (50 peças; H1–H4 fora). Códigos de compra: CONTEXTO §6.3 e `hardware/tht_etapa1_pecas.md` |
| `ibom_sctr_mod1.html` | Lista interativa para a montagem (plugin Interactive HTML BOM) |

Os PDFs são A4 em escala 1:1: imprimir a 100 % e conferir com régua os 80 mm da placa. O SVG tem 80 × 80 mm.

## Furação

| Broca | Quantidade | Onde |
|---|---|---|
| 0,8 mm | 89 | Resistores, diodos, U1 (PDIP-8), Q1, K1, capacitores, ferrite |
| 1,0 mm | 40 | Barras da WeAct (30), JP1–JP3 (9), TP3 (1) |
| 1,1 mm | 4 | SW1 |
| 1,2 mm (sem cobre) | 15 | Pinos-guia dos jacks |
| 1,3 mm | 9 | Terminais dos jacks |
| 2,0 mm | 1 | TP1 (laço do gerador) |
| 2,7 mm | 4 | Furos M2.5 (H1–H4) |

## Montagem

- **C1–C3 ficam embaixo da WeAct**, com 5,84 mm de altura. Se não couberem sob a barra fêmea, montar deitados
  (decisão do usuário).
- **Q1 (2N3904)**: o footprint tem passo de 2,54 mm, que é a versão com terminal dobrado (2,40–2,80 mm, onsemi
  Case 29-11). Com a versão de terminal reto (1,27 mm), abrir os terminais.
- **Jumpers JP1–JP3**: pinos 1–2 = SCT (sensor), pinos 2–3 = GER (barramento de teste).
- **Gerador**: o sinal vai no TP1 (GEN). A garra de GND vai na borda esquerda, onde o plano de GND chega à borda,
  ou no parafuso do H3.
- **Não desconectar o SCT com carga no primário.**
