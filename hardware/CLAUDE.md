# Hardware – PCB do Módulo 1 em KiCad

Caminhos abaixo são relativos à raiz do repositório.

## Ambiente

- Fedora 44. KiCad **10.0.8** (pacote dnf); `kicad-cli` em `/usr/bin/kicad-cli`.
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

RI-01 a RI-03 (sensor, jumpers SCT/gerador, entrada do gerador), RR-01 a RR-06 (plataforma, ADC,
condicionamento, mapa de pinos, fabricação), RS-01, RS-02 e RS-05 (segurança elétrica; RS-03 e RS-04 retirados), RA-05 (troca de faixa só pelo
burden) e o suporte de hardware a RF-15 e RF-16 (degrau e LED). Entregar tabela
requisito → elemento do esquemático/layout → como verificar.

## Escopo do circuito (detalhe na Seção 6.3 do contexto)

- 3 canais: jack P2 → burden 150 Ω 1 % sempre ligado ao jack → jumper SCT/barramento de teste
  → 4,7 kΩ + 4,7 nF C0G → GPIO0/1/2, com BAT85S para 3V3A e GND.
- Vmid: divisor 2 × 10 kΩ + buffer MCP6002-A, 100 Ω + 10 µF (a opção de medir Vmid no GPIO3 foi retirada).
- Entrada do gerador: laços para garra (GEN, GND) → R_in 1 kΩ → 22 µF NP → X (BAT85S) → R_s 11 kΩ (com o contato do relé reed K1 em
  paralelo; bobina no +5V via Q1 2N3904, R21 1K2 e D14 1N4148; comando GPIO3 com pull-down de 4,7 kΩ)
  → nó B (R_b 10 kΩ para Vmid, BAT85S) → R_p 10 kΩ → buffer MCP6002-B → barramento de teste.
  Botão no GPIO7.
- 3V3A: 3V3 da WeAct → ferrite → 10 µF + 100 nF.
- Alimentação: **só pela USB-C da WeAct** (o regulador externo foi retirado em 26/11/2026; RS-03 e RS-04 deixam
  de se aplicar à placa).
- Conectores: barras fêmea para a WeAct. Sem J7 (tempos) e sem J8 (UART), retirados em 26/11/2026: os pulsos
  do RI-04 (GPIO21/22) são medidos direto nos pinos da WeAct, e o log sai pela USB.

## Verificações de cálculo obrigatórias (mostrar a conta; conferir com script em hardware/calc/)

1. Excursão no ADC a 10 A RMS e fator de crista 1,8 (RI-01): códigos entre 1 e 4094.
2. Tensão máxima no pino do ADC nos piores casos (RS-05: entre −0,3 V e 3,6 V): gerador a ±10 V e sobrecorrente
   no SCT acima do fundo de escala, usando a curva Vf × If do BAT85 e a corrente limitada pelos resistores.
   Confirmar que o 3V3A absorve a corrente de grampeamento sem subir.
3. Limites de entrada do MCP6002 e do contato do K1 durante sobretensão no nó B.
4. Frequências de corte: RC do ADC (≈ 7,2 kHz; atenuação em 600 Hz) e acoplamento CA da entrada do gerador
   (≤ 1,6 Hz, RI-03).
5. Estabilidade do buffer Vmid com 100 Ω + 10 µF e capacidade de corrente do MCP6002.
6. Degrau de +100 % (RF-15) e ausência de salto de nível CC ao chavear.
7. Orçamento de corrente em 5 V (USB) e 3V3 (o rádio não é usado desde 03/12/2026). Os pontos da entrada externa (Mini560,
   P6KE22A, PTC, retorno para a USB) saíram com o regulador em 26/11/2026.
8. Acionamento do relé de degrau: tensão da bobina com o VBUS mínimo, saturação do Q1, diodo de roda-livre e
   estado no reset (`hardware/calc/verifica_tht.py`).

## Restrições de fabricação (RR-06)

- CNC a laser caseira, face única (só B.Cu), sem furo metalizado. **Trilha mínima 0,5 mm e isolação mínima 0,4 mm**
  (usuário, 27/11/2026); plano de GND a 0,5 mm das outras redes. A placa final não tem vias.
- Sem metalização e com face única, todo componente fica com o corpo na face superior e a solda e as trilhas na
  face inferior.
- Só THT: footprints `sctr:*_CNC` gerados por `hardware/lib/gera_footprints_tht.py`. Furo de 0,8 mm (terminais
  finos), 1,0 mm (barras), 1,1 mm (botão) e 1,3 mm (jack); anel ≥ 0,6 mm; resistores a 10,16 mm e ferrite a
  20,32 mm (decisões do usuário em 26/11/2026). Exceção: barras a 2,54 mm (WeAct, JP1–JP3, TP3) com pad de 2,1 mm,
  anel de 0,55 mm, para sobrar 0,44 mm entre pads (usuário, 27/11/2026).
- Face inferior como plano de GND onde couber; antena da WeAct para fora da borda ou sem cobre embaixo dela; trilhas
  analógicas curtas e afastadas da antena.
