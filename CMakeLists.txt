cmake_minimum_required(VERSION 3.21)
project(qstep LANGUAGES CXX)

add_library(qstep INTERFACE)
add_library(qstep::qstep ALIAS qstep)
target_include_directories(qstep INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_features(qstep INTERFACE cxx_std_23)

if(PROJECT_IS_TOP_LEVEL)
  include(CTest)
  if(BUILD_TESTING)
    add_subdirectory(tests)
  endif()
endif()
