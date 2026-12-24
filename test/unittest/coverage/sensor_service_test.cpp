/*
 * Copyright (c) 2026 Huawei Device Co., Ltd.
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include <algorithm>

#include <gtest/gtest.h>

#include "accesstoken_kit.h"
#include "ipc_skeleton.h"
#include "ipc_object_stub.h"
#include "nativetoken_kit.h"
#include "token_setproc.h"

#include "client_info.h"
#include "sensor_agent_type.h"
#include "sensor_data_block_policy.h"
#include "sensor_service.h"

#undef LOG_TAG
#define LOG_TAG "SensorServiceTest"

namespace OHOS {
namespace Sensors {
using namespace testing::ext;
using namespace Security::AccessToken;
using Security::AccessToken::AccessTokenID;

namespace {
constexpr int32_t TEST_INVALID_PID = -1;
constexpr int32_t TEST_PID = 4321;
constexpr int32_t TEST_PID_OTHER = 8765;
constexpr int32_t TEST_TARGET_PID = 9999;
constexpr int32_t TEST_SENSOR_TYPE = SENSOR_TYPE_ID_ACCELEROMETER;
} // namespace

class SensorServiceTest : public testing::Test {
public:
    static void SetUpTestCase();
    static void TearDownTestCase();
    void SetUp();
    void TearDown();
};

void SensorServiceTest::SetUpTestCase()
{
    // A native token is required by the IsNativeToken gate in DestroySocketChannel.
    const char **perms = new (std::nothrow) const char *[1];
    if (perms == nullptr) {
        return;
    }
    perms[0] = "ohos.permission.MANAGE_SENSOR";
    TokenInfoParams infoInstance = {
        .dcapsNum = 0,
        .permsNum = 1,
        .aclsNum = 0,
        .dcaps = nullptr,
        .perms = perms,
        .acls = nullptr,
        .processName = "SensorServiceTest",
        .aplStr = "system_core",
    };
    uint64_t tokenId = GetAccessTokenId(&infoInstance);
    SetSelfTokenID(tokenId);
    AccessTokenKit::ReloadNativeTokenInfo();
    delete[] perms;
}

void SensorServiceTest::TearDownTestCase() {}

void SensorServiceTest::SetUp()
{
    SensorDataBlockPolicy::GetInstance().ClearAllBlockPolicies();
}

void SensorServiceTest::TearDown()
{
    SensorDataBlockPolicy::GetInstance().ClearAllBlockPolicies();
}

namespace {
SensorService *GetService()
{
    return SensorDelayedSpSingleton<SensorService>::GetInstance().GetRefPtr();
}

bool InSensorClients(SensorService *service, const sptr<IRemoteObject> &client)
{
    auto &clients = service->clientInfo_.sensorClients_;
    return std::find(clients.begin(), clients.end(), client) != clients.end();
}

// Simulates a remote proxy whose target process has died: it reports dead before
// the service registers a death recipient for it.
class DeadClientStub : public IPCObjectStub {
public:
    bool IsObjectDead() const override
    {
        return true;
    }
};

void SetBlockPolicyIssuedByTestPid()
{
    std::vector<int32_t> sensorTypes = { TEST_SENSOR_TYPE };
    ErrCode ret = SensorDataBlockPolicy::GetInstance().BlockSensorDataByPid(TEST_TARGET_PID, sensorTypes, TEST_PID);
    ASSERT_EQ(ret, ERR_OK);
    EXPECT_TRUE(SensorDataBlockPolicy::GetInstance().IsSensorDataBlocked(TEST_TARGET_PID, TEST_SENSOR_TYPE));
}
} // namespace

/**
 * @tc.name: SensorServiceTest_TransferClientRemoteObject_001
 * @tc.desc: Transfer a null remote object; the registration is rejected without a crash
 * @tc.type: FUNC
 */
HWTEST_F(SensorServiceTest, SensorServiceTest_TransferClientRemoteObject_001, TestSize.Level1)
{
    SensorService *service = GetService();
    ASSERT_NE(service, nullptr);
    sptr<IRemoteObject> nullClient = nullptr;
    EXPECT_EQ(service->TransferClientRemoteObject(nullClient), INVALID_POINTER);
}

