#!/usr/bin/env bash
# Roda os testes do PC fora do ESP-IDF, com duas instrumentações que o alvo linux não dá:
#   - comportamento indefinido vira falha imediata (estouro de inteiro, conversão de double fora da faixa, índice fora do
#     vetor), sem precisar da biblioteca libubsan;
#   - cobertura por arquivo, com as linhas nunca executadas.
# O cJSON vem de test/host/managed_components: rode test/rodar_testes_host.sh uma vez antes.
set -euo pipefail

raiz="$(cd "$(dirname "$0")/.." && pwd)"
idf="${IDF_PATH:-$HOME/.espressif/v6.1/esp-idf}"
saida="$raiz/test/build_qualidade"
cjson="$(dirname "$(find "$raiz/test/host/managed_components" -name cJSON.c | head -1)")"

mkdir -p "$saida"
cd "$saida"

cat > unity_config.h <<'FIM'
#pragma once
#define UNITY_INCLUDE_DOUBLE
#define UNITY_SUPPORT_64
FIM
cat > principal.c <<'FIM'
void app_main(void);
void setUp(void) {}
void tearDown(void) {}
int main(void) { app_main(); return 0; }
FIM

inclui=(-I. "-I$raiz/components/mu_nucleo/include" "-I$raiz/components/mu_mock/include"
        "-I$raiz/components/mu_protocolo/include" "-I$raiz/test/host/main" "-I$idf/components/unity/unity/src" "-I$cjson"
        -DUNITY_INCLUDE_CONFIG_H -D_GNU_SOURCE -DCJSON_NESTING_LIMIT=8)
produto=("$raiz"/components/mu_nucleo/*.c "$raiz/components/mu_mock/mu_mock.c" "$raiz/components/mu_protocolo/mu_servico.c")
# Ganchos de test_protocolo.c, como em test/host/main/CMakeLists.txt.
ligacao=(-Wl,--wrap=mu_detector_alpha_q32 -Wl,--wrap=cJSON_IsFalse)
apoio=("$raiz"/test/host/main/*.c "$idf/components/unity/unity/src/unity.c" "$cjson/cJSON.c" principal.c)

echo "== comportamento indefinido"
gcc -std=gnu17 -O1 -g "${inclui[@]}" \
    -fsanitize=undefined,float-cast-overflow,float-divide-by-zero,bounds-strict -fsanitize-trap=all \
    -fstack-protector-all -D_FORTIFY_SOURCE=2 \
    "${produto[@]}" "${apoio[@]}" "${ligacao[@]}" -lm -o testes_indefinido
./testes_indefinido | tail -2

echo "== cobertura"
find . -name '*.gcda' -delete
gcc -std=gnu17 -O0 -g --coverage "${inclui[@]}" "${produto[@]}" "${apoio[@]}" "${ligacao[@]}" -lm -o testes_cobertura
./testes_cobertura > /dev/null
for arquivo in testes_cobertura-mu_*.gcda; do
    gcov -b -c "$arquivo" > relatorio.txt 2> /dev/null
    awk '/^File .*components.*\.c/ {n = $2; gsub(/.*\//, "", n); gsub(/\x27/, "", n)}
         /^Lines executed/ {if (n) l = $2}
         /^Taken at least once/ {if (n) {sub(/Taken at least once:/, "", $0); printf "%-18s linhas %-16s ramos %s\n", n, l, $0; n = ""}}' relatorio.txt
done | sed 's/executed://' | sort -u
if [ "${1:-}" = "--linhas" ]; then
    for arquivo in mu_*.c.gcov; do
        grep '#####' "$arquivo" | sed -E 's/^ *#####: *([0-9]+): */\1: /' | grep -vE ': *[{}]$' | sed "s/^/${arquivo%.gcov}:/" || true
    done
fi
