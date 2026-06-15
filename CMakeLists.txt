################################################################################
# Para mas información de este archivo visite la pagina de cmake:
# https://cmake.org/documentation/
################################################################################

#Establece la versión mínima requerida de cmake para un proyecto.
cmake_minimum_required(VERSION 3.10)

#Establece un nombre para el proyecto
project (latino-libzytra)

if(WIN32 AND NOT MSYS)
  # Arquitectura del build
  set(TARGET_ARCH_REGEX "^.*-march[= ]([^ ]+).*$")
  set(_ALL_C_FLAGS "${CMAKE_C_FLAGS} ${CMAKE_CXX_FLAGS}")
  string(STRIP "${_ALL_C_FLAGS}" _ALL_C_FLAGS)
  if(_ALL_C_FLAGS STREQUAL "")
    set(TARGET_ARCH ${CMAKE_HOST_SYSTEM_PROCESSOR})
  else()
    string(REGEX MATCH "${TARGET_ARCH_REGEX}" TARGET_ARCH_MATCH "${_ALL_C_FLAGS}")
    if(TARGET_ARCH_MATCH)
      string(REGEX REPLACE "${TARGET_ARCH_REGEX}" "\\1" TARGET_ARCH "${_ALL_C_FLAGS}")
    else()
      set(TARGET_ARCH ${CMAKE_HOST_SYSTEM_PROCESSOR})
    endif()
  endif()

  # Establecer paths donde se instalo latino
  set(LATINO_PATH "C:/Program Files/Latino" CACHE FILEPATH "Ruta de instalacion de latino.exe")
  set(LATINO_LIBC "C:/Program Files/Latino/lib" CACHE FILEPATH "Ruta de instalacion de latino.dll")
  set(LATINO_DLL "${LATINO_LIBC}/latino.dll" CACHE FILEPATH "Ruta de latino.dll")
  set(LATINO_INCLUDE "C:/Program Files/Latino/include" CACHE FILEPATH "Ruta de instalacion de latino/include")
  if(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
    set(CMAKE_INSTALL_PREFIX "${LATINO_PATH}" CACHE PATH "Prefijo de instalacion." FORCE)
  endif()

  # Enlazar
  include_directories(${LATINO_INCLUDE})
  if(CMAKE_C_COMPILER_ID STREQUAL "GNU" AND EXISTS "${LATINO_DLL}")
    find_program(GENDEF_EXECUTABLE gendef REQUIRED)
    find_program(DLLTOOL_EXECUTABLE dlltool REQUIRED)
    set(LATINO_GNU_DEF "${CMAKE_BINARY_DIR}/latino.def")
    set(LATINO_GNU_IMPLIB "${CMAKE_BINARY_DIR}/liblatino.dll.a")
    add_custom_command(
      OUTPUT "${LATINO_GNU_DEF}" "${LATINO_GNU_IMPLIB}"
      COMMAND "${GENDEF_EXECUTABLE}" "${LATINO_DLL}"
      COMMAND "${DLLTOOL_EXECUTABLE}" -d "${LATINO_GNU_DEF}" -D latino.dll -l "${LATINO_GNU_IMPLIB}" -k
      WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
      DEPENDS "${LATINO_DLL}"
      VERBATIM
    )
    add_custom_target(latino_gnu_importlib DEPENDS "${LATINO_GNU_DEF}" "${LATINO_GNU_IMPLIB}")
  else()
    link_directories(${LATINO_LIBC})
  endif()

  message(STATUS "TARGET_ARCH: ${TARGET_ARCH}")
  message(STATUS "LATINO_PATH: ${LATINO_PATH}")
  message(STATUS "LATINO_INCLUDE: ${LATINO_INCLUDE}")
  message(STATUS "LATINO_LIBC: ${LATINO_LIBC}")
endif()

# msys
if(MSYS)
  # Path en donde esta instalado latino
  LINK_DIRECTORIES("/d/work/lenguaje-latino/latino/msys2")
endif()

#Agrega una biblioteca al proyecto utilizando los
#archivos de origen especificados.
add_library(
  latino-libzytra
  SHARED
  src/latino-libzytra.c
  src/http/internal.c
  src/http/json.c
  src/http/router.c
  src/http/static.c
  src/http/server.c
)

target_include_directories(
  latino-libzytra
  PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/include
  ${CMAKE_CURRENT_SOURCE_DIR}/src/http
)
if(WIN32 AND NOT MSYS)
  set_target_properties(latino-libzytra PROPERTIES PREFIX "" OUTPUT_NAME "latino-libzytra")
else()
  set_target_properties(latino-libzytra PROPERTIES PREFIX "" OUTPUT_NAME "libzytra")
endif()

#Vincula un objetivo a bibliotecas determinadas.
if(WIN32 AND NOT MSYS AND CMAKE_C_COMPILER_ID STREQUAL "GNU" AND EXISTS "${LATINO_DLL}")
  add_dependencies(latino-libzytra latino_gnu_importlib)
  target_link_libraries(latino-libzytra "${LATINO_GNU_IMPLIB}")
elseif(WIN32 AND NOT MSYS AND EXISTS "${LATINO_LIBC}/latino.lib")
  target_link_libraries(latino-libzytra "${LATINO_LIBC}/latino.lib")
else()
  target_link_libraries(latino-libzytra latino)
endif()

if(WIN32)
  target_link_libraries(latino-libzytra ws2_32)
endif()

# Especifica las reglas que se ejecutarán en el momento de la instalación.
if(WIN32 AND NOT MSYS)
  install(
    TARGETS latino-libzytra
    RUNTIME DESTINATION .
    LIBRARY DESTINATION .
    ARCHIVE DESTINATION lib
  )
elseif(MSYS)
  install(FILES msys-latino-libzytra.dll DESTINATION lib)
else()
  install(FILES liblatino-libzytra.so DESTINATION lib)
endif()