/**
 * @tc.name: SensorServiceTest_TransferClientRemoteObject_002
 * @tc.desc: Transferring a client registers the death recipient before saving the client,
 *           so both the pid mapping and the broadcast list membership exist afterwards
 * @tc.type: FUNC
 */
HWTEST_F(SensorServiceTest, SensorServiceTest_TransferClientRemoteObject_002, TestSize.Level1)
{
    SensorService *service = GetService();
    ASSERT_NE(service, nullptr);
    sptr<IRemoteObject> client = new (std::nothrow) IPCObjectStub();
    ASSERT_NE(client, nullptr);
    EXPECT_EQ(service->TransferClientRemoteObject(client), ERR_OK);
    EXPECT_EQ(service->clientInfo_.FindClientPid(client), IPCSkeleton::GetCallingPid());
    EXPECT_TRUE(InSensorClients(service, client));
}

/**
 * @tc.name: SensorServiceTest_TransferClientRemoteObject_003
 * @tc.desc: Transferring the same remote object repeatedly occupies exactly one slot:
 *           registration is idempotent, so the single death notification of the object
 *           is enough to reclaim it and no dead proxy is left behind
 * @tc.type: FUNC
 */
HWTEST_F(SensorServiceTest, SensorServiceTest_TransferClientRemoteObject_003, TestSize.Level1)
{
    SensorService *service = GetService();
    ASSERT_NE(service, nullptr);
    sptr<IRemoteObject> client = new (std::nothrow) IPCObjectStub();
    ASSERT_NE(client, nullptr);
    // A misbehaving caller transfers the same object many times.
    EXPECT_EQ(service->TransferClientRemoteObject(client), ERR_OK);
    EXPECT_EQ(service->TransferClientRemoteObject(client), ERR_OK);
    EXPECT_EQ(service->TransferClientRemoteObject(client), ERR_OK);
    EXPECT_TRUE(InSensorClients(service, client));
    auto &clients = service->clientInfo_.sensorClients_;
    EXPECT_EQ(std::count(clients.begin(), clients.end(), client), 1);
    // A single deregistration reclaims the slot completely.
    EXPECT_EQ(service->DestroyClientRemoteObject(client), ERR_OK);
    EXPECT_FALSE(InSensorClients(service, client));
    // And the slot is reusable afterwards.
    EXPECT_EQ(service->TransferClientRemoteObject(client), ERR_OK);
    EXPECT_TRUE(InSensorClients(service, client));
    service->clientInfo_.DestroySensorClient(client);
    service->clientInfo_.DestroyClientPid(client);
}

/**
 * @tc.name: SensorServiceTest_TransferClientRemoteObject_004
 * @tc.desc: Transferring an already dead remote object is rejected and consumes no slot
 * @tc.type: FUNC
 */
HWTEST_F(SensorServiceTest, SensorServiceTest_TransferClientRemoteObject_004, TestSize.Level1)
{
    SensorService *service = GetService();
    ASSERT_NE(service, nullptr);
    sptr<IRemoteObject> deadClient = new (std::nothrow) DeadClientStub();
    ASSERT_NE(deadClient, nullptr);
    EXPECT_EQ(service->TransferClientRemoteObject(deadClient), INVALID_POINTER);
    EXPECT_FALSE(InSensorClients(service, deadClient));
    EXPECT_EQ(service->clientInfo_.FindClientPid(deadClient), TEST_INVALID_PID);
}

/**
 * @tc.name: SensorServiceTest_TransferClientRemoteObject_005
 * @tc.desc: A single calling process cannot occupy more than MAX_SENSOR_CLIENTS_PER_PID
 *           broadcast slots; already-transferred objects stay idempotent beyond the quota
 * @tc.type: FUNC
 */
