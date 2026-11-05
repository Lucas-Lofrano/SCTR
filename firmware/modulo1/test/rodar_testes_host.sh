#!/usr/bin/env bash
# Compila e roda os testes no PC. O código de saída é diferente de zero se a compilação ou algum teste falhar.
#
# O bash -c é necessário: o script de ativação do EIM dá exit 1 se $0 não for um shell, ou seja, se for carregado
# diretamente por outro script.
exec bash -c '
    source "$HOME/.espressif/tools/activate_idf_v6.1.sh" >/dev/null || exit 1

    set -euo pipefail
    cd "$1/host"

    if [ ! -f build/CMakeCache.txt ]; then
        idf.py --preview set-target linux >/dev/null
    fi
    idf.py build >build/saida_build.log 2>&1 || { tail -40 build/saida_build.log; exit 1; }

    ./build/modulo1_testes_host.elf
' bash "$(cd "$(dirname "$0")" && pwd)"
