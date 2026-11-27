#!/bin/bash
# Gera o pacote de fabricação a partir de hardware/modulo1 (KiCad 10). Pode rodar de novo; sobrescreve as saídas.
set -e
FAB=$(dirname "$(readlink -f "$0")"); cd "$FAB/../modulo1"
PCB=sctr_mod1.kicad_pcb; SCH=sctr_mod1.kicad_sch
mkdir -p "$FAB"/{gerber,furos,cobre,montagem}

# Gerber (vista de cima, padrão): cobre de baixo, contorno e serigrafia (documentação)
kicad-cli pcb export gerbers --layers B.Cu,Edge.Cuts,F.SilkS --check-zones -o "$FAB/gerber/" $PCB
# Furação Excellon em mm, separando furos com pad (PTH no KiCad; nenhum é metalizado) e sem cobre (NPTH)
kicad-cli pcb export drill --format excellon --excellon-separate-th --excellon-units mm --generate-map \
  --map-format pdf --generate-report --report-path "$FAB/furos/relatorio_furos.txt" -o "$FAB/furos/" $PCB
# Cobre 1:1 em preto e branco, com os furos no tamanho real: vista de cima e espelhado (vista de baixo)
for M in "" "--mirror"; do
  N=$([ -z "$M" ] && echo vista_de_cima || echo espelhado_vista_de_baixo)
  kicad-cli pcb export pdf --layers B.Cu,Edge.Cuts --mode-single --black-and-white --drill-shape-opt 2 --scale 1 $M \
    -o "$FAB/cobre/B_Cu_${N}_1x1.pdf" $PCB
  kicad-cli pcb export svg --layers B.Cu,Edge.Cuts --mode-single --black-and-white --drill-shape-opt 2 \
    --page-size-mode 2 --exclude-drawing-sheet $M -o "$FAB/cobre/B_Cu_${N}_1x1.svg" $PCB
done
# Desenho de montagem (face de cima)
kicad-cli pcb export pdf --layers F.Fab,F.SilkS,Edge.Cuts --mode-single --black-and-white --scale 1 \
  --include-border-title -o "$FAB/montagem/montagem_face_de_cima.pdf" $PCB
# BOM agrupada (os códigos de compra estão no CONTEXTO §6.3 e em hardware/tht_etapa1_pecas.md)
kicad-cli sch export bom --fields 'Reference,${QUANTITY},Value,Footprint,Description,Datasheet' \
  --labels 'Referências,Qtd,Valor,Footprint,Descrição/código,Datasheet' --group-by 'Value,Footprint,Description' \
  --ref-range-delimiter '' -o "$FAB/bom_sctr_mod1.csv" $SCH
# BOM interativa (plugin Interactive HTML BOM, se instalado)
IBOM=$(find ~/.local/share/kicad -name generate_interactive_bom.py 2>/dev/null | head -1)
if [ -n "$IBOM" ]; then
  INTERACTIVE_HTML_BOM_NO_DISPLAY=1 python3 "$IBOM" --no-browser --dest-dir "$FAB" --name-format ibom_sctr_mod1 \
    --include-tracks --include-nets --blacklist 'H*' $PCB
fi
