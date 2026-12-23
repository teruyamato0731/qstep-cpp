cmake_minimum_required(VERSION 3.21)
project(qstep VERSION 0.1.0 LANGUAGES CXX)

include(GNUInstallDirs)

add_library(qstep INTERFACE)
add_library(qstep::qstep ALIAS qstep)
target_include_directories(
  qstep INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)
target_compile_features(qstep INTERFACE cxx_std_23)

option(QSTEP_INSTALL "Install qstep headers and CMake package files" ${PROJECT_IS_TOP_LEVEL})

if(QSTEP_INSTALL)
  include(CMakePackageConfigHelpers)
  set(QSTEP_INSTALL_CMAKEDIR "${CMAKE_INSTALL_DATADIR}/cmake/qstep")

  install(TARGETS qstep EXPORT qstepTargets)
  install(DIRECTORY include/qstep DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
  install(FILES LICENSE DESTINATION "${CMAKE_INSTALL_DATADIR}/licenses/qstep")
  install(EXPORT qstepTargets NAMESPACE qstep:: DESTINATION "${QSTEP_INSTALL_CMAKEDIR}")
  configure_package_config_file(
    cmake/qstepConfig.cmake.in
    "${CMAKE_CURRENT_BINARY_DIR}/qstepConfig.cmake"
    INSTALL_DESTINATION "${QSTEP_INSTALL_CMAKEDIR}"
  )
  write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/qstepConfigVersion.cmake"
    VERSION "${PROJECT_VERSION}"
    COMPATIBILITY SameMinorVersion
    ARCH_INDEPENDENT
  )
  install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/qstepConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/qstepConfigVersion.cmake"
    DESTINATION "${QSTEP_INSTALL_CMAKEDIR}")
endif()

if(PROJECT_IS_TOP_LEVEL)
  include(CTest)
  option(QSTEP_BUILD_EXAMPLES "Build runnable examples without requiring tests" OFF)
  if(BUILD_TESTING OR QSTEP_BUILD_EXAMPLES)
    add_subdirectory(examples)
  endif()
  if(BUILD_TESTING)
    add_subdirectory(tests)
  endif()
endif()