- Serigrafia: fases A/B/C, posição dos jumpers, GEN e o aviso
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
  - Retiradas em 26/11/2026 (decisão do usuário): todo o subcircuito 01 (J4, F1, D9, D11, C12, M1, D10, JP4,
    #FLG01), J7 e J8. A placa é alimentada e ligada ao computador só pela USB-C. Pinos 17, 18, 22, 23 e 28
    da WeAct com marcador X; #FLG02 passou para o GND do R8. A garra de terra do gerador fica sem ponto
    dedicado (prende em um GND exposto da placa), substituindo a decisão do J7.4. Edição direto no
    `.kicad_sch` com o KiCad fechado: ERC 0 violações; `compara_netlist.py` 0 divergências
    (48 componentes, 24 redes). O layout da branch `claude/quirky-cori-747ee8` é anterior a esta mudança.
- Placa base (26/11/2026, decisões do usuário): `hardware/modulo1/sctr_mod1.kicad_pcb` só com o contorno
  80 × 80 mm (cantos retos) e 4 furos M2.5 (`MountingHole:MountingHole_2.7mm_M2.5_Pad`, centro a 4 mm das
  bordas). Furos no esquemático como H1–H4 (`Mechanical:MountingHole_Pad`, pad em GND; fora da BOM):
  ERC 0 violações; `compara_netlist.py` 0 divergências (52 componentes, 24 redes).
  **Face única**: cobre só em B.Cu. F.Cu fica no setup (o KiCad exige 2 camadas), proibida pela área de regra
  `Face_unica_F.Cu` e pelo `sctr_mod1.kicad_dru` (sem trilha/via/zona em F.Cu; sem vias). Cada mecanismo
  foi testado sozinho com trilha em F.Cu e via injetadas. Placa gerada por `hardware/layout/gera_placa_base.py`
  (registro; recusa sobrescrever a placa, que passa a ser mantida no KiCad). O RR-06 passou a face única e só
  THT em 26/11/2026 (DEC-50).
- Placa só com THT (26/11/2026, decisões do usuário): saem o U2 (SN74LVC1G66, sem versão THT) e o C9; entram o
  relé reed K1 (Metaltex SH1NAC-5V), Q1 (2N3904), D14 (1N4148) e R21 (1K2); o pino 28 (5V) da WeAct alimenta a
  bobina; DEGRAU no pino 4 (GPIO3), como o usuário deixou no commit `e6323a8`. U1 passa a MCP6002-I/P (PDIP-8) e
  todos os footprints passam a `sctr:*_CNC`. Folha editada por `hardware/esquematico/aplica_tht.py` com o KiCad
  fechado: ERC 0 violações; `compara_netlist.py` 0 divergências (54 componentes, 27 redes). Cálculos em
  `hardware/calc/verifica_tht.py`. Peças e datasheets em `hardware/tht_etapa1_pecas.md`; resultado em
  `hardware/tht_etapa2_esquematico.md`. A placa ainda precisa de "Update PCB from Schematic" (pelo usuário).
- Layout concluído (27/11/2026, aprovado pelo usuário etapa a etapa), na branch `claude/sctr-mod1-layout-placement-732e08`:
  - Placa atualizada do esquemático; C9 e U2 que sobraram foram apagados (`hardware/layout/apaga_orfaos.py`).
  - Entalhes na borda para o bico de J1–J3 (`hardware/layout/entalhe_jacks.py`); posições em
    `hardware/layout/posiciona.py` (U3 e J1–J3 fixos e travados); relatório `hardware/layout/posicionamento.md`.
  - Roteamento só em B.Cu, sem vias, todas as trilhas de 0,5 mm, plano de GND (ligação sólida) e área sem cobre
    ao lado da antena: Freerouting 2.5.0 + pré-roteamento travado (`hardware/layout/roteamento/`, relatório
    `hardware/layout/roteamento.md`). O jar do Freerouting fica fora do repositório.
  - Serigrafia (`hardware/layout/serigrafia.py`) e pads de 2,1 mm nas barras (`hardware/layout/pads_barras.py`).
  - Checklist em `hardware/layout/checklist.md`: ERC 0, DRC 0 (só avisos de serigrafia), paridade 0; footprints
    conferidos com os datasheets; mudanças a apontar no TR-01 (RR-06) e no CONTEXTO (§6.3.8), não editados.
  - Pacote de fabricação em `hardware/fab/` (`gera_fab.sh`, `README.md`).
- Revisão de 01/12/2026 (checklist, Seção 8): o usuário refez parte do roteamento no KiCad (commit `9597fb0`,
  sem trilhas de GND). A ilha de GND do Q1.1/R14.2 foi religada afastando duas trilhas (`hardware/layout/liga_gnd.py`).
  A serigrafia ficou sem avisos: traços recortados em volta dos pads no gerador da biblioteca, copiados para a placa
  por `atualiza_desenhos.py`, e referências reposicionadas por `posiciona_refs.py`. ERC 0, DRC 0 (sem avisos),
  paridade 0; `hardware/fab/` regerado.
- Serigrafia com autor e matrícula ("Lucas Lofrano" / "12221ECP007", pedido do usuário em 01/12/2026), pelo
  `serigrafia.py`, ao lado da antena. DRC 0 (sem avisos).
