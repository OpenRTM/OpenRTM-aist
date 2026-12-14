cmake_minimum_required (VERSION 3.16)

project (${RTCSKEL_PROJECT_NAME}
	VERSION ${RTM_VERSION}
	LANGUAGES CXX)

set(${PROJECT_NAME}_IDLS
	CSPPort.idl
	BasicDataType.idl
	DataPort.idl
	DataPort_OpenRTM.idl
	ExtendedDataTypes.idl
	InterfaceDataTypes.idl
	Manager.idl
	OpenRTM.idl
	RTC.idl
	SDOPackage.idl
	ExtendedFsmService.idl)

if(CORBA MATCHES "TAO")
	set(${PROJECT_NAME}_IDLS ${${PROJECT_NAME}_IDLS} DataPortUDP.idl)
endif()
if(NOT CORBA MATCHES "RtORB")
	set(${PROJECT_NAME}_IDLS ${${PROJECT_NAME}_IDLS} SharedMemory.idl)
endif()

configure_file(${PROJECT_SOURCE_DIR}/BasicDataTypeUtil.h ${PROJECT_BINARY_DIR}/BasicDataTypeUtil.h COPYONLY)
configure_file(${PROJECT_SOURCE_DIR}/BasicDataTypeUtil.cpp ${PROJECT_BINARY_DIR}/BasicDataTypeUtil.cpp COPYONLY)
configure_file(${PROJECT_SOURCE_DIR}/InterfaceDataTypesUtil.h ${PROJECT_BINARY_DIR}/InterfaceDataTypesUtil.h COPYONLY)
configure_file(${PROJECT_SOURCE_DIR}/InterfaceDataTypesUtil.cpp ${PROJECT_BINARY_DIR}/InterfaceDataTypesUtil.cpp COPYONLY)

# .idl -> .cpp
openrtm_idl_compile_all(${PROJECT_NAME} "${${PROJECT_NAME}_IDLS}" "-I${PROJECT_SOURCE_DIR}" RTM_SKEL "")

