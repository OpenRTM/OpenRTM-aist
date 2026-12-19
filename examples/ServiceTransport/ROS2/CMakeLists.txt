cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  project(OpenRTMROS2ServiceTransport LANGUAGES C CXX)
endif()
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(fastcdr REQUIRED)
find_package(Threads REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(OMNI REQUIRED IMPORTED_TARGET omniORB4 omniDynamic4)
find_program(OMNIIDL omniidl REQUIRED)
get_filename_component(default_source "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
set(OPENRTM_SOURCE_DIR "${default_source}" CACHE PATH "OpenRTM source tree")
set(OPENRTM_BUILD_DIR "" CACHE PATH "OpenRTM build tree (shared library)")
if(NOT EXISTS "${OPENRTM_BUILD_DIR}/src/lib/rtm/config_rtc.h")
  message(FATAL_ERROR "Specify OPENRTM_BUILD_DIR containing a built OpenRTM with ServiceTransport")
endif()
find_library(RTC_LIBRARY NAMES RTC2 PATHS "${OPENRTM_BUILD_DIR}/src/lib/rtm" NO_DEFAULT_PATH REQUIRED)
add_library(openrtm_service INTERFACE)
target_include_directories(openrtm_service INTERFACE
  "${OPENRTM_SOURCE_DIR}/src/lib" "${OPENRTM_BUILD_DIR}/src/lib"
  "${OPENRTM_SOURCE_DIR}/src/lib/coil/common" "${OPENRTM_SOURCE_DIR}/src/lib/coil/posix"
  "${OPENRTM_BUILD_DIR}/src/lib/coil" "${OPENRTM_SOURCE_DIR}/src/lib/rtm/idl"
  "${OPENRTM_BUILD_DIR}/src/lib/rtm/idl" "${CMAKE_CURRENT_BINARY_DIR}")
target_link_libraries(openrtm_service INTERFACE "${RTC_LIBRARY}" PkgConfig::OMNI)
add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/AddTwoIntsSK.cc" "${CMAKE_CURRENT_BINARY_DIR}/AddTwoInts.hh"
  COMMAND ${OMNIIDL} -bcxx -Wbshortcut "${CMAKE_CURRENT_SOURCE_DIR}/AddTwoInts.idl"
  DEPENDS AddTwoInts.idl WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}" VERBATIM)
set(OPENRTM_DDS_BACKEND "FastDDS" CACHE STRING "DDS backend: FastRTPS (DDS 2) or FastDDS (DDS 3)")
if(OPENRTM_DDS_BACKEND STREQUAL "FastDDS")
  set(dds_library_name FastDDSTransport)
elseif(OPENRTM_DDS_BACKEND STREQUAL "FastRTPS")
  set(dds_library_name FastRTPSTransport)
else()
  message(FATAL_ERROR "OPENRTM_DDS_BACKEND must be FastDDS or FastRTPS")
endif()
find_library(DDS_SERVICE_TRANSPORT_LIBRARY NAMES ${dds_library_name} ${dds_library_name}.so
  PATHS "${OPENRTM_BUILD_DIR}/src/ext/transport/${OPENRTM_DDS_BACKEND}" NO_DEFAULT_PATH REQUIRED)
add_library(ROS2AddTwoIntsServiceTransport MODULE ROS2AddTwoIntsServiceTransport.cpp
  "${CMAKE_CURRENT_BINARY_DIR}/AddTwoIntsSK.cc")
target_compile_definitions(ROS2AddTwoIntsServiceTransport PRIVATE OMNI_UNLOADABLE_STUBS)
target_link_libraries(ROS2AddTwoIntsServiceTransport PRIVATE openrtm_service "${DDS_SERVICE_TRANSPORT_LIBRARY}" fastcdr Threads::Threads)
target_include_directories(ROS2AddTwoIntsServiceTransport PRIVATE "${OPENRTM_SOURCE_DIR}/src/ext/transport")

set_target_properties(ROS2AddTwoIntsServiceTransport PROPERTIES PREFIX "")


add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/StandardServicesSK.cc" "${CMAKE_CURRENT_BINARY_DIR}/StandardServices.hh"
  COMMAND ${OMNIIDL} -bcxx -Wbshortcut "${CMAKE_CURRENT_SOURCE_DIR}/StandardServices.idl"
  DEPENDS StandardServices.idl WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}" VERBATIM)
add_library(ROS2StandardServiceTransport MODULE ROS2StandardServiceTransport.cpp "${CMAKE_CURRENT_BINARY_DIR}/StandardServicesSK.cc")
target_compile_definitions(ROS2StandardServiceTransport PRIVATE OMNI_UNLOADABLE_STUBS)
target_link_libraries(ROS2StandardServiceTransport PRIVATE openrtm_service "${DDS_SERVICE_TRANSPORT_LIBRARY}" fastcdr Threads::Threads)
target_include_directories(ROS2StandardServiceTransport PRIVATE "${OPENRTM_SOURCE_DIR}/src/ext/transport")
set_target_properties(ROS2StandardServiceTransport PROPERTIES PREFIX "")

