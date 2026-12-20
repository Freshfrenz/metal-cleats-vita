cmake_minimum_required(VERSION 3.16)

# One code base, two builds:
#   PC (Mac / Linux):  cmake -B build && cmake --build build
#   PS Vita:           cmake -B build-vita -DCMAKE_TOOLCHAIN_FILE=$VITASDK/share/vita.toolchain.cmake && cmake --build build-vita
project(MetalCleats CXX C)
if(VITA)
	include("$ENV{VITASDK}/share/vita.cmake" REQUIRED)
endif()
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
	set(CMAKE_BUILD_TYPE Release)
endif()

set(SOURCES src/main.cpp src/plat.cpp src/gfx.cpp src/level.cpp src/world.cpp src/guards.cpp src/game.cpp src/save.cpp src/audio.cpp src/story.cpp src/atmos.cpp src/photo.cpp src/radio.cpp)

if(VITA)
	set(VITA_APP_NAME "Metal Cleats")
	set(VITA_TITLEID "MCLT00001")
	set(VITA_VERSION "00.90")
	set(CMAKE_CXX_FLAGS_RELEASE "-O2 -mcpu=cortex-a9 -mfpu=neon -ffast-math")
	add_executable(metalcleats ${SOURCES})
	target_link_libraries(metalcleats
		vitaGL vitashark SceShaccCgExt mathneon taihen_stub
		SceShaccCg_stub SceAppMgr_stub SceKernelDmacMgr_stub SceGxm_stub SceDisplay_stub
		SceCtrl_stub SceCommonDialog_stub ScePower_stub SceSysmodule_stub SceIofilemgr_stub SceAudio_stub
		m stdc++)
	vita_create_self(eboot.bin metalcleats UNSAFE)
	file(GLOB_RECURSE DATA_FILES RELATIVE ${CMAKE_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/data/*)
	# The sprite sheets go in as .r16 (tools/make_r16.py): their PNG and JSON stay home.
	list(FILTER DATA_FILES EXCLUDE REGEX "^data/sprites/.*\\.(png|json)$")
	set(VPK_FILES "")
	foreach(f ${DATA_FILES})
		list(APPEND VPK_FILES FILE ${CMAKE_SOURCE_DIR}/${f} ${f})
	endforeach()
	vita_create_vpk(metalcleats.vpk ${VITA_TITLEID} eboot.bin
		VERSION ${VITA_VERSION}
		NAME ${VITA_APP_NAME}
		FILE ${CMAKE_SOURCE_DIR}/sce_sys/icon0.png sce_sys/icon0.png
		FILE ${CMAKE_SOURCE_DIR}/sce_sys/livearea/contents/bg.png sce_sys/livearea/contents/bg.png
		FILE ${CMAKE_SOURCE_DIR}/sce_sys/livearea/contents/startup.png sce_sys/livearea/contents/startup.png
		FILE ${CMAKE_SOURCE_DIR}/sce_sys/livearea/contents/template.xml sce_sys/livearea/contents/template.xml
		${VPK_FILES})
else()
	find_package(SDL2 REQUIRED)
	find_package(OpenGL REQUIRED)
	add_executable(metalcleats ${SOURCES})
	target_include_directories(metalcleats PRIVATE ${SDL2_INCLUDE_DIRS})
	target_link_libraries(metalcleats ${SDL2_LIBRARIES} OpenGL::GL)
	if(APPLE)
		target_compile_definitions(metalcleats PRIVATE GL_SILENCE_DEPRECATION)
	endif()
endif()
