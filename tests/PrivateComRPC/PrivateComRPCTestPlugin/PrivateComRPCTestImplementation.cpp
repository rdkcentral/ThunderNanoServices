/*
 * If not stated otherwise in this file or this component's LICENSE file the
 * following copyright and licenses apply:
 *
 * Copyright 2026 Metrological
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include "Module.h"

#include <qa_interfaces/IPrivateComRPC.h>

#include <chrono>
#include <thread>

namespace Thunder {
namespace Plugin {

    // The real IPrivateComRPC implementation. It is instantiated by PrivateComRPCTest through
    // _service->Root<>() and, with "root.mode" set to "Local", runs in its own process.
    class PrivateComRPCTestImplementation : public QualityAssurance::IPrivateComRPC {
    public:
        PrivateComRPCTestImplementation(const PrivateComRPCTestImplementation&) = delete;
        PrivateComRPCTestImplementation& operator=(const PrivateComRPCTestImplementation&) = delete;
        PrivateComRPCTestImplementation(PrivateComRPCTestImplementation&&) = delete;
        PrivateComRPCTestImplementation& operator=(PrivateComRPCTestImplementation&&) = delete;

        PrivateComRPCTestImplementation() = default;
        ~PrivateComRPCTestImplementation() override = default;

        BEGIN_INTERFACE_MAP(PrivateComRPCTestImplementation)
        INTERFACE_ENTRY(QualityAssurance::IPrivateComRPC)
        END_INTERFACE_MAP

        // QualityAssurance::IPrivateComRPC methods.
        Core::hresult ProcessLargeData(const string& payload, const uint32_t delayMs, const bool echo, string& response /* @out */) override
        {
            if (payload.empty() == true) {
                return Core::ERROR_BAD_REQUEST;
            }

            if (delayMs > 0) {
                std::this_thread::sleep_for(std::chrono::milliseconds(delayMs));
            }

            if (echo == true) {
                response = payload;
            } else {
                response.clear();
            }

            return Core::ERROR_NONE;
        }
    };

    SERVICE_REGISTRATION(PrivateComRPCTestImplementation, 1, 0)

} // namespace Plugin
} // namespace Thunder
