# Esquemático do Módulo 1: instruções de desenho

Gerado por `gera_instrucoes.py` a partir de `circuito.py` (fonte única). As decisões de valor estão em
`hardware/etapa1_levantamento.md` (rev. 2, Seção 4). Os cálculos de verificação são da etapa 4.

## Folha

- Projeto: `hardware/modulo1/sctr_mod1.kicad_pro` (KiCad 10). Folha única **A3 paisagem**, já com o bloco de
  título preenchido.
- As tabelas de biblioteca do projeto já incluem `sctr` (símbolos `sctr:WeAct_ESP32-C6-Mini` e
  `sctr:Mini560_5V`; footprints `sctr:WeAct_ESP32-C6-Mini` e `sctr:Fuse_Bourns_MF-R050`).

Disposição sugerida (sinal da esquerda para a direita; alimentação em cima):

```text
┌────────────────────────────────────────────────────────────────────────────────────────┐
│  01 Alimentação              02 Vmid e 3V3A                  05 Controlador (U3)     │
│  (J4 … JP4)                  (FB1, U1A, R9/C4)               + J7, J8                │
│                                                                                        │
│  03 Canal A        03 Canal B        03 Canal C              04 Gerador e degrau     │
│  (J1 … D2)         (J2 … D4)         (J3 … D6)               (TP1 … U1B, SW1)        │
│                                                                       [bloco título]  │
└────────────────────────────────────────────────────────────────────────────────────────┘
```

## Arquivos (um por subcircuito)

- [`01_alimentacao.md`](01_alimentacao.md): Alimentação
- [`02_vmid_3v3a.md`](02_vmid_3v3a.md): Vmid e 3V3A
- [`03_canais.md`](03_canais.md): Canais de medição A, B e C
- [`04_gerador_degrau.md`](04_gerador_degrau.md): Entrada do gerador e degrau
- [`05_controlador_conectores.md`](05_controlador_conectores.md): Controlador e conectores

## Regras de desenho

1. **Referências:** usar exatamente as da tabela (ex.: `R13`, `D12`). Se usar a anotação automática, conferir
   e corrigir depois; a comparação da netlist é feita por referência.
2. **Campos:** preencher Valor, Footprint e Datasheet como nas tabelas. O M1 (Mini560) fica com o footprint
   vazio até o módulo ser comprado.
3. **Valores:** no formato da folha (`4.7nF`, `10K`, `150R`…). C0G/NP0 nos capacitores do RC e 1 % no
   burden e no divisor do Vmid ficam na coluna de observação e entram na BOM da etapa 4.
4. **Redes:**
   - **label** (tecla L, label local): nome exato. Labels nesta placa: `ADC_A`, `ADC_B`, `ADC_C`, `ADC_VMID`, `BOTAO`, `BUS_TESTE`, `DEGRAU`, `T_EVENTO`, `T_PERIODICO`, `UART_RX`, `UART_TX`, `VMID`.
   - **símbolos de alimentação** (tecla P): `power:GND`, `power:+5V`, `power:+3V3`, `power:+3.3VA`.
   - **fio**: ligação direta; label opcional (ajuda a ler, não muda a netlist).
5. **PWR_FLAG** (`power:PWR_FLAG`): um em VIN_P (#FLG01), um em GND (#FLG02) e um em +3.3VA (#FLG03).
   Sem eles o ERC acusa "entrada de alimentação sem fonte", porque essas redes são alimentadas por peças
   passivas (borne, ferrite).
6. **Não conexão:** marcador X nos pinos sem uso do U3 (lista no arquivo 05).
7. **DNP:** R18, R19 e R20 com a opção "Não montar (DNP)" marcada nas propriedades.
8. **MCP6002 (U1):** o símbolo tem 3 unidades. A (buffer de Vmid) e C (alimentação) no subcircuito 02;
   B (buffer do barramento) no subcircuito 04.

## Conferência depois do desenho

Salve o esquemático e me avise. Eu rodo:

```bash
kicad-cli sch erc hardware/modulo1/sctr_mod1.kicad_sch
python3 hardware/esquematico/compara_netlist.py
```

O comparador exporta a sua netlist e confere, para cada componente, valor e footprint, e, para cada rede,
o conjunto exato de pinos (`netlist_referencia.csv`). A leitura não altera o arquivo, mas qualquer correção
minha só é feita com o KiCad fechado.

## Folha mantida no KiCad

A primeira versão completa da folha saiu de `gera_esquematico.py` (27/10/2026). Depois disso o usuário
reposicionou peças e retirou pontos de teste no KiCad, então a folha passou a ser mantida no KiCad. O
`gera_esquematico.py` fica só como registro e não deve ser rodado: ele reescreveria a folha inteira.
Mudanças de circuito: no KiCad e no `circuito.py`, conferidas com `compara_netlist.py`.

## Números do esquemático

- 64 componentes (sem contar PWR_FLAG), 39 redes.
