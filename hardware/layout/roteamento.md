# Layout – Etapa 2: roteamento em B.Cu e plano de GND

**27/11/2026.** Placa `hardware/modulo1/sctr_mod1.kicad_pcb`. Imagem: `roteamento.png` (B.Cu em azul).
Ferramentas e passo a passo em `roteamento/README.md`.

> **01/12/2026:** o usuário destravou e refez parte das trilhas no KiCad (commit `9597fb0`). As trilhas de GND
> descritas abaixo não existem mais: o plano faz todas as ligações de terra. A ilha que sobrou foi religada por
> `liga_gnd.py`. Veja `checklist.md`, Seção 8. `roteamento.png` mostra a placa atual; o texto abaixo é o registro
> do roteamento de 27/11/2026.

## Método

- **Freerouting 2.5.0**, sem interface, com estas opções:
  - neck-down desligado e vias proibidas;
  - F.Cu bloqueada pela área de regra `Face_unica_F.Cu`, que vira keepout no DSN.
- **Pré-roteamento travado** (`roteamento/faixa.py`) nos corredores que o Freerouting não achava sozinho.
- **GND como plano** em B.Cu, mais trilhas de GND onde o plano não chegava.
- **Regras da CNC** (usuário, 27/11/2026): trilha mínima 0,5 mm e isolação mínima 0,4 mm. Ficam na classe Default e
  nas restrições da placa (`.kicad_pro`). O plano tem 0,5 mm de isolação.

## Resultado

| Conferência | Resultado |
|---|---|
| Ligações abertas (DRC) | **0** |
| Paridade com o esquemático | **0** |
| ERC | **0** |
| Trilhas | 182, todas em B.Cu, todas de 0,5 mm, **nenhuma via**; 1172 mm |
| Plano de GND | um pedaço só (3098 mm²), com os 27 pads de GND |
| Isolação | 0 violações depois da troca dos pads a 2,54 mm para 2,1 mm (etapa 3, `pads_barras.py`). Antes eram 62, todas entre pads vizinhos do U3 e dos JP1–JP3 (0,34 mm) |
| Serigrafia | 133 avisos (só documentação; etapa 3) |
| Antena | Nenhum cobre na área da antena nem na área sem cobre ao lado dela (x 106,5–121,9; y 50–77,5). Só 0,9 mm de ADC_A, logo na saída do pino 1, ficam em x < 124 |
| Frente da USB-C | Nenhuma peça. Passam por ali o +5V (27,6 mm) e um trecho de GND (4,4 mm) |

## Ligações difíceis e como ficaram

1. **ADC_A/B/C nos pinos vizinhos 1–3.**
   - Os grampos e o C de cada canal ficam embaixo da WeAct, logo acima dos pinos.
   - Os 4K7 ficam abaixo dos pinos, na mesma altura. Por baixo do corpo deles passa a **faixa**.
2. **Faixa de alimentação**, travada, por baixo de R4–R6, R14/R21 e SW1. São três trilhas:
   - GND em y = 80,4 (passa nos pads de GND do SW1);
   - 3V3A em y = 81,3, do FB1.pad2 até o R7/U1.8;
   - GEN_BUF_IN em y = 82,6, do R17.2 até o U1.5.
3. **VMID entre os jacks**, travado, em y = 128,6, por baixo dos furos sem cobre. Sobe em cada pino S por x = x_jack ± 3,0,
   a 0,55 mm das paredes do entalhe, e no fim sobe em x = 169,5 até o R13.
4. **BUS_TESTE até JP1–JP3**, travado. Corre no corredor entre a fileira T/R e o pino S de cada jack (y = 122),
   passando por baixo do corpo dos burdens, e sobe à direita de cada pino T até o pino 3 do jumper.
5. **SEL_C**, travado: do R6 desce em x = 131, corre em y = 107,2 acima do JP2 e entra no JP3 pela esquerda.
6. **GND:** a faixa corta a placa de lado a lado, então três trilhas ligam os pedaços do plano:
   - pino 14 → faixa → borda esquerda (grupo U1/Vmid);
   - H2 → borda direita (x = 178,6) → H4;
   - C5.2 → U1.4.

## Decisões minhas que precisam do seu de acordo

- **Todas as redes com 0,5 mm**, inclusive +3V3 e +5V (antes eram 1,0 mm). As correntes são pequenas:
  - +5V: só a bobina, ≤ 11,7 mA (`verifica_tht.py`);
  - 3V3A: < 1 mA (MCP6002, divisor de 0,165 mA e grampeamento transitório).
- **Pads de GND ligados ao plano sem alívio térmico** (ligação sólida). Com alívio térmico, D13, U1.4 e C10
  ficavam presos por um raio só. A solda nesses pads esquenta mais devagar.
- **Área sem cobre ao lado da antena** (x 106,5–121,9; y 50–77,5), como área de regra em B.Cu. Ela se soma à zona
  da antena do footprint.

## Mudanças de posição durante o roteamento (em relação à etapa 1 aprovada)

| Ref. | Antes | Agora | Por quê |
|---|---|---|---|
| R14, R21 | 137,6 / 134,2 | 134,2 / 137,6 | R14.2 (GND) cai em cima do emissor do Q1 e R21.2 em cima da base |
| R17 | rot 270 | rot 90 | GEN_BUF_IN (pad 2) do lado da faixa |
| D7 | 166,8 | 165,5 | Folga para o C10 |
| C10, C11 | (171; 81) / (176; 85,6) | (171,2; 79,1) / (160,6; 79,1) | Entre o FB1 e a faixa, com o GND para cima |
| D13 | 145,4 | 145,3 | 0,48 mm do R16 (eram 0,38) |
| U1, C6, R7, R8, C5, R9, C4 | ver `posiciona.py` | | Grupo U1/Vmid refeito para receber a faixa por cima e soltar VMID e BUS por baixo |
| TP3 | borda esquerda (102,5; 112) | (111,8; 102), embaixo do U1 | Fica no caminho do BUS |
| R1 | 110,525 | 111,5 | Abre caminho para o VMID (x = 107,5) e o BUS (x = 109,3) descerem à esquerda dele |

## Pendências

1. ~~Pads a 2,54 mm~~: resolvido na etapa 3 (pad de 2,1 mm, anel de 0,55 mm, 0,44 mm entre pads).
2. **Altura das barras fêmea:** C1–C3 (5,84 mm) estão embaixo da WeAct.
3. **Serigrafia e checklist final:** etapa 3.
