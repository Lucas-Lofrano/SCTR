# Testes no PC (alvo linux). Rodar com test/rodar_testes_host.sh.
cmake_minimum_required(VERSION 3.22)

set(EXTRA_COMPONENT_DIRS "../../components")
# O sdkconfig deste projeto é gerado a cada compilação e não é versionado.
set(SDKCONFIG "${CMAKE_BINARY_DIR}/sdkconfig")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
idf_build_set_property(MINIMAL_BUILD ON)
project(modulo1_testes_host)
