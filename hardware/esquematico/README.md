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
│  (J4 … JP4)                  (FB1, U1A, R9/C4)               + J7, J8, TP9, TP10     │
│                                                                                        │
│  03 Canal A        03 Canal B        03 Canal C              04 Gerador e degrau     │
│  (J1 … TP6)        (J2 … TP7)        (J3 … TP8)              (TP1 … U1B, SW1)        │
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
3. **Redes:**
   - **label** (tecla L, label local): nome exato. Labels nesta placa: `5V_EXT`, `ADC_A`, `ADC_B`, `ADC_C`, `ADC_VMID`, `BOTAO`, `BUS_TESTE`, `DEGRAU`, `T_EVENTO`, `T_PERIODICO`, `UART_RX`, `UART_TX`, `VIN_P`, `VMID`.
   - **símbolos de alimentação** (tecla P): `power:GND`, `power:+5V`, `power:+3V3`, `power:+3.3VA`.
   - **fio**: ligação direta; label opcional (ajuda a ler, não muda a netlist).
4. **PWR_FLAG** (`power:PWR_FLAG`): um em VIN_P (#FLG01), um em GND (#FLG02) e um em +3.3VA (#FLG03).
   Sem eles o ERC acusa "entrada de alimentação sem fonte", porque essas redes são alimentadas por peças
   passivas (borne, ferrite).
5. **Não conexão:** marcador X nos pinos sem uso do U3 (lista no arquivo 05).
6. **DNP:** R18, R19 e R20 com a opção "Não montar (DNP)" marcada nas propriedades.
7. **MCP6002 (U1):** o símbolo tem 3 unidades. A (buffer de Vmid) e C (alimentação) no subcircuito 02;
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

## Folha gerada

A folha atual foi gerada por `gera_esquematico.py` (decisão do usuário em 27/10/2026), com a mesma netlist
de `circuito.py` e a disposição descrita acima. Para regenerar (com o KiCad fechado; reescreve a folha
inteira, preservando o bloco de título):

```bash
python3 hardware/esquematico/gera_esquematico.py
```

Ajustes feitos à mão no KiCad se perdem ao regenerar; depois de mexer na folha pelo KiCad, mudar o
circuito pelo KiCad e conferir com `compara_netlist.py`.

## Números do esquemático

- 72 componentes (sem contar PWR_FLAG), 39 redes.
