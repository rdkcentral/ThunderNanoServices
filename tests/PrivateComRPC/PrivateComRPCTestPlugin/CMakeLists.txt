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

project(PrivateComRPCTest)

find_package(Thunder)
project_version(1.0.0)

set(MODULE_NAME ${NAMESPACE}${PROJECT_NAME})

message("Setup ${MODULE_NAME} v${PROJECT_VERSION}")

find_package(${NAMESPACE}Plugins REQUIRED)
find_package(CompileSettingsDebug CONFIG REQUIRED)

add_library(${MODULE_NAME} SHARED
    PrivateComRPCTest.cpp
    PrivateComRPCTestImplementation.cpp
    Module.cpp)

set_target_properties(${MODULE_NAME} PROPERTIES
    CXX_STANDARD ${CXX_STD}
    CXX_STANDARD_REQUIRED YES)

target_link_libraries(${MODULE_NAME}
    PRIVATE
        CompileSettingsDebug::CompileSettingsDebug
        ${NAMESPACE}Plugins::${NAMESPACE}Plugins)

install(TARGETS ${MODULE_NAME}
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/${STORAGE_DIRECTORY}/plugins
    COMPONENT ${NAMESPACE}_Runtime)

set(PLUGIN_PRIVATECOMRPCTEST_STARTMODE "Deactivated"
    CACHE STRING "Startup mode of the PrivateComRPCTest plugin")
set(PLUGIN_PRIVATECOMRPCTEST_RESUMED false
    CACHE BOOL "Start PrivateComRPCTest in resumed state")
set(PLUGIN_PRIVATECOMRPCTEST_COMMUNICATOR "/tmp/privatecomrpctest"
CACHE STRING "Private COM-RPC communicator endpoint for PrivateComRPCTest")

write_config()

# ---------------------------------------------------------------------------
# In-process GTest suite for the PrivateComRPCTest plugin.
# Enable with -DPRIVATECOMRPCTEST_TESTS=ON.
# ---------------------------------------------------------------------------
option(PRIVATECOMRPCTEST_TESTS
    "Build in-process GTest suite for PrivateComRPCTest"
    OFF)

if(PRIVATECOMRPCTEST_TESTS)
    add_subdirectory(tests)
endif()