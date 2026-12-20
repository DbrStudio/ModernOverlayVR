# Linux subset of Valve's static OpenVR loader.
add_library(openvr_api STATIC
    src/openvr_api_public.cpp src/jsoncpp.cpp
    src/vrcore/dirtools_public.cpp src/vrcore/envvartools_public.cpp
    src/vrcore/pathtools_public.cpp src/vrcore/sharedlibtools_public.cpp
    src/vrcore/hmderrors_public.cpp src/vrcore/vrpathregistry_public.cpp
    src/vrcore/strtools_public.cpp)
target_include_directories(openvr_api SYSTEM PUBLIC headers PRIVATE src src/vrcore)
target_compile_definitions(openvr_api PUBLIC OPENVR_BUILD_STATIC PRIVATE
    VR_API_PUBLIC VRCORE_NO_PLATFORM LINUX POSIX)
if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64)$")
    target_compile_definitions(openvr_api PRIVATE LINUXARM64)
elseif(CMAKE_SIZEOF_VOID_P EQUAL 8)
    target_compile_definitions(openvr_api PRIVATE LINUX64)
endif()
target_link_libraries(openvr_api PRIVATE ${CMAKE_DL_LIBS})
