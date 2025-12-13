# ~/esp/alarma_inteligente/CMakeLists.txt

cmake_minimum_required(VERSION 3.16)

# Le decimos que incluya nuestros componentes personalizados
set(EXTRA_COMPONENT_DIRS $ENV{IDF_PATH}/examples/common_components/protocol_examples_common)

set(CONFIG_PARTITION_TABLE_FILENAME "partitions.csv")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(alarma_inteligente)