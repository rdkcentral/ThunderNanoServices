# If not stated otherwise in this file or this component's LICENSE file the
# following copyright and licenses apply:
#
# Copyright 2026 Metrological
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
# http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.

cmake_minimum_required(VERSION 3.15)

project(PrivateComRPCClient)

find_package(Thunder)

project_version(1.0.0)

set(MODULE_NAME ${NAMESPACE}${PROJECT_NAME})

message("Setup ${MODULE_NAME} v${PROJECT_VERSION}")

find_package(${NAMESPACE}Plugins REQUIRED)
find_package(CompileSettingsDebug CONFIG REQUIRED)

add_library(${MODULE_NAME} SHARED
    PrivateComRPCClient.cpp
    Module.cpp
)

set_target_properties(${MODULE_NAME} PROPERTIES
    CXX_STANDARD ${CXX_STD}
    CXX_STANDARD_REQUIRED YES
)

target_link_libraries(${MODULE_NAME}
    PRIVATE
        CompileSettingsDebug::CompileSettingsDebug
        ${NAMESPACE}Plugins::${NAMESPACE}Plugins
)

install(TARGETS ${MODULE_NAME}
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/${STORAGE_DIRECTORY}/plugins
    COMPONENT ${NAMESPACE}_Runtime
)

set(PLUGIN_PRIVATECOMRPCCLIENT_STARTMODE "Deactivated" CACHE STRING
    "Startup mode of the PrivateComRPCClient plugin")

set(PLUGIN_PRIVATECOMRPCCLIENT_RESUMED false CACHE BOOL
    "Start PrivateComRPCClient in resumed state")

set(PLUGIN_PRIVATECOMRPCCLIENT_SERVER_CALLSIGN "PrivateComRPCTest" CACHE STRING
    "Callsign of the plugin providing IPrivateComRPC that PrivateComRPCClient connects to")

# The client connects to the server's private COM-RPC communicator, so by default it uses the same
# endpoint as the server (PLUGIN_PRIVATECOMRPCTEST_COMMUNICATOR, defined by the parent CMakeLists.txt).
if(DEFINED PLUGIN_PRIVATECOMRPCTEST_COMMUNICATOR)
    set(_PRIVATECOMRPC_DEFAULT_ENDPOINT "${PLUGIN_PRIVATECOMRPCTEST_COMMUNICATOR}")
else()
    set(_PRIVATECOMRPC_DEFAULT_ENDPOINT "/tmp/privatecomrpctest")
endif()

set(PLUGIN_PRIVATECOMRPCCLIENT_ENDPOINT "${_PRIVATECOMRPC_DEFAULT_ENDPOINT}" CACHE STRING
    "Private COM-RPC endpoint PrivateComRPCClient connects to. Must match PLUGIN_PRIVATECOMRPCTEST_COMMUNICATOR")

write_config()