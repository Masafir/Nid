cmake_minimum_required(VERSION 3.24)
project(Nid VERSION 1.2.1 LANGUAGES CXX RC)
if(NOT WIN32 OR NOT MSVC)
  message(FATAL_ERROR "Windows et MSVC sont requis")
endif()
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
configure_file(src/resources/nid.rc.in generated/nid.rc @ONLY)
add_executable(Nid WIN32
  src/main.cpp
  src/core/monitors.cpp
  src/core/window_ops.cpp
  src/core/layout.cpp
  src/core/guard.cpp
  src/core/settings.cpp
  src/ui/window.cpp
  src/ui/update.cpp
  src/ui/render.cpp
  src/ui/tray.cpp
  "${CMAKE_CURRENT_BINARY_DIR}/generated/nid.rc"
  app.manifest
)
target_compile_features(Nid PRIVATE cxx_std_20)
target_include_directories(Nid PRIVATE src)
target_compile_definitions(Nid PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN _WIN32_WINNT=0x0A00
  NID_VERSION=L"${PROJECT_VERSION}")
target_compile_options(Nid PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/W4;/permissive-;/EHsc;/utf-8>
  $<$<AND:$<COMPILE_LANGUAGE:CXX>,$<CONFIG:Release>>:/O2;/GL>)
target_link_options(Nid PRIVATE $<$<CONFIG:Release>:/LTCG> /MANIFEST:EMBED
  /MANIFESTINPUT:${CMAKE_CURRENT_SOURCE_DIR}/app.manifest /DELAYLOAD:winhttp.dll /DELAYLOAD:bcrypt.dll)
target_link_libraries(Nid PRIVATE delayimp d2d1 dwrite windowscodecs ole32 shell32 shlwapi user32 gdi32
  dwmapi advapi32 version shcore)
