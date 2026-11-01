# Hardware – PCB do Módulo 1 em KiCad

Caminhos abaixo são relativos à raiz do repositório.

## Ambiente

- Fedora 44. KiCad **10.0.7** (pacote dnf); `kicad-cli` em `/usr/bin/kicad-cli`.
  Todo arquivo gerado (`.kicad_sch`, `.kicad_pcb`, `.kicad_sym`, `.kicad_mod`) deve estar no formato do KiCad 10.
- Bibliotecas padrão do KiCad: `/usr/share/kicad/` (somente leitura; nunca editar).
- `easyeda2kicad` 1.0.1 (pipx). O `--output` recebe o caminho-base da biblioteca:
  `easyeda2kicad --full --lcsc_id=CXXXX --output hardware/lib/easyeda/easyeda --project-relative`
- Plugins no KiCad: Import-LIB-KiCad-Plugin, Interactive HTML BOM.

## Pastas

```
hardware/modulo1/        projeto KiCad (.kicad_pro/.kicad_sch/.kicad_pcb, tabelas de biblioteca)
hardware/lib/            biblioteca do projeto: sctr.kicad_sym, sctr.pretty/, 3dmodels/
hardware/lib/easyeda/    peças importadas da LCSC (revisar antes de usar)
hardware/calc/           scripts Python que conferem os cálculos de verificação
hardware/fab/            saídas para fabricação na CNC e BOM interativa
hardware/_arquivo/       projeto vazio antigo + bibliotecas da abordagem descartada (antena chip, BQ25185, JST): só consulta
```

## Regras para editar arquivos do KiCad

- Antes de editar um arquivo do KiCad, confirmar com o usuário que ele está **fechado no KiCad**
  (o KiCad sobrescreve o arquivo ao salvar).
- Footprints e símbolos próprios ou ajustados vão para `hardware/lib/`; nunca alterar `/usr/share/kicad/`.
- Depois de editar: rodar `kicad-cli sch erc` / `kicad-cli pcb drc` e relatar o resultado.
- Toda escolha de componente é justificada por cálculo e rastreada até um requisito.

## Requisitos de hardware que a placa deve atender (TR-01)

RI-01 a RI-04 (sensor, jumpers SCT/gerador, entrada do gerador, conector J7), RR-01 a RR-06 (plataforma, ADC,
condicionamento, mapa de pinos, fabricação), RS-01 a RS-05 (segurança elétrica), RA-05 (troca de faixa só pelo
burden) e o suporte de hardware a RF-15 e RF-16 (degrau e LED). Entregar tabela
requisito → elemento do esquemático/layout → como verificar.

## Escopo do circuito (detalhe na Seção 6.3 do contexto)

- 3 canais: jack P2 → burden 180 Ω 1 % sempre ligado ao jack → jumper SCT/barramento de teste
  → 1 kΩ + 22 nF C0G → GPIO0/1/2, com BAT85 para 3V3A e GND.
- Vmid: divisor 2 × 10 kΩ + buffer MCP6002-A, 100 Ω + 10 µF (a opção de medir Vmid no GPIO3 foi retirada).
- Entrada do gerador: laços para garra (GEN, GND) → 10 µF → R_s 10 kΩ (com SN74LVC1G66 em paralelo, comando
  GPIO23 com pull-down 100 kΩ) → nó B (R_b 10 kΩ para Vmid, BAT85) → buffer MCP6002-B → barramento de teste.
  Botão no GPIO7.
- 3V3A: 3V3 da WeAct → ferrite → 10 µF + 100 nF.
- Alimentação: USB-C da WeAct e entrada externa 9 a 18 V (borne → PTC 500 mA → 1N5819 → P6KE22A →
  100 µF/25 V → Mini560 5 V → 1N5819 → jumper EXT → pino 5V).
- Conectores: barras fêmea para a WeAct, J7 (GPIO21, GPIO22, GPIO23, GND).

## Verificações de cálculo obrigatórias (mostrar a conta; conferir com script em hardware/calc/)

