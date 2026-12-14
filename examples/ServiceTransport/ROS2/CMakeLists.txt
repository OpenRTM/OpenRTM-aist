cmake_minimum_required(VERSION 3.16)
project(OpenRTMROS2ServiceTransport LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(fastcdr REQUIRED)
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
target_link_libraries(ROS2AddTwoIntsServiceTransport PRIVATE openrtm_service "${DDS_SERVICE_TRANSPORT_LIBRARY}" fastcdr)
target_include_directories(ROS2AddTwoIntsServiceTransport PRIVATE "${OPENRTM_SOURCE_DIR}/src/ext/transport")

set_target_properties(ROS2AddTwoIntsServiceTransport PROPERTIES PREFIX "")
include(CTest)
if(BUILD_TESTING)
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  find_package(Threads REQUIRED)
  add_executable(ROS2AddTwoIntsTests ROS2AddTwoIntsTests.cpp "${CMAKE_CURRENT_BINARY_DIR}/AddTwoIntsSK.cc")
  target_link_libraries(ROS2AddTwoIntsTests PRIVATE openrtm_service Threads::Threads)
  add_dependencies(ROS2AddTwoIntsTests ROS2AddTwoIntsServiceTransport)
  add_test(NAME ROS2AddTwoIntsInterop COMMAND ${Python3_EXECUTABLE}
    "${CMAKE_CURRENT_SOURCE_DIR}/test_ros2_interop.py"
    $<TARGET_FILE:ROS2AddTwoIntsTests> $<TARGET_FILE:ROS2AddTwoIntsServiceTransport>)
  set_tests_properties(ROS2AddTwoIntsInterop PROPERTIES TIMEOUT 90)
endif()

if(BUILD_TESTING)
  set(FASTRTPS_TRANSPORT_LIBRARY "" CACHE FILEPATH "Existing FastRTPSTransport shared module")
  set(ROS2_TRANSPORT_LIBRARY "" CACHE FILEPATH "Existing ROS2Transport shared module")
  if(EXISTS "${DDS_SERVICE_TRANSPORT_LIBRARY}" AND EXISTS "${ROS2_TRANSPORT_LIBRARY}")
    find_package(Threads REQUIRED)
    if(OPENRTM_DDS_BACKEND STREQUAL "FastDDS")
      find_package(fastdds 3 REQUIRED CONFIG)
      set(native_dds_library fastdds)
    else()
      find_package(fastrtps REQUIRED)
      set(native_dds_library fastrtps)
    endif()
    add_executable(ROS2CoexistenceTests ROS2CoexistenceTests.cpp "${CMAKE_CURRENT_BINARY_DIR}/AddTwoIntsSK.cc")
    target_link_libraries(ROS2CoexistenceTests PRIVATE openrtm_service Threads::Threads "${DDS_SERVICE_TRANSPORT_LIBRARY}" ${native_dds_library})
    target_include_directories(ROS2CoexistenceTests PRIVATE "${OPENRTM_SOURCE_DIR}/src/ext/transport/${OPENRTM_DDS_BACKEND}" "${OPENRTM_SOURCE_DIR}/src/ext/transport")
    if(OPENRTM_DDS_BACKEND STREQUAL "FastDDS")
      target_compile_definitions(ROS2CoexistenceTests PRIVATE OPENRTM_TEST_FASTDDS3)
    endif()
    add_dependencies(ROS2CoexistenceTests ROS2AddTwoIntsServiceTransport)
    add_test(NAME ROS2TransportServiceCoexistence COMMAND ${Python3_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/test_ros2_coexistence.py"
      $<TARGET_FILE:ROS2CoexistenceTests> "${DDS_SERVICE_TRANSPORT_LIBRARY}"
      "${ROS2_TRANSPORT_LIBRARY}" $<TARGET_FILE:ROS2AddTwoIntsServiceTransport>)
    set_tests_properties(ROS2TransportServiceCoexistence PROPERTIES TIMEOUT 120)
  endif()
endif()

add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/StandardServicesSK.cc" "${CMAKE_CURRENT_BINARY_DIR}/StandardServices.hh"
  COMMAND ${OMNIIDL} -bcxx -Wbshortcut "${CMAKE_CURRENT_SOURCE_DIR}/StandardServices.idl"
  DEPENDS StandardServices.idl WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}" VERBATIM)
add_library(ROS2StandardServiceTransport MODULE ROS2StandardServiceTransport.cpp "${CMAKE_CURRENT_BINARY_DIR}/StandardServicesSK.cc")
target_compile_definitions(ROS2StandardServiceTransport PRIVATE OMNI_UNLOADABLE_STUBS)
target_link_libraries(ROS2StandardServiceTransport PRIVATE openrtm_service "${DDS_SERVICE_TRANSPORT_LIBRARY}" fastcdr)
target_include_directories(ROS2StandardServiceTransport PRIVATE "${OPENRTM_SOURCE_DIR}/src/ext/transport")
set_target_properties(ROS2StandardServiceTransport PROPERTIES PREFIX "")

if(BUILD_TESTING)
  add_executable(ROS2StandardServicesTests ROS2StandardServicesTests.cpp "${CMAKE_CURRENT_BINARY_DIR}/StandardServicesSK.cc")
  target_link_libraries(ROS2StandardServicesTests PRIVATE openrtm_service)
  add_dependencies(ROS2StandardServicesTests ROS2StandardServiceTransport)
  add_test(NAME ROS2StandardServicesInterop COMMAND ${Python3_EXECUTABLE}
    "${CMAKE_CURRENT_SOURCE_DIR}/test_ros2_standard_services.py"
    $<TARGET_FILE:ROS2StandardServicesTests> $<TARGET_FILE:ROS2StandardServiceTransport>)
  set_tests_properties(ROS2StandardServicesInterop PROPERTIES TIMEOUT 90)
endif()
