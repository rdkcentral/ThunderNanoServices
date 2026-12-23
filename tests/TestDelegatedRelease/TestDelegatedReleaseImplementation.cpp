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

#include <qa_interfaces/ITestDelegatedRelease.h>

namespace Thunder {
namespace Plugin {

    // The real ITestDelegatedRelease implementation. It is instantiated by the TestDelegatedRelease shell through
    // _service->Root<>() and, with "root.mode" set to "Local", runs in its own process. That process is the
    // holder of the peer references; the caller (the owner of the peer) lives in the Thunder process.
    class TestDelegatedReleaseImplementation : public QualityAssurance::ITestDelegatedRelease {
    public:
        TestDelegatedReleaseImplementation(const TestDelegatedReleaseImplementation&) = delete;
        TestDelegatedReleaseImplementation& operator=(const TestDelegatedReleaseImplementation&) = delete;
        TestDelegatedReleaseImplementation(TestDelegatedReleaseImplementation&&) = delete;
        TestDelegatedReleaseImplementation& operator=(TestDelegatedReleaseImplementation&&) = delete;

        TestDelegatedReleaseImplementation() = default;
        ~TestDelegatedReleaseImplementation() override = default;

        BEGIN_INTERFACE_MAP(TestDelegatedReleaseImplementation)
        INTERFACE_ENTRY(QualityAssurance::ITestDelegatedRelease)
        END_INTERFACE_MAP

        // QualityAssurance::ITestDelegatedRelease methods.
        Core::hresult Ping(uint32_t& value /* @out */) override
        {
            value = 0x12345678;
            return Core::ERROR_NONE;
        }

        Core::hresult HoldPeer(QualityAssurance::ITestDelegatedReleasePeer* peer /* @in */) override
        {
            if (peer == nullptr) {
                return Core::ERROR_BAD_REQUEST;
            }

            // The reference is intentionally never released here, not even in the destructor. Dropping it is
            // the job of Thunder's delegated release when the COM-RPC channel to this process closes.
            peer->AddRef();

            return Core::ERROR_NONE;
        }
    };

    SERVICE_REGISTRATION(TestDelegatedReleaseImplementation, 1, 0)

} // namespace Plugin
} // namespace Thunder
