cmake_minimum_required(VERSION 3.22)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  project(ROS2FibonacciActionTransport LANGUAGES C CXX)
endif()
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT TARGET minimal_build)
  add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../Minimal" minimal-dependency EXCLUDE_FROM_ALL)
endif()
find_package(fastcdr REQUIRED)
set(OPENRTM_DDS_BACKEND "FastDDS" CACHE STRING "DDS backend: FastDDS (3) or FastRTPS (2)")
if(OPENRTM_DDS_BACKEND STREQUAL "FastDDS")
  set(action_backend_name FastDDSTransport)
elseif(OPENRTM_DDS_BACKEND STREQUAL "FastRTPS")
  set(action_backend_name FastRTPSTransport)
else()
  message(FATAL_ERROR "OPENRTM_DDS_BACKEND must be FastDDS or FastRTPS")
endif()
find_library(ACTION_DDS_LIBRARY NAMES ${action_backend_name} ${action_backend_name}.so
  PATHS "${OPENRTM_BUILD_DIR}/src/ext/transport/${OPENRTM_DDS_BACKEND}" "${OPENRTM_BUILD_DIR}/src/ext/transport/${OPENRTM_DDS_BACKEND}/Release" NO_DEFAULT_PATH REQUIRED)
add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/FibonacciActionSK.cc" "${CMAKE_CURRENT_BINARY_DIR}/FibonacciAction.hh"
  COMMAND "${OMNIIDL}" -bcxx -Wbshortcut "${CMAKE_CURRENT_SOURCE_DIR}/FibonacciAction.idl"
  DEPENDS FibonacciAction.idl WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}" VERBATIM)
add_library(ROS2FibonacciActionTransport MODULE ROS2FibonacciActionTransport.cpp "${CMAKE_CURRENT_BINARY_DIR}/FibonacciActionSK.cc")
target_include_directories(ROS2FibonacciActionTransport PRIVATE "${CMAKE_CURRENT_BINARY_DIR}" "${OPENRTM_SOURCE_DIR}/src/ext/transport")
target_compile_definitions(ROS2FibonacciActionTransport PRIVATE OMNI_UNLOADABLE_STUBS)
target_link_libraries(ROS2FibonacciActionTransport PRIVATE minimal_build Threads::Threads fastcdr "${ACTION_DDS_LIBRARY}")
set_target_properties(ROS2FibonacciActionTransport PROPERTIES PREFIX "")


add_executable(FibonacciActionDemo FibonacciActionDemo.cpp "${CMAKE_CURRENT_BINARY_DIR}/FibonacciActionSK.cc")
target_include_directories(FibonacciActionDemo PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
target_link_libraries(FibonacciActionDemo PRIVATE minimal_build Threads::Threads)
add_dependencies(FibonacciActionDemo ROS2FibonacciActionTransport)

add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/RotateAbsoluteActionSK.cc" "${CMAKE_CURRENT_BINARY_DIR}/RotateAbsoluteAction.hh"
  COMMAND "${OMNIIDL}" -bcxx -Wbshortcut "${CMAKE_CURRENT_SOURCE_DIR}/RotateAbsoluteAction.idl"
  DEPENDS RotateAbsoluteAction.idl WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}" VERBATIM)
add_library(ROS2RotateAbsoluteActionTransport MODULE ROS2RotateAbsoluteActionTransport.cpp "${CMAKE_CURRENT_BINARY_DIR}/RotateAbsoluteActionSK.cc")
target_include_directories(ROS2RotateAbsoluteActionTransport PRIVATE "${CMAKE_CURRENT_BINARY_DIR}" "${OPENRTM_SOURCE_DIR}/src/ext/transport")
target_compile_definitions(ROS2RotateAbsoluteActionTransport PRIVATE OMNI_UNLOADABLE_STUBS)
target_link_libraries(ROS2RotateAbsoluteActionTransport PRIVATE minimal_build Threads::Threads fastcdr "${ACTION_DDS_LIBRARY}")
set_target_properties(ROS2RotateAbsoluteActionTransport PROPERTIES PREFIX "")

add_executable(RotateAbsoluteActionDemo RotateAbsoluteActionDemo.cpp "${CMAKE_CURRENT_BINARY_DIR}/RotateAbsoluteActionSK.cc")
target_include_directories(RotateAbsoluteActionDemo PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
target_link_libraries(RotateAbsoluteActionDemo PRIVATE minimal_build Threads::Threads)
add_dependencies(RotateAbsoluteActionDemo ROS2RotateAbsoluteActionTransport)

add_library(ROS2FibonacciActionServerTransport MODULE ROS2FibonacciActionServerTransport.cpp "${CMAKE_CURRENT_BINARY_DIR}/FibonacciActionSK.cc")
target_include_directories(ROS2FibonacciActionServerTransport PRIVATE "${CMAKE_CURRENT_BINARY_DIR}" "${OPENRTM_SOURCE_DIR}/src/ext/transport")
target_compile_definitions(ROS2FibonacciActionServerTransport PRIVATE OMNI_UNLOADABLE_STUBS)
target_link_libraries(ROS2FibonacciActionServerTransport PRIVATE minimal_build Threads::Threads fastcdr "${ACTION_DDS_LIBRARY}")
set_target_properties(ROS2FibonacciActionServerTransport PROPERTIES PREFIX "")

add_executable(FibonacciActionServerDemo FibonacciActionServerDemo.cpp "${CMAKE_CURRENT_BINARY_DIR}/FibonacciActionSK.cc")
target_include_directories(FibonacciActionServerDemo PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
target_link_libraries(FibonacciActionServerDemo PRIVATE minimal_build Threads::Threads)
add_dependencies(FibonacciActionServerDemo ROS2FibonacciActionServerTransport)