1. Excursão no ADC a 10 A RMS e fator de crista 1,8 (RI-01): códigos entre 1 e 4094.
2. Tensão máxima no pino do ADC nos piores casos (RS-05: entre −0,3 V e 3,6 V): gerador a ±10 V e sobrecorrente
   no SCT acima do fundo de escala, usando a curva Vf × If do BAT85 e a corrente limitada pelos resistores.
   Confirmar que o 3V3A absorve a corrente de grampeamento sem subir.
3. Limites de entrada do MCP6002 e do SN74LVC1G66 durante sobretensão no nó B.
4. Frequências de corte: RC do ADC (≈ 7,2 kHz; atenuação em 600 Hz) e acoplamento CA da entrada do gerador
   (≤ 1,6 Hz, RI-03).
5. Estabilidade do buffer Vmid com 100 Ω + 10 µF e capacidade de corrente do MCP6002.
6. Degrau de +100 % (RF-15) e ausência de salto de nível CC ao chavear.
7. Orçamento de corrente em 5 V e 3V3 (com picos do Wi-Fi), PTC de 500 mA, dissipação nos diodos, faixa de
   entrada do Mini560 com as quedas, tensão de trabalho do P6KE22A. Incluir os três pontos abaixo, levantados
   depois da etapa 3:
   - Faixa sem proteção para o Mini560: entrada testada só até 20 V (relatório Gogo:Tronics; não há datasheet
     oficial), e o P6KE22A só começa a conduzir com VBR mín. = 20,9 V (Vishay 88369, tabela de características).
     De 20 V a ~21 V em VIN_P nada protege o conversor. Decidir se aceita (com a regra de não passar de 18 V na
     entrada) ou se troca o TVS.
   - C12 de 25 V contra o grampeamento do TVS: VC máx. = 30,6 V a IPPM = 19,6 A (10/1000 µs; Vishay 88369).
     Num transiente forte, o C12 fica acima da tensão nominal. Conferir a tensão de surto no datasheet da peça
     comprada, ou trocar por 35 V.
   - Dissipação do TVS com sobretensão CC (ex.: fonte de 24 V): PD = 5,0 W em regime, com dissipador infinito
     (Vishay 88369), e o MF-R050 leva até 4,0 s para desarmar a 2,5 A (Bourns MF-R). Com cerca de 22 V × 1 a
     2,5 A = 22 a 55 W por até 4 s, o TVS pode queimar antes de o PTC desarmar; com uma fonte limitada abaixo de
     1 A (I_trip do MF-R050), o PTC pode nem desarmar e o TVS fica dissipando. O
     TVS protege só contra transientes, não contra fonte errada. Registrar a regra de procedimento (fonte
     ≤ 18 V e com limite de corrente) e avaliar se precisa de proteção de sobretensão CC.
8. Retorno de corrente para a USB (RS-04, ≤ 1 mA) considerando que o U4 da WeAct ainda é desconhecido (PA-01).

## Restrições de fabricação (RR-06)

- CNC a laser caseira, 2 faces, sem furo metalizado. Trilha/isolação mínimas, diâmetros de furo e método de via:
  **perguntar ao usuário**. Minimizar vias.
- Sem metalização, pinos THT só são soldados com facilidade na face oposta ao corpo do componente: rotear as
  ligações de THT (barras fêmea, jack P2, borne, botão) pela face inferior sempre que possível e apontar cada exceção.
- SMD em 0805, SOIC-8 e SOT-23-5; diodos THT.
- Face inferior como plano de GND; antena da WeAct para fora da borda ou sem cobre nas duas faces; trilhas
  analógicas curtas e afastadas da antena e do Mini560.
- Serigrafia: fases A/B/C, posição dos jumpers, GEN/GND, EXT, polaridade e faixa da entrada externa, e o aviso
  "não desconectar SCT com carga".

## Etapas

1. Confirmar as fontes, listar conflitos e as informações necessárias do usuário (medidas mecânicas, peças,
   regras da CNC). Não desenhar nada ainda.
2. Perguntar como entregar o esquemático: instruções para desenhar no KiCad ou arquivos/script gerados.
3. Esquemático em **uma única folha A3** (decisão do usuário na etapa 2), com labels de rede para as ligações
   entre subcircuitos. Instruções separadas por subcircuito: Alimentação; Canal de medição (A/B/C);
   Vmid e 3V3A; Entrada do gerador e degrau; Controlador e conectores. Nomes de rede explícitos
   (ADC_A, VMID, BUS_TESTE, 3V3A…). O usuário desenha; eu gero o projeto vazio e as peças fora da biblioteca
   padrão, e confiro o desenho com ERC e comparação de netlist.