HWTEST_F(SensorServiceTest, SensorServiceTest_TransferClientRemoteObject_005, TestSize.Level1)
{
    SensorService *service = GetService();
    ASSERT_NE(service, nullptr);
    const int32_t callingPid = IPCSkeleton::GetCallingPid();
    const int32_t used = service->clientInfo_.GetSensorClientNumByPid(callingPid);
    std::vector<sptr<IRemoteObject>> clients;
    for (int32_t i = used; i < static_cast<int32_t>(MAX_SENSOR_CLIENTS_PER_PID); ++i) {
        sptr<IRemoteObject> client = new (std::nothrow) IPCObjectStub();
        ASSERT_NE(client, nullptr);
        EXPECT_EQ(service->TransferClientRemoteObject(client), ERR_OK);
        EXPECT_TRUE(InSensorClients(service, client));
        clients.push_back(client);
    }
    sptr<IRemoteObject> extra = new (std::nothrow) IPCObjectStub();
    ASSERT_NE(extra, nullptr);
    EXPECT_EQ(service->TransferClientRemoteObject(extra), EXCEED_SENSOR_CLIENTS_ERR);
    EXPECT_FALSE(InSensorClients(service, extra));
    EXPECT_EQ(service->clientInfo_.FindClientPid(extra), TEST_INVALID_PID);
    // Re-transferring the already registered objects never consumes a new slot.
    for (const auto &client : clients) {
        EXPECT_EQ(service->TransferClientRemoteObject(client), ERR_OK);
    }
    for (const auto &client : clients) {
        service->clientInfo_.DestroySensorClient(client);
        service->clientInfo_.DestroyClientPid(client);
    }
}

/**
 * @tc.name: SensorServiceTest_SensorClientsQuota_001
 * @tc.desc: A full broadcast list self-heals: dead entries are swept before a live
 *           client is rejected, while a list full of live entries rejects newcomers
 *           with a propagated error instead of dropping them silently
 * @tc.type: FUNC
 */
HWTEST_F(SensorServiceTest, SensorServiceTest_SensorClientsQuota_001, TestSize.Level1)
{
    SensorService *service = GetService();
    ASSERT_NE(service, nullptr);
    auto &clients = service->clientInfo_.sensorClients_;
    const uint32_t used = static_cast<uint32_t>(clients.size());
    std::vector<sptr<IRemoteObject>> aliveClients;
    // Fill the list with live objects up to two slots below the cap.
    for (uint32_t i = used; i < MAX_SUPPORT_CHANNEL - 2; ++i) {
        sptr<IRemoteObject> alive = new (std::nothrow) IPCObjectStub();
        ASSERT_NE(alive, nullptr);
        EXPECT_TRUE(service->clientInfo_.SaveSensorClient(alive));
        aliveClients.push_back(alive);
    }
    ASSERT_EQ(clients.size(), MAX_SUPPORT_CHANNEL - 2);
    // The last two slots go to dead objects.
    sptr<IRemoteObject> dead1 = new (std::nothrow) DeadClientStub();
    sptr<IRemoteObject> dead2 = new (std::nothrow) DeadClientStub();
    ASSERT_NE(dead1, nullptr);
    ASSERT_NE(dead2, nullptr);
    EXPECT_TRUE(service->clientInfo_.SaveSensorClient(dead1));
    EXPECT_TRUE(service->clientInfo_.SaveSensorClient(dead2));
    ASSERT_EQ(clients.size(), MAX_SUPPORT_CHANNEL);
    // The list is full, but the dead entries are swept and the live one is accepted.
    sptr<IRemoteObject> live = new (std::nothrow) IPCObjectStub();
    ASSERT_NE(live, nullptr);
    EXPECT_TRUE(service->clientInfo_.SaveSensorClient(live));
    EXPECT_FALSE(InSensorClients(service, dead1));
    EXPECT_FALSE(InSensorClients(service, dead2));
    EXPECT_EQ(clients.size(), MAX_SUPPORT_CHANNEL - 1);
    aliveClients.push_back(live);
    // Fill the last slot and confirm a live-only full list rejects newcomers.
    sptr<IRemoteObject> last = new (std::nothrow) IPCObjectStub();
    ASSERT_NE(last, nullptr);
    EXPECT_TRUE(service->clientInfo_.SaveSensorClient(last));
    aliveClients.push_back(last);
    sptr<IRemoteObject> overflow = new (std::nothrow) IPCObjectStub();
    ASSERT_NE(overflow, nullptr);
    EXPECT_FALSE(service->clientInfo_.SaveSensorClient(overflow));
    // The IPC entry propagates the rejection to the caller instead of failing silently.
    EXPECT_EQ(service->TransferClientRemoteObject(overflow), EXCEED_SENSOR_CLIENTS_ERR);
    EXPECT_FALSE(InSensorClients(service, overflow));
    for (const auto &client : aliveClients) {
        service->clientInfo_.DestroySensorClient(client);
    }
    service->clientInfo_.DestroyClientPid(overflow);
}

