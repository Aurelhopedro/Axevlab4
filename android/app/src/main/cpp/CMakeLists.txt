# android/app/src/main/cpp/CMakeLists.txt
# Ponto de entrada CMake para o Gradle/AGP (externalNativeBuild).
# Delega ao CMakeLists.txt raiz com BIO_ANDROID=ON.

cmake_minimum_required(VERSION 3.22.1)
project(microcosm_android_wrapper)

# Inclui o CMakeLists.txt raiz do projecto com BIO_ANDROID activo.
# O CMAKE_SOURCE_DIR aqui aponta para esta pasta; usamos o caminho relativo ao raiz do repo.
set(BIO_ANDROID ON CACHE BOOL "" FORCE)
set(BIO_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(BIO_NATIVE OFF CACHE BOOL "" FORCE)

# Caminho para o raiz do repositório (5 níveis acima)
get_filename_component(REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../../.." ABSOLUTE)

add_subdirectory("${REPO_ROOT}" "${CMAKE_CURRENT_BINARY_DIR}/root_build")
