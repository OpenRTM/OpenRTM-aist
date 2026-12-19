cmake_minimum_required(VERSION 3.16)

project (ROS2Transport
	VERSION ${RTM_VERSION}
	LANGUAGES C CXX)


if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
	add_compile_options(-Wall -Wextra -Wpedantic)
endif()



if(NOT FASTDDS_ENABLE)
  find_package(rclcpp REQUIRED)
endif()
find_package(std_msgs REQUIRED)
find_package(geometry_msgs REQUIRED)
find_package(sensor_msgs REQUIRED)
find_package(fastcdr REQUIRED)
find_package(Threads REQUIRED)
if(FASTDDS_ENABLE)
	find_package(fastdds REQUIRED CONFIG)
else()
	find_package(fastrtps REQUIRED)
endif()



link_directories(${ORB_LINK_DIR})
add_definitions(${ORB_C_FLAGS_LIST})

if(WIN32)
	add_definitions(-DNOGDI)
	add_definitions(-DRTM_SKEL_IMPORT_SYMBOL)
endif()


set(target ROS2Transport)

set(srcs ROS2Transport.cpp ROS2Transport.h ROS2MessageInfo.cpp ROS2MessageInfo.h ROS2Serializer.cpp ROS2Serializer.h ROS2ServiceTransport.h ROS2ActionTransport.h)

set(INSTALL_ROS2TRANSPORT_LIB_DIR ${INSTALL_RTM_EXT_DIR}/transport)
set(INSTALL_ROS2TRANSPORT_INCLUDE_DIR ${INSTALL_RTM_INCLUDE_DIR}/rtm/ext)
if(FASTDDS_ENABLE)
	set(INSTALL_FASTDDSTRANSPORT_LIB FastDDSTransport)
	set(INSTALL_ROS2TRANSPORT_DDS_LIB FastDDSTransport)
else()
	set(INSTALL_FASTRTPSTRANSPORT_LIB FastRTPSTransport)
	set(INSTALL_ROS2TRANSPORT_DDS_LIB FastRTPSTransport)
endif()

if(VXWORKS AND NOT RTP)
	if(FASTDDS_ENABLE)
		set(libs ${RTCSKEL_PROJECT_NAME} fastcdr fastdds)
	else()
		set(libs ${RTCSKEL_PROJECT_NAME} fastcdr fastrtps)
	endif()
	add_executable(${target} ${srcs})
	openrtm_common_set_compile_props(${target})
	openrtm_set_link_props_shared(${target})
	openrtm_include_rtm(${target})
	target_include_directories(${target}
		PRIVATE ${PROJECT_SOURCE_DIR}/..)
		if(FASTDDS_ENABLE)
			target_include_directories(${target} SYSTEM
				PUBLIC ${rclcpp_INCLUDE_DIRS}
				PUBLIC ${rmw_fastrtps_cpp_INCLUDE_DIRS}
				PUBLIC ${std_msgs_INCLUDE_DIRS}
				PUBLIC ${geometry_msgs_INCLUDE_DIRS}
				PUBLIC ${sensor_msgs_INCLUDE_DIRS})
		else()
			target_include_directories(${target} SYSTEM
				PUBLIC ${rclcpp_INCLUDE_DIRS}
				PUBLIC ${rmw_fastrtps_cpp_INCLUDE_DIRS}
				PUBLIC ${std_msgs_INCLUDE_DIRS}
				PUBLIC ${geometry_msgs_INCLUDE_DIRS}
				PUBLIC ${sensor_msgs_INCLUDE_DIRS})
		endif()
	target_link_libraries(${target} ${libs})


	target_compile_definitions(${target} PRIVATE STD_MSGS_VERSION_MAJOR=${std_msgs_VERSION_MAJOR} 
								GEOMETORY_MSGS_VERSION_MAJOR=${geometry_msgs_VERSION_MAJOR} 
								SENSOR_MSGS_VERSION_MAJOR=${sensor_msgs_VERSION_MAJOR} 
								STD_MSGS_VERSION_MINOR=${std_msgs_VERSION_MINOR} 
								GEOMETORY_MSGS_VERSION_MINOR=${geometry_msgs_VERSION_MINOR} 
								SENSOR_MSGS_VERSION_MINOR=${sensor_msgs_VERSION_MINOR})
	if(FASTDDS_ENABLE OR rclcpp_VERSION_MAJOR GREATER 1)
		set_target_properties(${target} PROPERTIES
			POSITION_INDEPENDENT_CODE ON
			CXX_STANDARD 14
			CXX_EXTENSIONS OFF
			CXX_STANDARD_REQUIRED ON
		)
	endif()

	install(TARGETS ${target} LIBRARY DESTINATION ${INSTALL_ROS2TRANSPORT_LIB_DIR}
				ARCHIVE DESTINATION ${INSTALL_ROS2TRANSPORT_LIB_DIR}
				RUNTIME DESTINATION ${INSTALL_ROS2TRANSPORT_LIB_DIR}
				COMPONENT ext)