/**
 * @tc.name: SensorServiceTest_RegisterClientDeathRecipient_001
 * @tc.desc: A null client is rejected by the null check without any state change
 * @tc.type: FUNC
 */
HWTEST_F(SensorServiceTest, SensorServiceTest_RegisterClientDeathRecipient_001, TestSize.Level1)
{
    SensorService *service = GetService();
    ASSERT_NE(service, nullptr);
    sptr<IRemoteObject> nullClient = nullptr;
    service->RegisterClientDeathRecipient(nullClient, TEST_PID); // must not crash
}

/**
 * @tc.name: SensorServiceTest_RegisterClientDeathRecipient_002
 * @tc.desc: Registering a fresh client creates the pid mapping
 * @tc.type: FUNC
 */
HWTEST_F(SensorServiceTest, SensorServiceTest_RegisterClientDeathRecipient_002, TestSize.Level1)
{
    SensorService *service = GetService();
    ASSERT_NE(service, nullptr);
    sptr<IRemoteObject> client = new (std::nothrow) IPCObjectStub();
    ASSERT_NE(client, nullptr);
    service->RegisterClientDeathRecipient(client, TEST_PID);
    EXPECT_EQ(service->clientInfo_.FindClientPid(client), TEST_PID);
}

/**
 * @tc.name: SensorServiceTest_RegisterClientDeathRecipient_003
 * @tc.desc: Registering an already registered client is idempotent: the early return
 *           keeps the original pid instead of updating the mapping
 * @tc.type: FUNC
 */
HWTEST_F(SensorServiceTest, SensorServiceTest_RegisterClientDeathRecipient_003, TestSize.Level1)
{
    SensorService *service = GetService();
    ASSERT_NE(service, nullptr);
    sptr<IRemoteObject> client = new (std::nothrow) IPCObjectStub();
    ASSERT_NE(client, nullptr);
    service->RegisterClientDeathRecipient(client, TEST_PID);
    service->RegisterClientDeathRecipient(client, TEST_PID_OTHER);
    // The second call must have taken the already-registered early return.
    EXPECT_EQ(service->clientInfo_.FindClientPid(client), TEST_PID);
}

/**
 * @tc.name: SensorServiceTest_ProcessDeathObserver_001
 * @tc.desc: A null object is rejected by the promote check without a crash
 * @tc.type: FUNC
 */
HWTEST_F(SensorServiceTest, SensorServiceTest_ProcessDeathObserver_001, TestSize.Level1)
{
    SensorService *service = GetService();
    ASSERT_NE(service, nullptr);
    wptr<IRemoteObject> nullObject = nullptr;
    service->ProcessDeathObserver(nullObject); // must not crash
}

/**
 * @tc.name: SensorServiceTest_ProcessDeathObserver_002
 * @tc.desc: A client without a pid mapping (already reclaimed by an earlier delivery)
 *           only runs the broadcast-list cleanup; block policies issued by its pid stay
 * @tc.type: FUNC
 */
HWTEST_F(SensorServiceTest, SensorServiceTest_ProcessDeathObserver_002, TestSize.Level1)
{
    SensorService *service = GetService();
    ASSERT_NE(service, nullptr);
    sptr<IRemoteObject> client = new (std::nothrow) IPCObjectStub();
    ASSERT_NE(client, nullptr);
    EXPECT_EQ(service->TransferClientRemoteObject(client), ERR_OK);
    EXPECT_TRUE(InSensorClients(service, client));
    // Simulate the pid mapping already being reclaimed (double delivery of the
    // death notification): only the sensorClients_ entry remains.
    service->clientInfo_.DestroyClientPid(client);
    SetBlockPolicyIssuedByTestPid();
    service->ProcessDeathObserver(client);
    EXPECT_FALSE(InSensorClients(service, client));
    // The invalid-pid branch must not touch the block policy.
    EXPECT_TRUE(SensorDataBlockPolicy::GetInstance().IsSensorDataBlocked(TEST_TARGET_PID, TEST_SENSOR_TYPE));
}

