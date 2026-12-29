cmake_minimum_required(VERSION 3.16)
if(NOT DEFINED CMAKE_TOOLCHAIN_FILE)
  set(CMAKE_TOOLCHAIN_FILE "$ENV{VITASDK}/share/vita.toolchain.cmake" CACHE PATH "")
endif()
project(ring-pilot C)
include("${VITASDK}/share/vita.cmake" REQUIRED)

set(TITLE_ID RPLT00001)
set(VITA_MKSFOEX_FLAGS "${VITA_MKSFOEX_FLAGS} -d PARENTAL_LEVEL=1")
add_compile_options(-Wall -Wextra -O2 -std=gnu11)

add_executable(ring-pilot src/main.c src/game.c)
target_link_libraries(ring-pilot vita2d SceGxm_stub SceDisplay_stub SceCtrl_stub SceAudio_stub SceSysmodule_stub
  SceCommonDialog_stub ScePgf_stub ScePvf_stub SceAppMgr_stub freetype png jpeg z bz2 m)

vita_create_self(eboot.bin ring-pilot)
vita_create_vpk(ring-pilot.vpk ${TITLE_ID} eboot.bin VERSION 01.00 NAME "Ring Pilot"
  FILE sce_sys/icon0.png sce_sys/icon0.png
  FILE sce_sys/pic0.png sce_sys/pic0.png
  FILE sce_sys/livearea/contents/bg.png sce_sys/livearea/contents/bg.png
  FILE sce_sys/livearea/contents/startup.png sce_sys/livearea/contents/startup.png
  FILE sce_sys/livearea/contents/template.xml sce_sys/livearea/contents/template.xml
  FILE assets/small.png assets/small.png
  FILE assets/big.png assets/big.png)