# rustorb has no built-in CosNaming stubs: generate them from the
# CosNaming.idl that comes with rustorb-idl.
if(CORBA STREQUAL "rustorb")
	add_custom_command(
		OUTPUT CosNamingRC.h CosNamingRC.cc
		COMMAND ${IDL_COMPILE_COMMAND} -bcxx ${RUSTORB_IDL_DIR}/CosNaming.idl
		DEPENDS ${RUSTORB_IDL_DIR}/CosNaming.idl
		WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
	add_custom_target(${PROJECT_NAME}_CosNaming DEPENDS CosNamingRC.h CosNamingRC.cc)
	add_dependencies(${PROJECT_NAME}_IDLTGT ${PROJECT_NAME}_CosNaming)
	set(${PROJECT_NAME}_IDLSKEL ${${PROJECT_NAME}_IDLSKEL} ${CMAKE_CURRENT_BINARY_DIR}/CosNamingRC.cc)
	set(${PROJECT_NAME}_IDLHDR ${${PROJECT_NAME}_IDLHDR} CosNamingRC.h)
endif()

# .cpp -> .o .so
link_directories(${ORB_LINK_DIR})


if(CORBA MATCHES "RtORB")
	foreach(IDLSOURCE ${${PROJECT_NAME}_IDLSKEL};${${PROJECT_NAME}_IDLSTUB})
		get_filename_component(IDLNAME ${IDLSOURCE} NAME_WE)
		add_library(${IDLNAME}_objlib OBJECT ${IDLSOURCE})
		add_library(${IDLNAME} SHARED $<TARGET_OBJECTS:${IDLNAME}_objlib>)
		openrtm_gencode_set_compile_props(${IDLNAME}_objlib)
		openrtm_gencode_set_compile_props(${IDLNAME})
		target_include_directories(${IDLNAME}_objlib SYSTEM
			PUBLIC ${PROJECT_BINARY_DIR}
			PRIVATE ${CMAKE_BINARY_DIR}/src/lib
			${CMAKE_SOURCE_DIR}/src/lib
			${ORB_INCLUDE_DIR})
		add_dependencies(${IDLNAME} ${PROJECT_NAME}_IDLTGT)
		install(TARGETS ${IDLNAME} LIBRARY DESTINATION ${INSTALL_RTM_LIB_DIR}
					ARCHIVE DESTINATION ${INSTALL_RTM_LIB_DIR}
					RUNTIME DESTINATION ${INSTALL_RTM_BIN_DIR}
					COMPONENT openrtm)

		set(RTM_IDL_LIBS ${RTM_IDL_LIBS};${IDLNAME})
		set(RTM_IDL_OBJECTS ${RTM_IDL_OBJECTS};$<TARGET_OBJECTS:${IDLNAME}_objlib>)
	endforeach()
	set(RTM_IDL_LIBS ${RTM_IDL_LIBS} PARENT_SCOPE)
	set(RTM_IDL_OBJECTS ${RTM_IDL_OBJECTS} PARENT_SCOPE)
else()
	add_library(${PROJECT_NAME}_objlib OBJECT ${${PROJECT_NAME}_IDLSKEL})
	openrtm_gencode_set_compile_props(${PROJECT_NAME}_objlib)
	target_include_directories(${PROJECT_NAME}_objlib SYSTEM
		PUBLIC ${PROJECT_BINARY_DIR}
		PRIVATE ${CMAKE_BINARY_DIR}/src/lib
		${CMAKE_SOURCE_DIR}/src/lib
		${ORB_INCLUDE_DIR})
	add_dependencies(${PROJECT_NAME}_objlib ${PROJECT_NAME}_IDLTGT)
endif()

if(WIN32)
	set(CMAKE_WINDOWS_EXPORT_ALL_SYMBOLS OFF)
	add_library(${PROJECT_NAME}-static STATIC $<TARGET_OBJECTS:${PROJECT_NAME}_objlib>)

	set(DEF_FILE_NAME ${PROJECT_NAME}.def)
	add_custom_command(TARGET ${PROJECT_NAME}-static
		POST_BUILD
		COMMAND ${Python3_EXECUTABLE} -B ${MAKE_DEF_COMMAND} $<TARGET_FILE:${PROJECT_NAME}-static> $<TARGET_FILE_BASE_NAME:${PROJECT_NAME}> ${RTM_SHORT_VERSION} ${DEF_FILE_NAME}
		BYPRODUCTS ${DEF_FILE_NAME}
		WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
	)
	set_source_files_properties(${DEF_FILE_NAME} PROPERTIES GENERATED 1)

	add_library(${PROJECT_NAME} SHARED
		$<TARGET_OBJECTS:${PROJECT_NAME}_objlib>
		${CMAKE_CURRENT_BINARY_DIR}/${DEF_FILE_NAME}
		)
	target_link_libraries(${PROJECT_NAME} PRIVATE
		${ORB_LIBRARIES} ${RTM_LINKER_OPTION})
	openrtm_set_link_props_shared(${PROJECT_NAME})
	openrtm_set_postfix(${PROJECT_NAME})
	add_dependencies(${PROJECT_NAME} ${PROJECT_NAME}-static)

	install(TARGETS ${PROJECT_NAME} LIBRARY DESTINATION ${INSTALL_RTM_LIB_DIR}
					ARCHIVE DESTINATION ${INSTALL_RTM_LIB_DIR}
					RUNTIME DESTINATION ${INSTALL_RTM_LIB_DIR}
					COMPONENT openrtm)
	install(TARGETS ${PROJECT_NAME}-static LIBRARY DESTINATION ${INSTALL_RTM_LIB_DIR}
					ARCHIVE DESTINATION ${INSTALL_RTM_LIB_DIR}
					RUNTIME DESTINATION ${INSTALL_RTM_LIB_DIR}
					COMPONENT openrtm)
endif(WIN32)

# install .idl .h
install(FILES ${${PROJECT_NAME}_IDLS} DESTINATION ${INSTALL_RTM_INCLUDE_DIR}/rtm/idl COMPONENT idl)
foreach(hdr ${${PROJECT_NAME}_IDLHDR})
	install(FILES "${PROJECT_BINARY_DIR}/${hdr}" DESTINATION ${INSTALL_RTM_INCLUDE_DIR}/rtm/idl COMPONENT headers)
endforeach()
install(FILES ${PROJECT_SOURCE_DIR}/BasicDataTypeUtil.h DESTINATION ${INSTALL_RTM_INCLUDE_DIR}/rtm/idl COMPONENT headers)
install(FILES ${PROJECT_SOURCE_DIR}/InterfaceDataTypesUtil.h DESTINATION ${INSTALL_RTM_INCLUDE_DIR}/rtm/idl COMPONENT headers)

foreach(idl ${${PROJECT_NAME}_IDLS})
	string(REGEX REPLACE ".idl" "" idl ${idl})
	if(DEPENDENCES_IDLS)
		set(DEPENDENCES_IDLS ${DEPENDENCES_IDLS}:rtm/idl/${idl})
	else()
		set(DEPENDENCES_IDLS rtm/idl/${idl})
	endif()
endforeach()

set(RTM_INCLUDE_IDLS ${DEPENDENCES_IDLS} PARENT_SCOPE)