/**
 * @tc.name: SensorServiceTest_ProcessDeathObserver_003
 * @tc.desc: A client with a pid mapping runs the full cleanup: pid mapping, broadcast
 *           list membership and every block policy issued by the client pid are removed
 * @tc.type: FUNC
 */
HWTEST_F(SensorServiceTest, SensorServiceTest_ProcessDeathObserver_003, TestSize.Level1)
{
    SensorService *service = GetService();
    ASSERT_NE(service, nullptr);
    sptr<IRemoteObject> client = new (std::nothrow) IPCObjectStub();
    ASSERT_NE(client, nullptr);
    service->RegisterClientDeathRecipient(client, TEST_PID);
    EXPECT_EQ(service->TransferClientRemoteObject(client), ERR_OK);
    SetBlockPolicyIssuedByTestPid();
    service->ProcessDeathObserver(client);
    EXPECT_EQ(service->clientInfo_.FindClientPid(client), TEST_INVALID_PID);
    EXPECT_FALSE(InSensorClients(service, client));
    EXPECT_FALSE(SensorDataBlockPolicy::GetInstance().IsSensorDataBlocked(TEST_TARGET_PID, TEST_SENSOR_TYPE));
}

/**
 * @tc.name: SensorServiceTest_ProcessDeathObserver_004
 * @tc.desc: One death notification reclaims every record registered by the dead
 *           process, not only the stub that died: other objects it transferred
 *           (e.g. foreign ones that never deliver their own notification) are
 *           removed from both the pid mapping and the broadcast list
 * @tc.type: FUNC
 */
HWTEST_F(SensorServiceTest, SensorServiceTest_ProcessDeathObserver_004, TestSize.Level1)
{
    SensorService *service = GetService();
    ASSERT_NE(service, nullptr);
    sptr<IRemoteObject> deadClient = new (std::nothrow) IPCObjectStub();
    sptr<IRemoteObject> otherClient = new (std::nothrow) IPCObjectStub();
    ASSERT_NE(deadClient, nullptr);
    ASSERT_NE(otherClient, nullptr);
    // Both objects were registered by the same (misbehaving) process.
    service->RegisterClientDeathRecipient(deadClient, TEST_PID);
    service->RegisterClientDeathRecipient(otherClient, TEST_PID);
    EXPECT_TRUE(service->clientInfo_.SaveSensorClient(deadClient));
    EXPECT_TRUE(service->clientInfo_.SaveSensorClient(otherClient));
    // The death notification of one object reclaims the whole pid.
    service->ProcessDeathObserver(deadClient);
    EXPECT_EQ(service->clientInfo_.FindClientPid(deadClient), TEST_INVALID_PID);
    EXPECT_EQ(service->clientInfo_.FindClientPid(otherClient), TEST_INVALID_PID);
    EXPECT_FALSE(InSensorClients(service, deadClient));
    EXPECT_FALSE(InSensorClients(service, otherClient));
}

/**
 * @tc.name: SensorServiceTest_DestroySensorChannel_001
 * @tc.desc: Destroying the data channel must keep the death recipient registered for the
 *           rest of the client process lifetime, so the death observer still reaches the
 *           full cleanup when the process dies
 * @tc.type: FUNC
 */
