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

#pragma once

#include "Module.h"

#include <qa_interfaces/ITestDelegatedRelease.h>

namespace Thunder {
namespace Plugin {

    // Thin plugin shell. The ITestDelegatedRelease implementation (TestDelegatedReleaseImplementation) is created
    // through _service->Root<>() so that it runs in its own process when "root.mode" is "Local" in the plugin
    // configuration block. The shell exposes the implementation through INTERFACE_AGGREGATE, so every COM-RPC
    // call (and every retained peer reference) lands in the spawned process, which is the holder side of the
    // delegated release being tested.
    class TestDelegatedRelease : public PluginHost::IPlugin {
    private:
        class Notification : public RPC::IRemoteConnection::INotification {
        public:
            Notification() = delete;
            Notification(const Notification&) = delete;
            Notification& operator=(const Notification&) = delete;

            explicit Notification(TestDelegatedRelease& parent)
                : _parent(parent)
            {
            }
            ~Notification() override = default;

        public:
            void Activated(RPC::IRemoteConnection* /* connection */) override
            {
            }
            void Deactivated(RPC::IRemoteConnection* connection) override
            {
                _parent.Deactivated(connection);
            }
            void Terminated(RPC::IRemoteConnection* /* connection */) override
            {
            }

            BEGIN_INTERFACE_MAP(Notification)
            INTERFACE_ENTRY(RPC::IRemoteConnection::INotification)
            END_INTERFACE_MAP

        private:
            TestDelegatedRelease& _parent;
        };

    public:
        TestDelegatedRelease(const TestDelegatedRelease&) = delete;
        TestDelegatedRelease& operator=(const TestDelegatedRelease&) = delete;

        TestDelegatedRelease();
        ~TestDelegatedRelease() override = default;

        BEGIN_INTERFACE_MAP(TestDelegatedRelease)
        INTERFACE_ENTRY(PluginHost::IPlugin)
        INTERFACE_AGGREGATE(QualityAssurance::ITestDelegatedRelease, _implementation)
        END_INTERFACE_MAP

    public:
        // PluginHost::IPlugin overrides.
        const string Initialize(PluginHost::IShell* service) override;
        void Deinitialize(PluginHost::IShell* service) override;
        string Information() const override { return {}; }

    private:
        void Deactivated(RPC::IRemoteConnection* connection);

    private:
        QualityAssurance::ITestDelegatedRelease* _implementation;
        uint32_t _connectionId;
        PluginHost::IShell* _service;
        Core::SinkType<Notification> _notification;
    };

} // namespace Plugin
} // namespace Thunder
