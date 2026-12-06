# android/app/src/main/cpp/CMakeLists.txt
# CMake Android — compilado pelo Gradle/AGP via externalNativeBuild.
# O root CMakeLists.txt é o ponto de entrada (path "../CMakeLists.txt" no build.gradle).
# Este ficheiro é usado como referência; o root CMakeLists detecta BIO_ANDROID e compila
# microcosm_android em vez de microcosm (desktop).

cmake_minimum_required(VERSION 3.24)

# Apenas inclui este ficheiro quando referenciado diretamente.
# A compilação real parte do root CMakeLists.txt com BIO_ANDROID=ON.
add_library(microcosm_android SHARED android_main.cpp)

find_library(log-lib log)
find_library(android-lib android)
find_library(EGL-lib EGL)
find_library(GLESv3-lib GLESv3)

target_link_libraries(microcosm_android
    ${log-lib}
    ${android-lib}
    ${EGL-lib}
    ${GLESv3-lib})

target_compile_features(microcosm_android PRIVATE cxx_std_20)
