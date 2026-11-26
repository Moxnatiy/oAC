# kscommon: the engine's ksCommon library, one file per object of
# ksCommon.lib (docs/functions/ksCommon.md, docs/reference/kscommon-functions.md).
add_library(oac_kscommon STATIC
  src/string_utility.cpp
  src/path.cpp
  src/folder_encrypter.cpp
  src/simple_file_encrypter.cpp
  src/ini_reader.cpp
  src/md5_checksum.cpp
  src/json_writer.cpp
  src/tag_document_reader.cpp
  src/ks_timer.cpp
  src/kssystem.cpp
  src/file_change_observer.cpp
  src/pid_controller.cpp)
target_include_directories(oac_kscommon PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(oac_kscommon PUBLIC oac_core oac_config oac_vfs oac_os PRIVATE oac_flags oac_fp)
