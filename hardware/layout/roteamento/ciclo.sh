#!/bin/bash
# Ciclo completo numa cópia do projeto.
# Uso: FREEROUTING_JAR=... ciclo.sh pasta_de_trabalho nome [ajustes.json]
#   ajustes.json: {"REF": [x, y, rot], ...} sobrepõe posições do posiciona.py só nesta cópia.
set -e
AQUI=$(dirname "$(readlink -f "$0")"); HW=$(readlink -f "$AQUI/../.."); T=$(readlink -f "$1"); N=$2; AJ=${3:-}
mkdir -p "$T/hardware/modulo1"; rm -rf "$T/hardware/lib"; cp -r "$HW/lib" "$T/hardware/"
cp "$HW"/modulo1/{fp-lib-table,sym-lib-table,sctr_mod1.kicad_dru,sctr_mod1.kicad_pro,sctr_mod1.kicad_pcb,sctr_mod1.kicad_sch} "$T/hardware/modulo1/"
P="$T/hardware/modulo1/sctr_mod1.kicad_pcb"
(cd "$HW/layout" && python3 -c "
import json, placa; placa.PCB='$P'
import posiciona as p
aj = json.load(open('$AJ')) if '$AJ' else {}
for r, v in aj.items(): p.POS[r] = tuple(v) + ('ajuste',)
p.main()" > /dev/null)
cd "$AQUI"
python3 faixa.py "$P" sinais "$P"
python3 exporta_dsn.py "$P" "$T/$N.dsn"
bash freerouting.sh "$T/$N.dsn" "$T/$N.ses" "$T/$N.log"
python3 importa_ses.py "$P" "$T/$N.ses" "$T/$N.kicad_pcb"
python3 faixa.py "$T/$N.kicad_pcb" gnd "$T/$N.kicad_pcb"
python3 plano_gnd.py "$T/$N.kicad_pcb" "$T/hardware/modulo1/$N.kicad_pcb"
cd "$T/hardware/modulo1"
kicad-cli pcb drc --schematic-parity --severity-all --format json -o "$T/$N.drc.json" "$N.kicad_pcb" > /dev/null 2>&1 || true
python3 - "$T/$N.drc.json" <<'PY'
import json, sys
from collections import Counter
d = json.load(open(sys.argv[1]))
v = [x for x in d['violations'] if not x['type'].startswith('silk')
     and not (x['type'] == 'clearance' and all('PTH pad' in i['description'] for i in x['items']))]
print('abertos', len(d['unconnected_items']), '| paridade', len(d['schematic_parity']),
      '| outras', dict(Counter(x['type'] for x in v)))
for x in d['unconnected_items'] + v:
    print('  ', x['type'], '|', ' / '.join(i['description'][:50] for i in x['items']))
PY
