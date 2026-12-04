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

#include "sensoronremoterequeststructured_fuzzer.h"

#include <cstddef>
#include <cstdint>
#include <vector>

#include <fuzzer/FuzzedDataProvider.h>

#include "accesstoken_kit.h"
#include "message_parcel.h"
#include "nativetoken_kit.h"
#include "securec.h"
#include "token_setproc.h"

#include "sensor.h"
#include "sensor_service.h"

namespace OHOS {
namespace Sensors {
using namespace Security::AccessToken;
using Security::AccessToken::AccessTokenID;
namespace {
constexpr size_t DATA_MIN_SIZE = 4;
constexpr size_t MIN_CALLS_PER_INPUT = 1;
constexpr size_t MAX_CALLS_PER_INPUT = 3;
constexpr size_t PERMS_COUNT = 2;
constexpr size_t DCAPS_NUM = 0;
constexpr size_t ACLS_NUM = 0;
constexpr size_t MIN_IPC_CODE_INDEX = 0;
constexpr size_t REWIND_READ_POS = 0;
constexpr size_t PERM_INDEX_ACCELEROMETER = 0;
constexpr size_t PERM_INDEX_MANAGE_SENSOR = 1;
constexpr int FUZZ_SUCCESS = 0;
constexpr size_t LOOP_START_INDEX = 0;
constexpr size_t INDEX_OFFSET = 1;
auto g_service = SensorDelayedSpSingleton<SensorService>::GetInstance();
const std::u16string SENSOR_INTERFACE_TOKEN = u"OHOS.Sensors.ISensorService";
static sptr<IRemoteObject> g_remote = new (std::nothrow) IPCObjectStub();
const std::vector<ISensorServiceIpcCode> IPC_CODES = {
    ISensorServiceIpcCode::COMMAND_ENABLE_SENSOR,
    ISensorServiceIpcCode::COMMAND_DISABLE_SENSOR,
    ISensorServiceIpcCode::COMMAND_GET_SENSOR_LIST,
    ISensorServiceIpcCode::COMMAND_GET_SENSOR_LIST_BY_DEVICE,
    ISensorServiceIpcCode::COMMAND_TRANSFER_DATA_CHANNEL,
    ISensorServiceIpcCode::COMMAND_DESTROY_SENSOR_CHANNEL,
    ISensorServiceIpcCode::COMMAND_SUSPEND_SENSORS,
    ISensorServiceIpcCode::COMMAND_RESUME_SENSORS,
    ISensorServiceIpcCode::COMMAND_GET_ACTIVE_INFO_LIST,
    ISensorServiceIpcCode::COMMAND_CREATE_SOCKET_CHANNEL,
    ISensorServiceIpcCode::COMMAND_DESTROY_SOCKET_CHANNEL,
    ISensorServiceIpcCode::COMMAND_ENABLE_ACTIVE_INFO_C_B,
    ISensorServiceIpcCode::COMMAND_DISABLE_ACTIVE_INFO_C_B,
    ISensorServiceIpcCode::COMMAND_RESET_SENSORS,
    ISensorServiceIpcCode::COMMAND_SET_DEVICE_STATUS,
    ISensorServiceIpcCode::COMMAND_TRANSFER_CLIENT_REMOTE_OBJECT,
    ISensorServiceIpcCode::COMMAND_DESTROY_CLIENT_REMOTE_OBJECT,
};
} // namespace

void SetUpTestCase()
{
    static bool isPermSet = false;
    if (isPermSet) {
        return;
    }
    const char **perms = new (std::nothrow) const char *[PERMS_COUNT];
    if (perms == nullptr) {
        return;
    }
    perms[PERM_INDEX_ACCELEROMETER] = "ohos.permission.ACCELEROMETER";
    perms[PERM_INDEX_MANAGE_SENSOR] = "ohos.permission.MANAGE_SENSOR";
    TokenInfoParams infoInstance = {
        .dcapsNum = DCAPS_NUM,
        .permsNum = PERMS_COUNT,
        .aclsNum = ACLS_NUM,
        .dcaps = nullptr,
        .perms = perms,
        .acls = nullptr,
        .processName = "SensorOnRemoteRequestStructuredFuzzTest",
        .aplStr = "system_core",
    };
    uint64_t tokenId = GetAccessTokenId(&infoInstance);
    SetSelfTokenID(tokenId);
    AccessTokenKit::ReloadNativeTokenInfo();
    delete[] perms;
    isPermSet = true;
}

bool WriteSensorDescIPC(MessageParcel &datas, FuzzedDataProvider &fdp)
{
    SensorDescriptionIPC sensorDesc;
    sensorDesc.deviceId = fdp.ConsumeIntegral<int32_t>();
    sensorDesc.sensorType = fdp.ConsumeIntegral<int32_t>();
    sensorDesc.sensorId = fdp.ConsumeIntegral<int32_t>();
    sensorDesc.location = fdp.ConsumeIntegral<int32_t>();
    return datas.WriteParcelable(&sensorDesc);
}

bool FillEnableSensorParcel(MessageParcel &datas, FuzzedDataProvider &fdp)
{
    if (!WriteSensorDescIPC(datas, fdp)) {
        return false;
    }
    int64_t samplingPeriodNs = fdp.ConsumeIntegral<int64_t>();
    int64_t maxReportDelayNs = fdp.ConsumeIntegral<int64_t>();
    return datas.WriteInt64(samplingPeriodNs) && datas.WriteInt64(maxReportDelayNs);
}

bool FillRemoteObjectParcel(MessageParcel &datas)
{
    if (g_remote == nullptr) {
        return true;
    }
    return datas.WriteRemoteObject(g_remote);
}

bool FillDataChannelParcel(MessageParcel &datas, FuzzedDataProvider &fdp)
{
    int32_t fd = fdp.ConsumeIntegral<int32_t>();
    if (!datas.WriteFileDescriptor(fd)) {
        return false;
    }
    return FillRemoteObjectParcel(datas);
}

bool FillPidParcel(MessageParcel &datas, FuzzedDataProvider &fdp)
{
    int32_t pid = fdp.ConsumeIntegral<int32_t>();
    return datas.WriteInt32(pid);
}

bool FillParcelByCode(ISensorServiceIpcCode code, MessageParcel &datas, FuzzedDataProvider &fdp)
{
    switch (code) {
        case ISensorServiceIpcCode::COMMAND_ENABLE_SENSOR:
            return FillEnableSensorParcel(datas, fdp);
        case ISensorServiceIpcCode::COMMAND_DISABLE_SENSOR:
            return WriteSensorDescIPC(datas, fdp);
        case ISensorServiceIpcCode::COMMAND_GET_SENSOR_LIST_BY_DEVICE:
            return datas.WriteInt32(fdp.ConsumeIntegral<int32_t>());
        case ISensorServiceIpcCode::COMMAND_TRANSFER_DATA_CHANNEL:
            return FillDataChannelParcel(datas, fdp);
        case ISensorServiceIpcCode::COMMAND_DESTROY_SENSOR_CHANNEL:
        case ISensorServiceIpcCode::COMMAND_CREATE_SOCKET_CHANNEL:
        case ISensorServiceIpcCode::COMMAND_DESTROY_SOCKET_CHANNEL:
        case ISensorServiceIpcCode::COMMAND_TRANSFER_CLIENT_REMOTE_OBJECT:
        case ISensorServiceIpcCode::COMMAND_DESTROY_CLIENT_REMOTE_OBJECT:
            return FillRemoteObjectParcel(datas);
        case ISensorServiceIpcCode::COMMAND_SUSPEND_SENSORS:
        case ISensorServiceIpcCode::COMMAND_RESUME_SENSORS:
        case ISensorServiceIpcCode::COMMAND_GET_ACTIVE_INFO_LIST:
            return FillPidParcel(datas, fdp);
        case ISensorServiceIpcCode::COMMAND_SET_DEVICE_STATUS:
            return datas.WriteUint32(fdp.ConsumeIntegral<uint32_t>());
        default:
            return true;
    }
}

bool OnRemoteRequestStructuredFuzzTest(const uint8_t *data, size_t size)
{
    SetUpTestCase();
    if (g_service == nullptr) {
        return false;
    }
    FuzzedDataProvider fdp(data, size);
    size_t callCount = fdp.ConsumeIntegralInRange<size_t>(MIN_CALLS_PER_INPUT, MAX_CALLS_PER_INPUT);
    for (size_t i = LOOP_START_INDEX; i < callCount; i++) {
        size_t idx = fdp.ConsumeIntegralInRange<size_t>(MIN_IPC_CODE_INDEX, IPC_CODES.size() - INDEX_OFFSET);
        ISensorServiceIpcCode code = IPC_CODES[idx];

        MessageParcel datas;
        if (!datas.WriteInterfaceToken(SENSOR_INTERFACE_TOKEN)) {
            continue;
        }
        if (!FillParcelByCode(code, datas, fdp)) {
            continue;
        }
        datas.RewindRead(REWIND_READ_POS);

        MessageParcel reply;
        MessageOption option;
        g_service->OnRemoteRequest(static_cast<uint32_t>(code), datas, reply, option);
    }
    return true;
}
} // namespace Sensors
} // namespace OHOS

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    if (data == nullptr || size < OHOS::Sensors::DATA_MIN_SIZE) {
        return OHOS::Sensors::FUZZ_SUCCESS;
    }
    OHOS::Sensors::OnRemoteRequestStructuredFuzzTest(data, size);
    return OHOS::Sensors::FUZZ_SUCCESS;
}
