cmake_minimum_required(VERSION 3.22)

if(NOT EXISTS "${CMAKE_CURRENT_LIST_DIR}/secrets/dev_secrets.h" OR
   NOT EXISTS "${CMAKE_CURRENT_LIST_DIR}/secrets/signing_key.pem")
    message(FATAL_ERROR "Missing files in secrets/. Run: python tools/create_secrets.py")
endif()

if(NOT DEFINED PROJECT_VER)
    set(PROJECT_VER "0.2.0")
endif()
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(nighthub)
