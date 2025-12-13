# ~/esp/alarma_inteligente/components/storage_manager/CMakeLists.txt

idf_component_register(SRCS "storage_manager.c"
                       INCLUDE_DIRS "include"
                       REQUIRES spiffs nvs_flash)