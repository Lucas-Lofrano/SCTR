# Layout – Etapa 1: posicionamento

**26/11/2026.** Placa `hardware/modulo1/sctr_mod1.kicad_pcb`, posições geradas por `hardware/layout/posiciona.py`
(KiCad fechado; altera só posição e rotação; pode rodar de novo). Imagem: `posicionamento.png` (B.Cu em azul,
corpos em F.Fab, courtyards em rosa). Coordenadas em mm; contorno de (100; 50) a (180; 130).

## Ideia geral (por que está assim)

Com cobre só em B.Cu e sem vias, uma rede não cruza outra. Nesta placa, as únicas passagens são:

- **Peças como ponte.** Entre os dois pads de um resistor (10,16 mm), da ferrite (20,32 mm), de um diodo
  (7,62 mm) ou do relé, uma trilha passa por baixo do corpo.
- **Embaixo da WeAct**, entre as duas filas de pinos. Só entram ali peças deitadas (diodos) e, se a barra
  permitir, os C de 5,84 mm (ver ponto 1).
- **Embaixo de cada jack**, entre o pino T e o pino S. Por ali passa o barramento de baixo, com VMID e BUS_TESTE.

Os pinos 1, 2 e 3 da WeAct (ADC_A/B/C) são vizinhos a 2,54 mm, e nenhuma trilha passa entre eles. Por isso:

- os grampos e os C do ADC ficam **acima** dos pinos, embaixo da WeAct;
- os 4K7 (R4–R6) ficam **abaixo** dos pinos, lado a lado, na mesma altura;
- por baixo do corpo deles passa uma **faixa de alimentação** (GND, 3V3A, GEN_BUF_IN e +5V) da direita
  para a esquerda;
- R21/R14 (pino 4), SW1 (pino 8) e FB1 (pinos 12/13) também servem de ponte sobre essa faixa.

## Tabela

| Ref. | x | y | rot. | Motivo |
|---|---|---|---|---|
| U3 | 125,2835 | 70,865 | 180 | Fixo (usuário). Travado. Courtyard reduzido às faixas das barras (o usuário liberou peças embaixo) |
| J1 / J2 / J3 | 120,35 / 140,0 / 159,65 | 124,5 | 0 | Fixos (usuário). Travados. Entalhe na borda para o bico |
| R1 / R2 / R3 | 110,525 / 130,175 / 149,825 | 115,59 | 270 | Burden à esquerda de cada jack, no vão entre jacks. Pad de cima = SCT, de baixo = VMID (direto no barramento de baixo, y ≈ 125,75). O corpo é ponte para o BUS_TESTE |
| JP1 / JP2 / JP3 | 125,35 / 145,0 / 164,65 | 114,5 | 180 | Em cima do pino T de cada jack (pino 1 embaixo): SCT curto. O BUS_TESTE sobe do barramento de baixo pelo lado direito até o pino 3 |
| R4 / R5 / R6 | 123,2 / 127,82 / 131,0 | 75,6 | 270 | 4K7 logo abaixo dos pinos 1/2/3 (ADC a 3–5 mm do pino). Mesma altura: a faixa de alimentação passa por baixo dos três |
| D1, D2, C1 | 124,6 / 127,3 / 130,5 | 58,38 / 66,0 / 66,0 | 270 / 90 / 90 | Canal A embaixo da WeAct, junto do pino 1. Pads de baixo = ADC_A; em cima, 3V3A (D1) e GND (D2, C1) |
| D3, D4, C2 | 134,0 / 136,7 / 139,9 | idem | idem | Canal B, mesmo arranjo, à direita do A |
| D5, D6, C3 | 143,4 / 146,1 / 149,3 | idem | idem | Canal C, mesmo arranjo. Os três canais são iguais, só deslocados |
| FB1 | 153,22 | 75,0 | 0 | Pad 1 (3V3) logo abaixo do pino 12; 3V3A sai em x = 173,54, à direita. O corpo é ponte para o GND dos pinos 14/15 |
| C10, C11 | 171,0 / 176,0 | 81,0 / 85,6 | 0 / 270 | Logo depois da ferrite (pad 2) |
| R21, R14 | 134,2 / 137,6 | 75,4 | 270 | Logo abaixo do pino 4 (DEGRAU). Pontes sobre a faixa de alimentação |
| Q1 | 133,8 | 89,6 | 0 | Logo abaixo do R21 (base) e à esquerda do K1 (coletor → bobina) |
| D14 | 155,0 | 87,4 | 180 | Em cima dos pinos da bobina do K1 (K no +5V, A na BOBINA) |
| K1 | 158,6 | 92,0 | 180 | Pino 7 (X) à esquerda, pino 1 (B) à direita. Bobina no meio: +5V chega por cima (direita), BOBINA sai para o Q1 (esquerda); nenhuma delas passa pelo lado de baixo, onde ficam X e B |
| SW1 | 141,0 | 75,0 | 0 | Logo abaixo do pino 8 (BOTAO), fora da WeAct, acessível por cima |
| TP1, R15, C8 | 133,6 / 133,0 / 138,2 | 99,8 / 104,6 / 98,6 | 0 | Entrada do gerador do lado do X (ponta esquerda do K1). TP1 → R15 → C8 → X |
| R12, D13, D12 | 144,2 / 145,4 / 153,2 | 97,2 / 100,6 / 104,0 | 0 / 0 / 180 | Nó X embaixo da ponta esquerda do K1 (R12 = R_s em paralelo com o contato) |
| R16 | 155,4 | 100,8 | 0 | GEN_M → B |
| R17, D7, D8, R13 | 162,6 / 166,8 / 165,38 / 168,4 | 83,0 / 80,4 / 92,6 / 96,0 | 270 / 270 / 0 / 270 | Nó B à direita do K1. R17 leva o GEN_BUF_IN até a faixa. D7 em pé faz ponte sobre o +5V |
| U1, C6 | 106,0 / 117,0 | 88,0 | 0 / 270 | Área livre da esquerda. C6 junto do pino 8. Abaixo da antena, a ≥ 9 mm da ponta do módulo |
| R7, R8, C5 | 102,0 / 102,0 / 106,0 | 84,0 / 97,0 / 99,5 | 270 / 270 / 0 | Divisor do Vmid ao lado do pino 3 do U1 |
| R9, C4 | 106,0 / 108,5 | 84,0 / 104,0 | 0 | Saída do Vmid; VMID desce pela esquerda até o barramento de baixo (J1.S → J2.S → J3.S → R13) |
| TP3 | 102,5 | 112,0 | 0 | BUS_TESTE na borda esquerda, ao lado do U1 |
| H1–H4 | cantos | | | Não mexi |

## Conferência

| Item | Resultado |
|---|---|
| Paridade (`drc --schematic-parity`) | 0 |
| Courtyards sobrepostos | 0 |
| Contorno | válido (com os 3 entalhes) |
| Antena (zona do footprint da WeAct) | nenhuma peça dentro |
| Frente da USB-C (x 163–180, y 51–73) | nenhuma peça (só o H2, que já estava lá) |
| Restante da DRC | 124 avisos de serigrafia (só documentação; arrumo na etapa 3) e 99 ligações abertas (roteamento) |
