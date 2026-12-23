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

#include <test_support/ThunderTestRuntime.h>

#include <gtest/gtest.h>
#include <qa_interfaces/IPrivateComRPC.h>

#include <chrono>

namespace Thunder {
namespace TestCore {
namespace Tests {

    namespace {

        struct ScopedSingletonDispose : public ::testing::Environment {
            void TearDown() override
            {
                Core::Singleton::Dispose();
            }
        };

        [[maybe_unused]] const ::testing::Environment* const kGlobalEnv = ::testing::AddGlobalTestEnvironment(new ScopedSingletonDispose());

        string CreatePayload(const uint32_t size)
        {
            static constexpr char Hex[] = "0123456789ABCDEF";

            string payload;
            payload.reserve(size);

            for (uint32_t index = 0; index < size; ++index) {
                payload += Hex[index % (sizeof(Hex) - 1)];
            }

            return payload;
        }

    } // namespace

    class PrivateComRPCTestSuite : public ::testing::Test {
    protected:
        static ThunderTestRuntime _runtime;

        using Engine = RPC::InvokeServerType<1, 0, 4, 1, 1>;

        // Interface obtained through the private COM-RPC endpoint (RPC::CommunicatorClient).
        QualityAssurance::IPrivateComRPC* _privateComRPC { nullptr };
        Core::ProxyType<Engine> _engine;
        Core::ProxyType<RPC::CommunicatorClient> _client;

        // Connects to the plugin's private endpoint. Returns nullptr if the connection cannot be made.
        QualityAssurance::IPrivateComRPC* OpenViaEndpoint(const uint32_t timeoutMs = 2000)
        {
            QualityAssurance::IPrivateComRPC* result = nullptr;

            _engine = Core::ProxyType<Engine>::Create();
            _client = Core::ProxyType<RPC::CommunicatorClient>::Create(
                Core::NodeId(PRIVATECOMRPCTEST_TEST_ENDPOINT),
                Core::ProxyType<Core::IIPCServer>(_engine));

            if (_client.IsValid() == true) {
                result = _client->Open<QualityAssurance::IPrivateComRPC>(PRIVATECOMRPCTEST_TEST_CLASSNAME, ~0, timeoutMs);
            }

            return result;
        }

        void CloseEndpoint()
        {
            if (_privateComRPC != nullptr) {
                _privateComRPC->Release();
                _privateComRPC = nullptr;
            }
            if (_client.IsValid() == true) {
                _client->Close(2000);
                _client.Release();
            }
            _engine.Release();
        }

        static void SetUpTestSuite()
        {
            ThunderTestRuntime::PluginConfig cfg;

            cfg.Callsign = PRIVATECOMRPCTEST_TEST_CALLSIGN;
            cfg.ClassName = PRIVATECOMRPCTEST_TEST_CLASSNAME;
            cfg.Locator = PRIVATECOMRPCTEST_TEST_LOCATOR;
            cfg.Resumed = false;
            // Same setup as the daemon config: the implementation is created through Root<>() and runs
            // in its own process because "root.mode" is "Local" inside the plugin's configuration block,
            // and the plugin opens its private COM-RPC endpoint on an explicit path (the test connects to it).
            cfg.Configuration = _T("{\"root\":{\"mode\":\"Local\"}}");
            cfg.Communicator = PRIVATECOMRPCTEST_TEST_ENDPOINT;

            const uint32_t result = _runtime.Initialize({ cfg }, PRIVATECOMRPCTEST_TEST_PLUGIN_PATH, PRIVATECOMRPCTEST_TEST_PROXYSTUB_PATH);

            ASSERT_EQ(result, Core::ERROR_NONE)
                << "ThunderTestRuntime failed to initialise (error "
                << result << ")";
        }

        static void TearDownTestSuite()
        {
            _runtime.Deinitialize();
        }

        void SetUp() override
        {
            _privateComRPC = OpenViaEndpoint();

            ASSERT_NE(_privateComRPC, nullptr)
                << "IPrivateComRPC must be accessible through the private endpoint " PRIVATECOMRPCTEST_TEST_ENDPOINT;
        }

        void TearDown() override
        {
            CloseEndpoint();
        }
    };

    ThunderTestRuntime PrivateComRPCTestSuite::_runtime;

    TEST_F(PrivateComRPCTestSuite, InterfaceIsAvailableThroughPrivateEndpoint)
    {
        EXPECT_NE(_privateComRPC, nullptr);
    }

