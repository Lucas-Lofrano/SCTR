#!/bin/bash
# Uso: FREEROUTING_JAR=/caminho/freerouting-2.5.0.jar freerouting.sh entrada.dsn saida.ses log
# Configuração isolada (não toca em ~/.config/freerouting), sem telemetria, sem neck-down e sem vias.
set -e
: "${FREEROUTING_JAR:?defina FREEROUTING_JAR}"
DIR=$(dirname "$(readlink -f "$1")"); CASA="$DIR/.freerouting_home"; mkdir -p "$CASA"
HOME="$CASA" XDG_CONFIG_HOME="$CASA/.config" timeout 1200 java -Duser.home="$CASA" -Djava.awt.headless=true \
  -jar "$FREEROUTING_JAR" -de "$1" -do "$2" -mp 300 --gui.enabled=false --profile.allow_telemetry=false \
  --usage_and_diagnostic_data.disable_analytics=true --logging.file.enabled=false \
  --router.automatic_neckdown=false --router.vias_allowed=false > "$3" 2>&1
grep -E 'Stopping|stage completed' "$3" | sed 's/.*INFO   //' | tail -1
