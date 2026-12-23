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
#include "TestDelegatedRelease.h"

namespace Thunder {
namespace Plugin {

    namespace {
        static Metadata<TestDelegatedRelease> metadata(
            1, 0, 0,
            {},
            {},
            {}
        );
    }

    TestDelegatedRelease::TestDelegatedRelease()
        : _implementation(nullptr)
        , _connectionId(0)
        , _service(nullptr)
        , _notification(*this)
    {
    }

    const string TestDelegatedRelease::Initialize(PluginHost::IShell* service)
    {
        // No ASSERTs on runtime conditions here: in a Debug build they abort the whole Thunder process.
        // Every failure is reported through the returned string instead.
        if (service == nullptr) {
            return _T("TestDelegatedRelease: no service supplied");
        }

        string result;

        _service = service;
        _service->AddRef();
        _service->Register(&_notification);

        // Spawns TestDelegatedReleaseImplementation in its own process when "root.mode" is "Local".
        _implementation = _service->Root<QualityAssurance::ITestDelegatedRelease>(_connectionId, 2000, _T("TestDelegatedReleaseImplementation"));

        if (_implementation == nullptr) {
            result = _T("Couldn't create the TestDelegatedRelease implementation");
        } else if (_connectionId == 0) {
            // Without a remote connection the implementation lives inside Thunder, so no COM-RPC call would
            // be marshalled and no channel would ever be closed: this QA plugin would silently test nothing.
            result = _T("TestDelegatedRelease must run out-of-process. Check that \"root.mode\" is set in the plugin configuration");
        }

        // When a non-empty string is returned Thunder still calls Deinitialize(), which cleans up the
        // partial state left here.
        return (result);
    }

    void TestDelegatedRelease::Deinitialize(PluginHost::IShell* /* service */)
    {
        // Safe after a failed Initialize() (_service and/or _implementation may be unset) and safe to call twice.
        if (_service != nullptr) {
            _service->Unregister(&_notification);

            if (_implementation != nullptr) {
                RPC::IRemoteConnection* connection = (_connectionId != 0) ? _service->RemoteConnection(_connectionId) : nullptr;

                // The result is deliberately not asserted: it depends on whether another holder still has a
                // reference, which is not a programming error.
                _implementation->Release();
                _implementation = nullptr;

                // Terminating the connection closes the COM-RPC channel. That closure is what triggers the
                // delegated release of the peer references the implementation retained.
                if (connection != nullptr) {
                    connection->Terminate();
                    connection->Release();
                }
            }

            _service->Release();
            _service = nullptr;
        }

        _connectionId = 0;
    }

    void TestDelegatedRelease::Deactivated(RPC::IRemoteConnection* connection)
    {
        // Can be called on a socket thread, so deactivate on the worker pool. Without this, the death of the
        // spawned process would leave a plugin that reports as active but whose implementation is gone.
        if ((connection != nullptr) && (_service != nullptr) && (_connectionId == connection->Id())) {
            Core::IWorkerPool::Instance().Submit(PluginHost::IShell::Job::Create(_service, PluginHost::IShell::DEACTIVATED, PluginHost::IShell::FAILURE));
        }
    }

} // namespace Plugin
} // namespace Thunder
