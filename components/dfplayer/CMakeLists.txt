# ~/esp/alarma_inteligente/components/dfplayer/CMakeLists.txt

idf_component_register(SRCS "dfplayer.c"
                       INCLUDE_DIRS "include"
                       REQUIRES driver) # Necesita driver para usar UART