    // This one deliberately uses the regular (master communicator) lookup, to show the interface is
    // also reachable that way. It does not exercise the private endpoint.
    TEST_F(PrivateComRPCTestSuite, OutOfProcessInterfaceIsAvailableByCallsign)
    {
        QualityAssurance::IPrivateComRPC* byCallsign = _runtime.QueryInterfaceByCallsign<QualityAssurance::IPrivateComRPC>(PRIVATECOMRPCTEST_TEST_CALLSIGN);

        ASSERT_NE(byCallsign, nullptr);
        byCallsign->Release();
    }

    TEST_F(PrivateComRPCTestSuite, SmallPayloadIsProcessedThroughPrivateEndpoint)
    {
        const string payload(_T("0123456789ABCDEF"));

        string response;

        const Core::hresult result = _privateComRPC->ProcessLargeData(payload, 0, true, response);

        EXPECT_EQ(result, Core::ERROR_NONE) << "Private COM-RPC call must succeed through the private endpoint";
        EXPECT_EQ(response, payload);
    }

    TEST_F(PrivateComRPCTestSuite, LargePayloadIsProcessed)
    {
        constexpr uint32_t PayloadSize = 60 * 1024;

        const string payload = CreatePayload(PayloadSize);

        string response;

        const Core::hresult result = _privateComRPC->ProcessLargeData(payload, 0, true, response);

        EXPECT_EQ(result, Core::ERROR_NONE);
        EXPECT_EQ(response.size(), payload.size());
        EXPECT_EQ(response, payload);
    }

    TEST_F(PrivateComRPCTestSuite, DelayedLargePayloadIsProcessed)
    {
        constexpr uint32_t PayloadSize = 60 * 1024;
        constexpr uint32_t DelayMs = 2000;
        // Small tolerance so the check does not depend on strict real-time sleep behaviour.
        constexpr int64_t ToleranceMs = 50;

        const string payload = CreatePayload(PayloadSize);

        string response;

        const auto start = std::chrono::steady_clock::now();

        const Core::hresult result = _privateComRPC->ProcessLargeData(payload, DelayMs, true, response);

        const auto end = std::chrono::steady_clock::now();

        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);

        EXPECT_EQ(result, Core::ERROR_NONE);
        EXPECT_EQ(response, payload);

        EXPECT_GE(elapsed.count(), static_cast<int64_t>(DelayMs) - ToleranceMs);
    }

    TEST_F(PrivateComRPCTestSuite, PayloadCanBeProcessedWithoutEcho)
    {
        const string payload = CreatePayload(1024);

        string response;

        const Core::hresult result = _privateComRPC->ProcessLargeData(payload, 0, false, response);

        EXPECT_EQ(result, Core::ERROR_NONE);
        EXPECT_TRUE(response.empty());
    }

    // Keep this test last: it deactivates and reactivates the plugin that the other tests share.
    TEST_F(PrivateComRPCTestSuite, EndpointIsClosedAfterDeactivateAndReopenedAfterActivate)
    {
        Core::ProxyType<PluginHost::IShell> shell = _runtime.GetShell(PRIVATECOMRPCTEST_TEST_CALLSIGN);
        ASSERT_TRUE(shell.IsValid());

        // Drop the connection made by SetUp before deactivating.
        CloseEndpoint();

        ASSERT_EQ(shell->Deactivate(PluginHost::IShell::reason::REQUESTED), Core::ERROR_NONE);
        EXPECT_EQ(shell->State(), PluginHost::IShell::state::DEACTIVATED);

        // The endpoint is closed with the plugin, so a new connection must fail.
        EXPECT_EQ(OpenViaEndpoint(500), nullptr);
        CloseEndpoint();

        ASSERT_EQ(shell->Activate(PluginHost::IShell::reason::REQUESTED), Core::ERROR_NONE);

        // After reactivation the endpoint is back and works again.
        _privateComRPC = OpenViaEndpoint();
        ASSERT_NE(_privateComRPC, nullptr);

        string response;
        EXPECT_EQ(_privateComRPC->ProcessLargeData(_T("after reactivate"), 0, true, response), Core::ERROR_NONE);
        EXPECT_EQ(response, _T("after reactivate"));
    }

} // namespace Tests
} // namespace TestCore
} // namespace Thunder