else()
	if(FASTDDS_ENABLE)
		set(libs ${RTM_PROJECT_NAME} ${ORB_LIBRARIES} ${DATATYPE_FACTORIES} FastDDSTransport
			${rclcpp_LIBRARIES}
			${std_msgs_LIBRARIES__rosidl_typesupport_fastrtps_cpp}
			${geometry_msgs_LIBRARIES__rosidl_typesupport_fastrtps_cpp}
			${sensor_msgs_LIBRARIES__rosidl_typesupport_fastrtps_cpp}
			fastcdr fastdds)
	else()
		set(libs ${RTM_PROJECT_NAME} ${ORB_LIBRARIES} ${DATATYPE_FACTORIES} FastRTPSTransport
			${rclcpp_LIBRARIES}
			${std_msgs_LIBRARIES__rosidl_typesupport_fastrtps_cpp}
			${geometry_msgs_LIBRARIES__rosidl_typesupport_fastrtps_cpp}
			${sensor_msgs_LIBRARIES__rosidl_typesupport_fastrtps_cpp}
			fastcdr fastrtps)
	endif()
	add_library(${target} SHARED ${srcs})
	openrtm_common_set_compile_props(${target})
	openrtm_include_rtm(${target})
	openrtm_set_link_props_shared(${target})
	target_include_directories(${target}
		PRIVATE ${PROJECT_SOURCE_DIR}/..)
	if(FASTDDS_ENABLE)
		target_include_directories(${target} SYSTEM
					PUBLIC ${rclcpp_INCLUDE_DIRS}
					PUBLIC ${rmw_fastrtps_cpp_INCLUDE_DIRS}
					PUBLIC ${std_msgs_INCLUDE_DIRS}
					PUBLIC ${geometry_msgs_INCLUDE_DIRS}
					PUBLIC ${sensor_msgs_INCLUDE_DIRS})
	else()
		target_include_directories(${target} SYSTEM
					PUBLIC ${rclcpp_INCLUDE_DIRS}
					PUBLIC ${rmw_fastrtps_cpp_INCLUDE_DIRS}
					PUBLIC ${std_msgs_INCLUDE_DIRS}
					PUBLIC ${geometry_msgs_INCLUDE_DIRS}
					PUBLIC ${sensor_msgs_INCLUDE_DIRS})
	endif()
	target_link_libraries(${target} PRIVATE ${libs} ${RTM_LINKER_OPTION})
	target_compile_definitions(${target} PRIVATE STD_MSGS_VERSION_MAJOR=${std_msgs_VERSION_MAJOR} 
								GEOMETORY_MSGS_VERSION_MAJOR=${geometry_msgs_VERSION_MAJOR} 
								SENSOR_MSGS_VERSION_MAJOR=${sensor_msgs_VERSION_MAJOR} 
								STD_MSGS_VERSION_MINOR=${std_msgs_VERSION_MINOR} 
								GEOMETORY_MSGS_VERSION_MINOR=${geometry_msgs_VERSION_MINOR} 
								SENSOR_MSGS_VERSION_MINOR=${sensor_msgs_VERSION_MINOR})
	if(FASTDDS_ENABLE OR rclcpp_VERSION_MAJOR GREATER 1)
		set_target_properties(${target} PROPERTIES
			POSITION_INDEPENDENT_CODE ON
			CXX_STANDARD 14
			CXX_EXTENSIONS OFF
			CXX_STANDARD_REQUIRED ON
		)
	endif()
	set_target_properties(${target} PROPERTIES PREFIX "")


	install(TARGETS ${target} LIBRARY DESTINATION ${INSTALL_ROS2TRANSPORT_LIB_DIR}
				ARCHIVE DESTINATION ${INSTALL_ROS2TRANSPORT_LIB_DIR}
				RUNTIME DESTINATION ${INSTALL_ROS2TRANSPORT_LIB_DIR}
				COMPONENT ext)
