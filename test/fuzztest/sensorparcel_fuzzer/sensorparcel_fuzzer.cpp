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

#include "sensorparcel_fuzzer.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include <fuzzer/FuzzedDataProvider.h>

#include "message_parcel.h"
#include "sensor.h"

namespace {
constexpr size_t DATA_MIN_SIZE = 1;
constexpr size_t MAX_OPS = 8;
constexpr size_t MAX_STR_LEN = 64;
constexpr size_t LOOP_START_INDEX = 0;
constexpr size_t REWIND_READ_POS = 0;
constexpr size_t PARTIAL_MIN = 0;
constexpr size_t PARTIAL_MAX_SENSOR = 6;
constexpr size_t PARTIAL_MAX_DESC = 4;
constexpr size_t PARTIAL_LEVEL_1 = 1;
constexpr size_t PARTIAL_LEVEL_2 = 2;
constexpr size_t PARTIAL_LEVEL_3 = 3;
constexpr size_t PARTIAL_LEVEL_4 = 4;
constexpr size_t OP_MOD = 2;
constexpr int FUZZ_SUCCESS = 0;
constexpr uint8_t OP_FUZZ_SENSOR = 0;
constexpr uint8_t OP_FUZZ_DESC = 1;
} // namespace

static void FillSensor(OHOS::Sensors::Sensor &sensor, FuzzedDataProvider &fdp)
{
    sensor.SetSensorId(fdp.ConsumeIntegral<int32_t>());
    sensor.SetSensorTypeId(fdp.ConsumeIntegral<int32_t>());
    sensor.SetSensorName(fdp.ConsumeRandomLengthString(MAX_STR_LEN));
    sensor.SetVendorName(fdp.ConsumeRandomLengthString(MAX_STR_LEN));
    sensor.SetFirmwareVersion(fdp.ConsumeRandomLengthString(MAX_STR_LEN));
    sensor.SetHardwareVersion(fdp.ConsumeRandomLengthString(MAX_STR_LEN));
    sensor.SetMaxRange(fdp.ConsumeFloatingPoint<float>());
    sensor.SetResolution(fdp.ConsumeFloatingPoint<float>());
    sensor.SetPower(fdp.ConsumeFloatingPoint<float>());
    sensor.SetFlags(fdp.ConsumeIntegral<uint32_t>());
    sensor.SetFifoMaxEventCount(fdp.ConsumeIntegral<int32_t>());
    sensor.SetMinSamplePeriodNs(fdp.ConsumeIntegral<int64_t>());
    sensor.SetMaxSamplePeriodNs(fdp.ConsumeIntegral<int64_t>());
    sensor.SetDeviceId(fdp.ConsumeIntegral<int32_t>());
    sensor.SetLocation(fdp.ConsumeIntegral<int32_t>());
    sensor.SetIsMockSensor(fdp.ConsumeBool());
}

static bool WritePartialSensorField(OHOS::MessageParcel &parcel, size_t level, FuzzedDataProvider &fdp)
{
    if (level >= PARTIAL_LEVEL_3) {
        return parcel.WriteString(fdp.ConsumeRandomLengthString(MAX_STR_LEN));
    }
    return parcel.WriteInt32(fdp.ConsumeIntegral<int32_t>());
}

static bool WritePartialSensorParcel(OHOS::MessageParcel &parcel, FuzzedDataProvider &fdp)
{
    size_t partial = fdp.ConsumeIntegralInRange<size_t>(PARTIAL_MIN, PARTIAL_MAX_SENSOR);
    for (size_t level = PARTIAL_LEVEL_1; level <= partial; level++) {
        if (!WritePartialSensorField(parcel, level, fdp)) {
            return false;
        }
    }
    return true;
}

static void FuzzSensorObject(FuzzedDataProvider &fdp)
{
    OHOS::Sensors::Sensor sensor;
    FillSensor(sensor, fdp);

    OHOS::MessageParcel parcel;
    bool marshalled = false;
    if (fdp.ConsumeBool()) {
        marshalled = sensor.Marshalling(parcel);
    } else {
        marshalled = WritePartialSensorParcel(parcel, fdp);
    }
    if (!marshalled || !parcel.RewindRead(REWIND_READ_POS)) {
        return;
    }
    OHOS::Sensors::Sensor *unmarshalled = OHOS::Sensors::Sensor::Unmarshalling(parcel);
    delete unmarshalled;
}

static void FuzzSensorDescriptionIPC(FuzzedDataProvider &fdp)
{
    OHOS::Sensors::SensorDescriptionIPC desc;
    desc.deviceId = fdp.ConsumeIntegral<int32_t>();
    desc.sensorType = fdp.ConsumeIntegral<int32_t>();
    desc.sensorId = fdp.ConsumeIntegral<int32_t>();
    desc.location = fdp.ConsumeIntegral<int32_t>();

    OHOS::MessageParcel parcel;
    if (fdp.ConsumeBool()) {
        if (!desc.Marshalling(parcel)) {
            return;
        }
    } else {
        size_t partial = fdp.ConsumeIntegralInRange<size_t>(PARTIAL_MIN, PARTIAL_MAX_DESC);
        if (partial >= PARTIAL_LEVEL_1) {
            if (!parcel.WriteInt32(fdp.ConsumeIntegral<int32_t>())) {
                return;
            }
        }
        if (partial >= PARTIAL_LEVEL_2) {
            if (!parcel.WriteInt32(fdp.ConsumeIntegral<int32_t>())) {
                return;
            }
        }
        if (partial >= PARTIAL_LEVEL_3) {
            if (!parcel.WriteInt32(fdp.ConsumeIntegral<int32_t>())) {
                return;
            }
        }
        if (partial >= PARTIAL_LEVEL_4) {
            if (!parcel.WriteInt32(fdp.ConsumeIntegral<int32_t>())) {
                return;
            }
        }
    }

    if (!parcel.RewindRead(REWIND_READ_POS)) {
        return;
    }
    OHOS::Sensors::SensorDescriptionIPC *unmarshalled = OHOS::Sensors::SensorDescriptionIPC::Unmarshalling(parcel);
    delete unmarshalled;
}

static void SensorParcelFuzzTest(const uint8_t *data, size_t size)
{
    if (data == nullptr || size < DATA_MIN_SIZE) {
        return;
    }
    FuzzedDataProvider fdp(data, size);
    for (size_t i = LOOP_START_INDEX; i < MAX_OPS && fdp.remaining_bytes() > LOOP_START_INDEX; i++) {
        uint8_t op = fdp.ConsumeIntegral<uint8_t>();
        switch (op % OP_MOD) {
            case OP_FUZZ_SENSOR:
                FuzzSensorObject(fdp);
                break;
            case OP_FUZZ_DESC:
                FuzzSensorDescriptionIPC(fdp);
                break;
            default:
                break;
        }
    }
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    SensorParcelFuzzTest(data, size);
    return FUZZ_SUCCESS;
}
