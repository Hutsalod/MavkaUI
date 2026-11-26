cmake_minimum_required(VERSION 3.22)
project(mavkaui C)
# app.c генерується компілятором Мавки: scripts/android-run.sh
add_library(mavkaui SHARED mui_jni.c app.c ../../../../../engine/mavkaui.c)
target_include_directories(mavkaui PRIVATE ../../../../../engine)
target_compile_options(mavkaui PRIVATE -Wno-unused-function)
target_link_libraries(mavkaui log m)
