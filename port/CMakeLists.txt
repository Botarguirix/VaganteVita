cmake_minimum_required(VERSION 3.16)
if(NOT DEFINED CMAKE_TOOLCHAIN_FILE)
  set(CMAKE_TOOLCHAIN_FILE "$ENV{VITASDK}/share/vita.toolchain.cmake" CACHE PATH "toolchain")
endif()
project(VaganteVita CXX C)
include("$ENV{VITASDK}/share/vita.cmake" REQUIRED)

set(VITA_APP_NAME "Vagante")
set(VITA_TITLEID  "VGNT00001")
set(VITA_VERSION  "00.11")
set(VITA_MKSFOEX_FLAGS "${VITA_MKSFOEX_FLAGS} -d ATTRIBUTE2=12")  # memoria extendida

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_FLAGS_RELEASE "-O2 -DNDEBUG")
set(CMAKE_C_FLAGS_RELEASE "-O2 -DNDEBUG")
add_compile_options(-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -ffast-math -Wall -ffunction-sections -fdata-sections)
# Quitar el código sin uso: ejecutable más pequeño. Además, vita-elf-create (vitasdk) se cerraba con 0xC0000374 con
# ciertas disposiciones del ejecutable (18-12-2026, al añadir combat.cpp); con esto no ocurre.
add_link_options(-Wl,--gc-sections)

add_executable(vagante src/main.cpp src/vra.cpp src/log.cpp src/audio.cpp src/gfx.cpp src/ini.cpp
  src/resources.cpp src/dxt.cpp src/sf/Graphics.cpp src/sf/Text.cpp src/sf/Audio.cpp src/sf/Window.cpp src/game/proto.cpp src/game/combat.cpp src/game/palette.cpp src/game/items.cpp src/game/magic.cpp src/stb_vorbis_impl.c)
# vitaGL con el compilador de shaders bajo demanda (tools/vitagl/compilar.sh: parche y script); si no está, la del sistema.
set(VGL_LOCAL ${CMAKE_SOURCE_DIR}/../work/vitagl/libvitaGL.a)
if(EXISTS ${VGL_LOCAL})
  set(VITAGL_LIB ${VGL_LOCAL})
  add_compile_definitions(VGL_INIT_MARKS)
  message(STATUS "vitaGL: copia parcheada ${VGL_LOCAL}")
else()
  set(VITAGL_LIB vitaGL)
  message(STATUS "vitaGL: la del sistema (arranque +4 s)")
endif()
target_link_libraries(vagante
  ${VITAGL_LIB} vitashark SceShaccCgExt mathneon taihen_stub SceShaccCg_stub png16 z m
  SceGxm_stub SceDisplay_stub SceCtrl_stub SceSysmodule_stub SceCommonDialog_stub SceAppMgr_stub
  SceAudio_stub SceAudiodec_stub ScePower_stub SceKernelDmacMgr_stub SceIme_stub SceTouch_stub)

vita_create_self(eboot.bin vagante UNSAFE)
vita_create_vpk(vagante.vpk ${VITA_TITLEID} eboot.bin
  VERSION ${VITA_VERSION} NAME ${VITA_APP_NAME}
  FILE sce_sys/icon0.png sce_sys/icon0.png
  FILE sce_sys/pic0.png sce_sys/pic0.png
  FILE sce_sys/livearea/contents/bg.png sce_sys/livearea/contents/bg.png
  FILE sce_sys/livearea/contents/startup.png sce_sys/livearea/contents/startup.png
  FILE sce_sys/livearea/contents/template.xml sce_sys/livearea/contents/template.xml)
