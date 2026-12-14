openrtm_idl_compile_all(ServiceTransportSample ServiceInterop.idl
  "-I${CMAKE_CURRENT_SOURCE_DIR}" ServiceInterop "")
add_library(LoopbackServiceTransport MODULE LoopbackServiceTransport.cpp
  ${ServiceTransportSample_IDLSKEL})
openrtm_common_set_compile_props(LoopbackServiceTransport)
openrtm_include_rtm(LoopbackServiceTransport)
target_compile_definitions(LoopbackServiceTransport PRIVATE ${ORB_C_FLAGS_LIST} ${COIL_C_FLAGS_LIST})
target_compile_definitions(LoopbackServiceTransport PRIVATE OMNI_UNLOADABLE_STUBS)
if(WIN32)
  target_compile_definitions(LoopbackServiceTransport PRIVATE RTM_SKEL_IMPORT_SYMBOL)
  target_link_libraries(LoopbackServiceTransport PRIVATE ${RTCSKEL_PROJECT_NAME})
endif()
target_include_directories(LoopbackServiceTransport PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
target_link_directories(LoopbackServiceTransport PRIVATE ${ORB_LINK_DIR})
target_link_libraries(LoopbackServiceTransport PRIVATE ${RTM_PROJECT_NAME} ${ORB_LIBRARIES} ${RTM_LINKER_OPTION})
add_dependencies(LoopbackServiceTransport ServiceTransportSample_IDLTGT)
set_target_properties(LoopbackServiceTransport PROPERTIES PREFIX "")
install(TARGETS LoopbackServiceTransport
  LIBRARY DESTINATION ${INSTALL_RTM_EXAMPLE_SHAREDLIB_DIR}
  RUNTIME DESTINATION ${INSTALL_RTM_EXAMPLE_SHAREDLIB_DIR} COMPONENT examples)
