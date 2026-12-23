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

#include "PrivateComRPCTest.h"

namespace Thunder {
namespace Plugin {

    namespace {

        static Metadata<PrivateComRPCTest> metadata(
            // Version
            1, 0, 0,
            // Preconditions
            {},
            // Terminations
            {},
            // Controls
            {}
        );
    }

    PrivateComRPCTest::PrivateComRPCTest()
        : _implementation(nullptr)
        , _connectionId(0)
        , _service(nullptr)
        , _notification(*this)
    {
        Register<JsonObject, JsonObject>(
        _T("processLargeData"),
        static_cast<uint32_t (PrivateComRPCTest::*)(
            const JsonObject&,
            JsonObject&)>(
            &PrivateComRPCTest::ProcessLargeData),
        this);
    }

    PrivateComRPCTest::~PrivateComRPCTest()
    {
        Unregister(_T("processLargeData"));
    }

    const string PrivateComRPCTest::Initialize(PluginHost::IShell* service)
    {
        ASSERT(service != nullptr);
        ASSERT(_service == nullptr);
        ASSERT(_implementation == nullptr);
        ASSERT(_connectionId == 0);

        string result;

        _service = service;
        _service->AddRef();

        _service->Register(&_notification);

        // Spawns PrivateComRPCTestImplementation in its own process when "root.mode" is "Local".
        _implementation = _service->Root<QualityAssurance::IPrivateComRPC>(_connectionId, 2000, _T("PrivateComRPCTestImplementation"));

        if (_implementation == nullptr) {
            result = _T("Couldn't create the PrivateComRPCTest implementation");
        } else if (_connectionId == 0) {
            // Without a remote connection the implementation lives inside Thunder, so no COM-RPC call
            // would ever be marshalled and this QA plugin would silently test nothing.
            result = _T("PrivateComRPCTest must run out-of-process. Check that \"root.mode\" is set in the plugin configuration");
        }

        return (result);
    }

    void PrivateComRPCTest::Deinitialize(PluginHost::IShell* service VARIABLE_IS_NOT_USED)
    {
        ASSERT(service == _service);

        _service->Unregister(&_notification);

        if (_implementation != nullptr) {
            RPC::IRemoteConnection* connection(_service->RemoteConnection(_connectionId));

            VARIABLE_IS_NOT_USED const uint32_t result = _implementation->Release();
            _implementation = nullptr;

            ASSERT((result == Core::ERROR_CONNECTION_CLOSED) || (result == Core::ERROR_DESTRUCTION_SUCCEEDED));

            if (connection != nullptr) {
                connection->Terminate();
                connection->Release();
            }
        }

        _service->Release();
        _service = nullptr;
        _connectionId = 0;
    }

    void PrivateComRPCTest::Deactivated(RPC::IRemoteConnection* connection)
    {
        // Can be called on a socket thread, so deactivate on the worker pool.
        if (_connectionId == connection->Id()) {
            ASSERT(_service != nullptr);

            Core::IWorkerPool::Instance().Submit(PluginHost::IShell::Job::Create(_service, PluginHost::IShell::DEACTIVATED, PluginHost::IShell::FAILURE));
        }
    }

    string PrivateComRPCTest::Information() const
    {
        return string();
    }

    uint32_t PrivateComRPCTest::ProcessLargeData(const JsonObject& parameters, JsonObject& response)
    {
        if (_implementation == nullptr) {
            return Core::ERROR_UNAVAILABLE;
        }

        if (parameters.HasLabel(_T("payload")) == false) {
            return Core::ERROR_BAD_REQUEST;
        }

        const string payload = parameters[_T("payload")].String();

        // The generated proxy writes a string with a 16-bit length. A longer string would trip an assert in
        // Debug builds and abort Thunder, so refuse it before it reaches the proxy.
        if (payload.length() > 0xFFFF) {
            return Core::ERROR_BAD_REQUEST;
        }

        uint32_t delayMs = 0;
        bool echo = false;

        if (parameters.HasLabel(_T("delayMs")) == true) {
            delayMs = parameters[_T("delayMs")].Number();
        }

        if (parameters.HasLabel(_T("echo")) == true) {
            echo = parameters[_T("echo")].Boolean();
        }

        string result;

        const Core::hresult status = _implementation->ProcessLargeData(payload, delayMs, echo, result);

        if (status != Core::ERROR_NONE) {
            return status;
        }

        response[_T("success")] = true;
        response[_T("sentBytes")] = static_cast<uint32_t>(payload.length());
        response[_T("receivedBytes")] = static_cast<uint32_t>(result.length());

        if (echo == true) {
            response[_T("payload")] = result;
        }

        return Core::ERROR_NONE;
    }

} // namespace Plugin
} // namespace Thunder