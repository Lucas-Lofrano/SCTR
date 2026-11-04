# Testes no PC (alvo linux). Rodar com test/rodar_testes_host.sh.
cmake_minimum_required(VERSION 3.22)

# Lista explícita: mu_placa depende de drivers da placa, que não existem no alvo linux.
set(EXTRA_COMPONENT_DIRS "../../components/mu_nucleo" "../../components/mu_mock" "../../components/mu_protocolo")
# O sdkconfig deste projeto é gerado a cada compilação e não é versionado.
set(SDKCONFIG "${CMAKE_BINARY_DIR}/sdkconfig")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
idf_build_set_property(MINIMAL_BUILD ON)
project(modulo1_testes_host)
