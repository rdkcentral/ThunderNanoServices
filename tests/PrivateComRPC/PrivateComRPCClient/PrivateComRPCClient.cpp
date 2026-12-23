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

#include "PrivateComRPCClient.h"

#include <qa_interfaces/IPrivateComRPC.h>

namespace Thunder {
namespace Plugin {

    namespace {

        // The generated COM-RPC proxy writes a string with a 16-bit length, so 65535 is the largest string it
        // can carry. Anything longer would trip an assert in Debug builds (and abort Thunder), so it is refused here.
        constexpr size_t MaxTextLength = 0xFFFF;

        // Timeout in ms for opening the private endpoint, acquiring the interface and closing the channel.
        constexpr uint32_t ConnectTimeout = 2000;

        static Metadata<PrivateComRPCClient> metadata(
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

    PrivateComRPCClient::PrivateComRPCClient()
        : _service(nullptr)
        , _callsign()
        , _endpoint()
    {
        Register<ProcessLargeDataParams, ProcessLargeDataResult>(_T("processLargeData"), &PrivateComRPCClient::ProcessLargeData, this);
    }

    PrivateComRPCClient::~PrivateComRPCClient()
    {
        Unregister(_T("processLargeData"));
    }

    const string PrivateComRPCClient::Initialize(PluginHost::IShell* service)
    {
        ASSERT(_service == nullptr);
        ASSERT(service != nullptr);

        _service = service;
        _service->AddRef();

        Config config;
        config.FromString(_service->ConfigLine());

        // Fall back to the default callsign if none is configured.
        _callsign = (config.Callsign.IsSet() && (config.Callsign.Value().empty() == false)) ? config.Callsign.Value() : string(_T("PrivateComRPCTest"));

        // The endpoint is required. Falling back to the shell lookup would hide a broken private endpoint,
        // which is exactly what this plugin is meant to detect.
        _endpoint = (config.Endpoint.IsSet() == true) ? config.Endpoint.Value() : string();

        string result;

        if (_endpoint.empty() == true) {
            result = _T("The \"endpoint\" of the private COM-RPC communicator must be configured");
        }

        return (result);
    }

    void PrivateComRPCClient::Deinitialize(PluginHost::IShell* service)
    {
        ASSERT(service == _service);

        _service->Release();
        _service = nullptr;
        _callsign.clear();
        _endpoint.clear();
    }

    string PrivateComRPCClient::Information() const
    {
        return string();
    }

    Core::hresult PrivateComRPCClient::ProcessLargeData(const ProcessLargeDataParams& params, ProcessLargeDataResult& response)
    {
        ASSERT(_service != nullptr);
        ASSERT(_endpoint.empty() == false);

        if (params.Payload.Value().length() > MaxTextLength) {
            return Core::ERROR_BAD_REQUEST;
        }

        Core::hresult result = Core::ERROR_UNAVAILABLE;

        // Connect to the server's private communicator (its "communicator" setting) instead of asking the
        // Thunder shell for the interface. The connection is made per request, because the endpoint only
        // exists while the server plugin is activated.
        Core::ProxyType<RPC::CommunicatorClient> client(Core::ProxyType<RPC::CommunicatorClient>::Create(
            Core::NodeId(_endpoint.c_str()),
            Core::ProxyType<Core::IIPCServer>(RPC::WorkerPoolInvokeServer())));

        if (client.IsValid() == true) {
            // The private endpoint ignores the class name and serves the interface by its ID.
            QualityAssurance::IPrivateComRPC* interface = client->Open<QualityAssurance::IPrivateComRPC>(_callsign, static_cast<uint32_t>(~0), ConnectTimeout);

            if (interface != nullptr) {
                string output;

                result = interface->ProcessLargeData(params.Payload.Value(), params.DelayMs.Value(), params.Echo.Value(), output);

                if (result == Core::ERROR_NONE) {
                    response.Response = output;
                }

                interface->Release();
            }

            client->Close(ConnectTimeout);
        }

        return result;
    }

} // namespace Plugin
} // namespace Thunder