4. Cálculos de verificação, BOM com footprint e valor nominal/tensão/tolerância, tabela de rastreabilidade.
5. Layout: posicionamento, regras de projeto, roteamento e checklist de revisão (ERC, DRC, conferência dos
   footprints com as peças reais).
6. Apontar o que precisaria mudar no CONTEXTO_PROJETO.md ou no TR-01.

## Estado atual

- Etapa 1 concluída; etapa 2 concluída (`hardware/etapa1_levantamento.md`, rev. 2; decisões K1–K10 fechadas).
- Etapa 2 (decisões do usuário):
  - Esquemático plano, **uma folha A3**, com labels de rede; sem hierarquia.
  - Instruções em `hardware/esquematico/`, **um arquivo por subcircuito**: componentes (ref., símbolo,
    valor, footprint, datasheet), ligações pino → rede e croqui da disposição na folha.
  - **Eu gero** o projeto vazio `hardware/modulo1/` e a biblioteca `hardware/lib/` (`sctr.kicad_sym`,
    `sctr.pretty/`) com as peças fora da biblioteca padrão: WeAct 2×15 a 17,73 mm (pelo STEP), PTC MF-R050
    (pelo datasheet da Bourns) e Mini560 (símbolo; o footprint espera a peça comprada, sem cotas oficiais).
    Símbolo do TVS: `Device:D_Zener` (unidirecional; o `D_TVS` do KiCad é bidirecional e não há P6KE).
  - Conferência do desenho: `kicad-cli sch erc` + comparação da netlist exportada com a netlist de referência.
- Etapa 3 em andamento:
  - Prontos: projeto vazio `hardware/modulo1/` (A3, bloco de título, tabelas de biblioteca), biblioteca
    `hardware/lib/` (gerada por `gera_pecas.py`) e instruções em `hardware/esquematico/` (geradas de
    `circuito.py` por `gera_instrucoes.py`; netlist de referência em `netlist_referencia.csv`).
  - Folha desenhada (27/10/2026): o usuário começou os subcircuitos 01 e 05 e pediu que eu montasse o
    resto. A folha inteira passou a ser gerada por `gera_esquematico.py` (lê `circuito.py`; usa `sexpr.py`),
    com as referências e os labels das instruções. Borne J4: Phoenix MPT 2,54 mm (escolha do usuário).
    ERC: 0 violações; `compara_netlist.py`: 0 divergências.
  - Ajustes do usuário no KiCad (27/10/2026): posições; retirados TP2 (laço GND), TP4, TP5, TP6–TP8, TP9 e
    TP10 (ficaram TP1 = GEN e TP3 = BUS_TESTE); labels VIN_P e 5V_EXT retirados; valores no formato
    4.7nF/10K/150R; J2/J3 = "SCT A", JP2/JP3 = "SCT/GER A" e SW1 = "PB" (mantidos por decisão do usuário).
    A garra de terra do gerador vai no pino 4 (GND) do J7. C0G e 1 % ficam nas observações, para a BOM.
    `circuito.py` foi alinhado à folha: ERC 0 violações; `compara_netlist.py` 0 divergências.
  - Retiradas em 01/11/2026 (decisão do usuário): R10/R11/C7 (Vmid no GPIO3; offset só pela média de longo
    prazo) e R18–R20 (0 Ω DNP do anel; a `SCT-013_familia_YHDC.pdf` indica o anel vazio). GPIO3 e o anel de
    J1–J3 com marcador X. Edição feita direto no `.kicad_sch` com o KiCad fechado: ERC 0 violações;
    `compara_netlist.py` 0 divergências (58 componentes, 34 redes). Mudanças a apontar no TR-01/CONTEXTO na
    Seção 7 do levantamento.
  - A folha agora é mantida no KiCad; `gera_esquematico.py` ficou só como registro e se recusa a rodar.
    Para mudar o circuito: no KiCad e no `circuito.py` (depois `gera_instrucoes.py`; não editar os .md),
    conferindo com `compara_netlist.py`.