endif()


configure_file(${CMAKE_CURRENT_SOURCE_DIR}/install_manifest.txt.in ${PROJECT_BINARY_DIR}/install_manifest.txt @ONLY)
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/install_manifest.txt.in ${CMAKE_BINARY_DIR}/install_manifest.txt @ONLY)

install(FILES ROS2MessageInfo.h ROS2Serializer.h ROS2ServiceTransport.h ROS2ActionTransport.h DESTINATION ${INSTALL_ROS2TRANSPORT_INCLUDE_DIR}/ROS2Transport COMPONENT ext)
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/ROS2TransportConfig.cmake.in ${PROJECT_BINARY_DIR}/ROS2TransportConfig.cmake @ONLY)
if(UNIX)
	install(FILES ${PROJECT_BINARY_DIR}/ROS2TransportConfig.cmake DESTINATION ${INSTALL_ROS2TRANSPORT_CMAKE_DIR} COMPONENT cmakefiles)
else()
	install(FILES ${PROJECT_BINARY_DIR}/ROS2TransportConfig.cmake DESTINATION ${INSTALL_RTM_CMAKE_DIR} COMPONENT cmakefiles)
endif()




if(VXWORKS)
	if(RTP)
	else(RTP)	
		set_target_properties(${target} PROPERTIES SUFFIX ".out")
	endif(RTP)
endif(VXWORKS)



set(INSTALL_ROS2TRANSPORT_DIR ${INSTALL_RTM_EXT_DIR}/transport)
set(INSTALL_SAMPLEQOSPROFILE_DIR ${INSTALL_RTM_ETC_DIR}/transport)

configure_file(
	${CMAKE_CURRENT_SOURCE_DIR}/rtc.ros2.conf.in ${PROJECT_BINARY_DIR}/rtc.ros2.conf @ONLY)
install(
	FILES ${PROJECT_BINARY_DIR}/rtc.ros2.conf
	DESTINATION ${INSTALL_RTM_ETC_DIR}/transport
	COMPONENT ext)


install(
	FILES ${CMAKE_CURRENT_SOURCE_DIR}/FastRTPsQoSExample.xml
	DESTINATION ${INSTALL_SAMPLEQOSPROFILE_DIR}
	COMPONENT ext)



configure_file(
	${CMAKE_CURRENT_SOURCE_DIR}/rtc.ros2.ssl.conf.in ${PROJECT_BINARY_DIR}/rtc.ros2.ssl.conf @ONLY)
install(
	FILES ${PROJECT_BINARY_DIR}/rtc.ros2.ssl.conf
	DESTINATION ${INSTALL_RTM_ETC_DIR}/transport
	COMPONENT ext)

install(
	FILES ${CMAKE_CURRENT_SOURCE_DIR}/mainexamplecacert.pem
	${CMAKE_CURRENT_SOURCE_DIR}/appexamplekey.pem
	${CMAKE_CURRENT_SOURCE_DIR}/appexamplecert.pem
	DESTINATION ${INSTALL_SAMPLEQOSPROFILE_DIR}
	COMPONENT ext)

if(FASTDDS_ENABLE)
  target_compile_definitions(ROS2Transport PRIVATE OPENRTM_ROS2_FASTDDS)
endif()

# Public service headers also use the common DDS endpoint API.
install(FILES ../DDSServiceEndpoint.h DESTINATION ${INSTALL_ROS2TRANSPORT_INCLUDE_DIR} COMPONENT ext)
target_include_directories(${target} PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/..>
  $<INSTALL_INTERFACE:${INSTALL_ROS2TRANSPORT_INCLUDE_DIR}>)
if(VXWORKS AND NOT RTP)
  target_link_libraries(${target} Threads::Threads)
else()
  target_link_libraries(${target} PUBLIC Threads::Threads)
endif()