HWTEST_F(SensorServiceTest, SensorServiceTest_DestroySensorChannel_001, TestSize.Level1)
{
    SensorService *service = GetService();
    ASSERT_NE(service, nullptr);
    sptr<IRemoteObject> client = new (std::nothrow) IPCObjectStub();
    ASSERT_NE(client, nullptr);
    service->RegisterClientDeathRecipient(client, TEST_PID);
    EXPECT_EQ(service->DestroySensorChannel(client), ERR_OK);
    // The fix: the death recipient and the pid mapping survive the channel destroy.
    EXPECT_EQ(service->clientInfo_.FindClientPid(client), TEST_PID);
    // And the death observer still reaches the full cleanup path afterwards.
    SetBlockPolicyIssuedByTestPid();
    service->ProcessDeathObserver(client);
    EXPECT_EQ(service->clientInfo_.FindClientPid(client), TEST_INVALID_PID);
    EXPECT_FALSE(SensorDataBlockPolicy::GetInstance().IsSensorDataBlocked(TEST_TARGET_PID, TEST_SENSOR_TYPE));
}

/**
 * @tc.name: SensorServiceTest_DestroySensorChannel_002
 * @tc.desc: Destroying the data channel of a null client is tolerated (the channel
 *           records are keyed by the calling pid only)
 * @tc.type: FUNC
 */
HWTEST_F(SensorServiceTest, SensorServiceTest_DestroySensorChannel_002, TestSize.Level1)
{
    SensorService *service = GetService();
    ASSERT_NE(service, nullptr);
    sptr<IRemoteObject> nullClient = nullptr;
    EXPECT_EQ(service->DestroySensorChannel(nullClient), ERR_OK);
}

/**
 * @tc.name: SensorServiceTest_DestroySocketChannel_001
 * @tc.desc: A null client is rejected by the null check
 * @tc.type: FUNC
 */
HWTEST_F(SensorServiceTest, SensorServiceTest_DestroySocketChannel_001, TestSize.Level1)
{
    SensorService *service = GetService();
    ASSERT_NE(service, nullptr);
    sptr<IRemoteObject> nullClient = nullptr;
    EXPECT_EQ(service->DestroySocketChannel(nullClient), INVALID_POINTER);
}

/**
 * @tc.name: SensorServiceTest_DestroySocketChannel_002
 * @tc.desc: Destroying the socket channel of a native caller succeeds and keeps the death
 *           recipient registered for the rest of the client process lifetime
 * @tc.type: FUNC
 */
HWTEST_F(SensorServiceTest, SensorServiceTest_DestroySocketChannel_002, TestSize.Level1)
{
    SensorService *service = GetService();
    ASSERT_NE(service, nullptr);
    sptr<IRemoteObject> client = new (std::nothrow) IPCObjectStub();
    ASSERT_NE(client, nullptr);
    service->RegisterClientDeathRecipient(client, TEST_PID);
    EXPECT_EQ(service->DestroySocketChannel(client), ERR_OK);
    // The fix: the death recipient and the pid mapping survive the channel destroy.
    EXPECT_EQ(service->clientInfo_.FindClientPid(client), TEST_PID);
    // And the death observer still reaches the full cleanup path afterwards.
    SetBlockPolicyIssuedByTestPid();
    service->ProcessDeathObserver(client);
    EXPECT_EQ(service->clientInfo_.FindClientPid(client), TEST_INVALID_PID);
    EXPECT_FALSE(SensorDataBlockPolicy::GetInstance().IsSensorDataBlocked(TEST_TARGET_PID, TEST_SENSOR_TYPE));
}

/**
 * @tc.name: SensorServiceTest_DestroyClientRemoteObject_001
 * @tc.desc: The explicit remote-object deregistration removes the client from the
 *           broadcast list while leaving the pid mapping untouched
 * @tc.type: FUNC
 */
HWTEST_F(SensorServiceTest, SensorServiceTest_DestroyClientRemoteObject_001, TestSize.Level1)
{
    SensorService *service = GetService();
    ASSERT_NE(service, nullptr);
    sptr<IRemoteObject> client = new (std::nothrow) IPCObjectStub();
    ASSERT_NE(client, nullptr);
    EXPECT_EQ(service->TransferClientRemoteObject(client), ERR_OK);
    EXPECT_EQ(service->DestroyClientRemoteObject(client), ERR_OK);
    EXPECT_FALSE(InSensorClients(service, client));
    // The pid mapping is owned by the death-observer lifetime and stays.
    EXPECT_NE(service->clientInfo_.FindClientPid(client), TEST_INVALID_PID);
}
} // namespace Sensors
} // namespace OHOS
