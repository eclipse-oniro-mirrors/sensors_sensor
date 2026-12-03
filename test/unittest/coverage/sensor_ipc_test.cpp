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

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdlib>

#include "parcel.h"
#include "sensor.h"

#undef LOG_TAG
#define LOG_TAG "SensorIpcTest"

namespace OHOS {
namespace Sensors {
using namespace testing::ext;

namespace {
constexpr int32_t TEST_SENSOR_ID = 5;
constexpr int32_t TEST_SENSOR_TYPE_ID = 1;
constexpr int32_t TEST_DEVICE_ID = 2;
constexpr int32_t TEST_LOCATION = 3;
constexpr int32_t TEST_FIFO_MAX_EVENT_COUNT = 66;
constexpr uint32_t TEST_FLAGS = 7;
constexpr int64_t TEST_MIN_SAMPLE_PERIOD_NS = 50000000;
constexpr int64_t TEST_MAX_SAMPLE_PERIOD_NS = 500000000;
constexpr float TEST_FLOAT_VALUE = 1.5f;
constexpr int32_t TEST_PRIME_COUNT = 15; // 15 * 4 = 60 bytes of primed data.
// Name length of the fully populated sensor, small enough to keep its
// marshalled form inside the default 64 byte parcel capacity.
constexpr int32_t TEST_FULL_SENSOR_NAME_LENGTH = 3;
} // namespace

/*
 * The parcel capacity only grows in power of two steps (64, 128, ...), so a
 * write can only be made to fail at such a boundary. The allocator refuses to
 * grow the parcel beyond maxCapacity_, which makes the write which crosses the
 * boundary fail. Parcel takes the ownership of the allocator and deletes it.
 */
class LimitedAllocator : public Allocator {
public:
    explicit LimitedAllocator(size_t maxCapacity) : maxCapacity_(maxCapacity) {}
    ~LimitedAllocator() override = default;

    void *Alloc(size_t size) override
    {
        if (size > maxCapacity_) {
            return nullptr;
        }
        void *data = malloc(size);
        if (data != nullptr) {
            dataSize_ = size;
        }
        return data;
    }

    void Dealloc(void *data) override
    {
        free(data);
        dataSize_ = 0;
    }

    // realloc is forbidden, so grow by allocating a new block, copying the old
    // content over and freeing the old block. The allocator only serves the
    // single buffer of its parcel, so dataSize_ is always the old block size.
    void *Realloc(void *data, size_t newSize) override
    {
        if (newSize > maxCapacity_) {
            return nullptr;
        }
        if (data == nullptr) {
            return Alloc(newSize);
        }
        void *newData = malloc(newSize);
        if (newData == nullptr) {
            return nullptr;
        }
        size_t copySize = (dataSize_ < newSize) ? dataSize_ : newSize;
        auto *begin = static_cast<unsigned char *>(data);
        std::copy(begin, begin + copySize, static_cast<unsigned char *>(newData));
        free(data);
        dataSize_ = newSize;
        return newData;
    }

private:
    size_t maxCapacity_;
    size_t dataSize_ = 0;
};

class SensorIpcTest : public testing::Test {
public:
    static void SetUpTestCase() {}
    static void TearDownTestCase() {}
    void SetUp() {}
    void TearDown() {}

protected:
    /*
     * Builds a sensor whose marshalled size before the first float field is
     * 40 + 4 * stringQuarters bytes:
     *   2 int32 (8) + 4 strings (32 + 4 * floor(len/4)) = 40 + 4 * stringQuarters.
     * One string carries the whole length, the others stay empty.
     */
    static Sensor MakeSensor(int32_t nameLength)
    {
        Sensor sensor;
        sensor.SetSensorId(TEST_SENSOR_ID);
        sensor.SetSensorTypeId(TEST_SENSOR_TYPE_ID);
        sensor.SetSensorName(std::string(nameLength, 'n'));
        sensor.SetVendorName("");
        sensor.SetFirmwareVersion("");
        sensor.SetHardwareVersion("");
        sensor.SetMaxRange(TEST_FLOAT_VALUE);
        sensor.SetResolution(TEST_FLOAT_VALUE);
        sensor.SetPower(TEST_FLOAT_VALUE);
        sensor.SetFlags(TEST_FLAGS);
        sensor.SetFifoMaxEventCount(TEST_FIFO_MAX_EVENT_COUNT);
        sensor.SetMinSamplePeriodNs(TEST_MIN_SAMPLE_PERIOD_NS);
        sensor.SetMaxSamplePeriodNs(TEST_MAX_SAMPLE_PERIOD_NS);
        sensor.SetDeviceId(TEST_DEVICE_ID);
        sensor.SetLocation(TEST_LOCATION);
        sensor.SetIsMockSensor(true);
        return sensor;
    }

    static Sensor MakeFullSensor()
    {
        return MakeSensor(TEST_FULL_SENSOR_NAME_LENGTH);
    }

    // Writes 4 * count primed bytes, then installs a limited allocator.
    static void PrimeParcel(Parcel &parcel, int32_t count, size_t maxCapacity)
    {
        for (int32_t i = 0; i < count; i++) {
            EXPECT_TRUE(parcel.WriteInt32(i));
        }
        EXPECT_TRUE(parcel.SetAllocator(new LimitedAllocator(maxCapacity)));
    }

    static void PrimeParcel(Parcel &parcel, size_t maxCapacity)
    {
        EXPECT_TRUE(parcel.SetAllocator(new LimitedAllocator(maxCapacity)));
    }

    static void VerifyFullSensor(const Sensor &sensor)
    {
        EXPECT_EQ(sensor.GetSensorId(), TEST_SENSOR_ID);
        EXPECT_EQ(sensor.GetSensorTypeId(), TEST_SENSOR_TYPE_ID);
        EXPECT_EQ(sensor.GetSensorName(), "nnn");
        EXPECT_EQ(sensor.GetVendorName(), "");
        EXPECT_EQ(sensor.GetFirmwareVersion(), "");
        EXPECT_EQ(sensor.GetHardwareVersion(), "");
        EXPECT_EQ(sensor.GetMaxRange(), TEST_FLOAT_VALUE);
        EXPECT_EQ(sensor.GetResolution(), TEST_FLOAT_VALUE);
        EXPECT_EQ(sensor.GetPower(), TEST_FLOAT_VALUE);
        EXPECT_EQ(sensor.GetFlags(), TEST_FLAGS);
        EXPECT_EQ(sensor.GetFifoMaxEventCount(), TEST_FIFO_MAX_EVENT_COUNT);
        EXPECT_EQ(sensor.GetMinSamplePeriodNs(), TEST_MIN_SAMPLE_PERIOD_NS);
        EXPECT_EQ(sensor.GetMaxSamplePeriodNs(), TEST_MAX_SAMPLE_PERIOD_NS);
        EXPECT_EQ(sensor.GetDeviceId(), TEST_DEVICE_ID);
        EXPECT_EQ(sensor.GetLocation(), TEST_LOCATION);
        EXPECT_TRUE(sensor.GetIsMockSensor());
    }

    static void VerifyDescriptionIPC(const SensorDescriptionIPC *desc)
    {
        ASSERT_NE(desc, nullptr);
        EXPECT_EQ(desc->deviceId, TEST_DEVICE_ID);
        EXPECT_EQ(desc->sensorType, TEST_SENSOR_TYPE_ID);
        EXPECT_EQ(desc->sensorId, TEST_SENSOR_ID);
        EXPECT_EQ(desc->location, TEST_LOCATION);
    }
};

namespace {
/**
 * @tc.name: SensorDefault_001
 * @tc.desc: Test the default constructor initialises every field.
 * @tc.type: FUNC
 */
HWTEST_F(SensorIpcTest, SensorDefault_001, TestSize.Level1)
{
    Sensor sensor;
    EXPECT_EQ(sensor.GetSensorId(), 0);
    EXPECT_EQ(sensor.GetSensorTypeId(), 0);
    EXPECT_EQ(sensor.GetSensorName(), "");
    EXPECT_EQ(sensor.GetVendorName(), "");
    EXPECT_EQ(sensor.GetFirmwareVersion(), "");
    EXPECT_EQ(sensor.GetHardwareVersion(), "");
    EXPECT_EQ(sensor.GetMaxRange(), 0.0f);
    EXPECT_EQ(sensor.GetResolution(), 0.0f);
    EXPECT_EQ(sensor.GetPower(), 0.0f);
    EXPECT_EQ(sensor.GetFlags(), 0U);
    EXPECT_EQ(sensor.GetFifoMaxEventCount(), 0);
    EXPECT_EQ(sensor.GetMinSamplePeriodNs(), 0);
    EXPECT_EQ(sensor.GetMaxSamplePeriodNs(), 0);
    EXPECT_EQ(sensor.GetDeviceId(), 0);
    EXPECT_EQ(sensor.GetLocation(), 0);
    EXPECT_FALSE(sensor.GetIsMockSensor());
}

/**
 * @tc.name: SensorGettersSetters_001
 * @tc.desc: Test all getters and setters of Sensor.
 * @tc.type: FUNC
 */
HWTEST_F(SensorIpcTest, SensorGettersSetters_001, TestSize.Level1)
{
    Sensor sensor = MakeFullSensor();
    VerifyFullSensor(sensor);
    sensor.SetSensorId(TEST_SENSOR_ID + 1);
    EXPECT_EQ(sensor.GetSensorId(), TEST_SENSOR_ID + 1);
    sensor.SetIsMockSensor(false);
    EXPECT_FALSE(sensor.GetIsMockSensor());
}

/**
 * @tc.name: SensorDescriptionIPCCtor_001
 * @tc.desc: Test both constructors of SensorDescriptionIPC.
 * @tc.type: FUNC
 */
HWTEST_F(SensorIpcTest, SensorDescriptionIPCCtor_001, TestSize.Level1)
{
    SensorDescriptionIPC desc;
    EXPECT_EQ(desc.deviceId, 0);
    EXPECT_EQ(desc.sensorType, 0);
    EXPECT_EQ(desc.sensorId, 0);
    EXPECT_EQ(desc.location, 0);
    SensorDescriptionIPC full(TEST_DEVICE_ID, TEST_SENSOR_TYPE_ID, TEST_SENSOR_ID, TEST_LOCATION);
    EXPECT_EQ(full.deviceId, TEST_DEVICE_ID);
    EXPECT_EQ(full.sensorType, TEST_SENSOR_TYPE_ID);
    EXPECT_EQ(full.sensorId, TEST_SENSOR_ID);
    EXPECT_EQ(full.location, TEST_LOCATION);
}

/**
 * @tc.name: SensorMarshalling_001
 * @tc.desc: Test Sensor::Marshalling succeeds and Unmarshalling restores the values.
 * @tc.type: FUNC
 */
HWTEST_F(SensorIpcTest, SensorMarshalling_001, TestSize.Level1)
{
    Sensor sensor = MakeFullSensor();
    Parcel parcel;
    EXPECT_TRUE(sensor.Marshalling(parcel));
    // The three float fields are read in a different order than they are written,
    // equal values keep the round trip stable.
    Sensor *restored = Sensor::Unmarshalling(parcel);
    ASSERT_NE(restored, nullptr);
    VerifyFullSensor(*restored);
    delete restored;
}

/**
 * @tc.name: SensorReadFromParcel_001
 * @tc.desc: Test ReadFromParcel fails on an empty parcel.
 * @tc.type: FUNC
 */
HWTEST_F(SensorIpcTest, SensorReadFromParcel_001, TestSize.Level1)
{
    Parcel parcel;
    Sensor sensor;
    EXPECT_FALSE(sensor.ReadFromParcel(parcel));
    EXPECT_EQ(Sensor::Unmarshalling(parcel), nullptr);
}

/**
 * @tc.name: SensorReadFromParcel_002
 * @tc.desc: Test ReadFromParcel fails when the data is truncated.
 * @tc.type: FUNC
 */
HWTEST_F(SensorIpcTest, SensorReadFromParcel_002, TestSize.Level1)
{
    Parcel parcel;
    EXPECT_TRUE(parcel.WriteInt32(TEST_SENSOR_ID));
    EXPECT_TRUE(parcel.WriteInt32(TEST_SENSOR_TYPE_ID));
    Sensor sensor;
    EXPECT_FALSE(sensor.ReadFromParcel(parcel));
    EXPECT_EQ(Sensor::Unmarshalling(parcel), nullptr);
}

/**
 * @tc.name: SensorReadFromParcel_003
 * @tc.desc: Test ReadFromParcel succeeds after a full marshalling.
 * @tc.type: FUNC
 */
HWTEST_F(SensorIpcTest, SensorReadFromParcel_003, TestSize.Level1)
{
    Sensor sensor = MakeFullSensor();
    Parcel parcel;
    EXPECT_TRUE(sensor.Marshalling(parcel));
    Sensor restored;
    EXPECT_TRUE(restored.ReadFromParcel(parcel));
    VerifyFullSensor(restored);
}

/*
 * Sensor::Marshalling writes the fields in this order, the byte offsets are
 * computed with the parcel alignment rules (a string costs 4 + align4(len + 1)):
 *   1 sensorId        4      9 power            4
 *   2 sensorTypeId    4     10 flags            4
 *   3 sensorName      str   11 fifoMaxEvent     4
 *   4 vendorName      str   12 minSample        8
 *   5 firmwareVersion str   13 maxSample        8
 *   6 hardwareVersion str   14 deviceId         4
 *   7 maxRange        4     15 location         4
 *   8 resolution      4     16 isMock           4
 * With an empty name, vendor, firmware and hardware version the six scalar
 * fields end at 40 + 4 * floor(nameLength / 4) bytes. The failing field write
 * is the one which crosses the capacity boundary 64 or 128.
 */

/**
 * @tc.name: SensorMarshalling_FailSensorId
 * @tc.desc: Test Marshalling fails when writing the sensor id fails.
 * @tc.type: FUNC
 */
HWTEST_F(SensorIpcTest, SensorMarshalling_FailSensorId, TestSize.Level1)
{
    Sensor sensor = MakeFullSensor();
    Parcel parcel;
    PrimeParcel(parcel, 0U);
    EXPECT_FALSE(sensor.Marshalling(parcel));
}

/**
 * @tc.name: SensorMarshalling_FailSensorTypeId
 * @tc.desc: Test Marshalling fails when writing the sensor type id fails.
 * @tc.type: FUNC
 */
HWTEST_F(SensorIpcTest, SensorMarshalling_FailSensorTypeId, TestSize.Level1)
{
    Sensor sensor = MakeFullSensor();
    Parcel parcel;
    // 60 primed bytes + 4 bytes sensor id end exactly at the capacity boundary.
    PrimeParcel(parcel, TEST_PRIME_COUNT, 64U);
    EXPECT_FALSE(sensor.Marshalling(parcel));
}

/**
 * @tc.name: SensorMarshalling_FailSensorName
 * @tc.desc: Test Marshalling fails when writing the sensor name fails.
 * @tc.type: FUNC
 */
HWTEST_F(SensorIpcTest, SensorMarshalling_FailSensorName, TestSize.Level1)
{
    Sensor sensor = MakeSensor(52);
    Parcel parcel;
    PrimeParcel(parcel, 64U);
    EXPECT_FALSE(sensor.Marshalling(parcel));
}

/**
 * @tc.name: SensorMarshalling_FailVendorName
 * @tc.desc: Test Marshalling fails when writing the vendor name fails.
 * @tc.type: FUNC
 */
HWTEST_F(SensorIpcTest, SensorMarshalling_FailVendorName, TestSize.Level1)
{
    Sensor sensor = MakeSensor(48);
    Parcel parcel;
    PrimeParcel(parcel, 64U);
    EXPECT_FALSE(sensor.Marshalling(parcel));
}

/**
 * @tc.name: SensorMarshalling_FailFirmwareVersion
 * @tc.desc: Test Marshalling fails when writing the firmware version fails.
 * @tc.type: FUNC
 */
HWTEST_F(SensorIpcTest, SensorMarshalling_FailFirmwareVersion, TestSize.Level1)
{
    Sensor sensor = MakeSensor(40);
    Parcel parcel;
    PrimeParcel(parcel, 64U);
    EXPECT_FALSE(sensor.Marshalling(parcel));
}

/**
 * @tc.name: SensorMarshalling_FailHardwareVersion
 * @tc.desc: Test Marshalling fails when writing the hardware version fails.
 * @tc.type: FUNC
 */
HWTEST_F(SensorIpcTest, SensorMarshalling_FailHardwareVersion, TestSize.Level1)
{
    Sensor sensor = MakeSensor(32);
    Parcel parcel;
    PrimeParcel(parcel, 64U);
    EXPECT_FALSE(sensor.Marshalling(parcel));
}

/**
 * @tc.name: SensorMarshalling_FailMaxRange
 * @tc.desc: Test Marshalling fails when writing the max range fails.
 * @tc.type: FUNC
 */
HWTEST_F(SensorIpcTest, SensorMarshalling_FailMaxRange, TestSize.Level1)
{
    Sensor sensor = MakeSensor(24);
    Parcel parcel;
    PrimeParcel(parcel, 64U);
    EXPECT_FALSE(sensor.Marshalling(parcel));
}

/**
 * @tc.name: SensorMarshalling_FailResolution
 * @tc.desc: Test Marshalling fails when writing the resolution fails.
 * @tc.type: FUNC
 */
HWTEST_F(SensorIpcTest, SensorMarshalling_FailResolution, TestSize.Level1)
{
    Sensor sensor = MakeSensor(20);
    Parcel parcel;
    PrimeParcel(parcel, 64U);
    EXPECT_FALSE(sensor.Marshalling(parcel));
}

/**
 * @tc.name: SensorMarshalling_FailPower
 * @tc.desc: Test Marshalling fails when writing the power fails.
 * @tc.type: FUNC
 */
HWTEST_F(SensorIpcTest, SensorMarshalling_FailPower, TestSize.Level1)
{
    Sensor sensor = MakeSensor(16);
    Parcel parcel;
    PrimeParcel(parcel, 64U);
    EXPECT_FALSE(sensor.Marshalling(parcel));
}

/**
 * @tc.name: SensorMarshalling_FailFlags
 * @tc.desc: Test Marshalling fails when writing the flags fail.
 * @tc.type: FUNC
 */
HWTEST_F(SensorIpcTest, SensorMarshalling_FailFlags, TestSize.Level1)
{
    Sensor sensor = MakeSensor(12);
    Parcel parcel;
    PrimeParcel(parcel, 64U);
    EXPECT_FALSE(sensor.Marshalling(parcel));
}

/**
 * @tc.name: SensorMarshalling_FailFifoMaxEventCount
 * @tc.desc: Test Marshalling fails when writing the fifo max event count fails.
 * @tc.type: FUNC
 */
HWTEST_F(SensorIpcTest, SensorMarshalling_FailFifoMaxEventCount, TestSize.Level1)
{
    Sensor sensor = MakeSensor(8);
    Parcel parcel;
    PrimeParcel(parcel, 64U);
    EXPECT_FALSE(sensor.Marshalling(parcel));
}

/**
 * @tc.name: SensorMarshalling_FailMinSamplePeriod
 * @tc.desc: Test Marshalling fails when writing the min sample period fails.
 * @tc.type: FUNC
 */
HWTEST_F(SensorIpcTest, SensorMarshalling_FailMinSamplePeriod, TestSize.Level1)
{
    Sensor sensor = MakeSensor(0);
    Parcel parcel;
    PrimeParcel(parcel, 64U);
    EXPECT_FALSE(sensor.Marshalling(parcel));
}

/**
 * @tc.name: SensorMarshalling_FailMaxSamplePeriod
 * @tc.desc: Test Marshalling fails when writing the max sample period fails.
 * @tc.type: FUNC
 */
HWTEST_F(SensorIpcTest, SensorMarshalling_FailMaxSamplePeriod, TestSize.Level1)
{
    Sensor sensor = MakeSensor(56);
    Parcel parcel;
    PrimeParcel(parcel, 128U);
    EXPECT_FALSE(sensor.Marshalling(parcel));
}

/**
 * @tc.name: SensorMarshalling_FailDeviceId
 * @tc.desc: Test Marshalling fails when writing the device id fails.
 * @tc.type: FUNC
 */
HWTEST_F(SensorIpcTest, SensorMarshalling_FailDeviceId, TestSize.Level1)
{
    Sensor sensor = MakeSensor(52);
    Parcel parcel;
    PrimeParcel(parcel, 128U);
    EXPECT_FALSE(sensor.Marshalling(parcel));
}

/**
 * @tc.name: SensorMarshalling_FailLocation
 * @tc.desc: Test Marshalling fails when writing the location fails.
 * @tc.type: FUNC
 */
HWTEST_F(SensorIpcTest, SensorMarshalling_FailLocation, TestSize.Level1)
{
    Sensor sensor = MakeSensor(48);
    Parcel parcel;
    PrimeParcel(parcel, 128U);
    EXPECT_FALSE(sensor.Marshalling(parcel));
}

/**
 * @tc.name: SensorMarshalling_FailIsMockSensor
 * @tc.desc: Test Marshalling fails when writing the mock flag fails.
 * @tc.type: FUNC
 */
HWTEST_F(SensorIpcTest, SensorMarshalling_FailIsMockSensor, TestSize.Level1)
{
    Sensor sensor = MakeSensor(44);
    Parcel parcel;
    PrimeParcel(parcel, 128U);
    EXPECT_FALSE(sensor.Marshalling(parcel));
}

/**
 * @tc.name: SensorDescriptionIPCMarshalling_001
 * @tc.desc: Test SensorDescriptionIPC::Marshalling round trip.
 * @tc.type: FUNC
 */
HWTEST_F(SensorIpcTest, SensorDescriptionIPCMarshalling_001, TestSize.Level1)
{
    SensorDescriptionIPC desc(TEST_DEVICE_ID, TEST_SENSOR_TYPE_ID, TEST_SENSOR_ID, TEST_LOCATION);
    Parcel parcel;
    EXPECT_TRUE(desc.Marshalling(parcel));
    SensorDescriptionIPC *restored = SensorDescriptionIPC::Unmarshalling(parcel);
    VerifyDescriptionIPC(restored);
    delete restored;
}

/**
 * @tc.name: SensorDescriptionIPCMarshalling_FailDeviceId
 * @tc.desc: Test SensorDescriptionIPC::Marshalling fails at the device id.
 * @tc.type: FUNC
 */
HWTEST_F(SensorIpcTest, SensorDescriptionIPCMarshalling_FailDeviceId, TestSize.Level1)
{
    SensorDescriptionIPC desc(TEST_DEVICE_ID, TEST_SENSOR_TYPE_ID, TEST_SENSOR_ID, TEST_LOCATION);
    Parcel parcel;
    PrimeParcel(parcel, 0U);
    EXPECT_FALSE(desc.Marshalling(parcel));
}

/**
 * @tc.name: SensorDescriptionIPCMarshalling_FailSensorType
 * @tc.desc: Test SensorDescriptionIPC::Marshalling fails at the sensor type.
 * @tc.type: FUNC
 */
HWTEST_F(SensorIpcTest, SensorDescriptionIPCMarshalling_FailSensorType, TestSize.Level1)
{
    SensorDescriptionIPC desc(TEST_DEVICE_ID, TEST_SENSOR_TYPE_ID, TEST_SENSOR_ID, TEST_LOCATION);
    Parcel parcel;
    PrimeParcel(parcel, TEST_PRIME_COUNT, 64U);
    EXPECT_FALSE(desc.Marshalling(parcel));
}

/**
 * @tc.name: SensorDescriptionIPCMarshalling_FailSensorId
 * @tc.desc: Test SensorDescriptionIPC::Marshalling fails at the sensor id.
 * @tc.type: FUNC
 */
HWTEST_F(SensorIpcTest, SensorDescriptionIPCMarshalling_FailSensorId, TestSize.Level1)
{
    SensorDescriptionIPC desc(TEST_DEVICE_ID, TEST_SENSOR_TYPE_ID, TEST_SENSOR_ID, TEST_LOCATION);
    Parcel parcel;
    PrimeParcel(parcel, 14, 64U);
    EXPECT_FALSE(desc.Marshalling(parcel));
}

/**
 * @tc.name: SensorDescriptionIPCMarshalling_FailLocation
 * @tc.desc: Test SensorDescriptionIPC::Marshalling fails at the location.
 * @tc.type: FUNC
 */
HWTEST_F(SensorIpcTest, SensorDescriptionIPCMarshalling_FailLocation, TestSize.Level1)
{
    SensorDescriptionIPC desc(TEST_DEVICE_ID, TEST_SENSOR_TYPE_ID, TEST_SENSOR_ID, TEST_LOCATION);
    Parcel parcel;
    PrimeParcel(parcel, 13, 64U);
    EXPECT_FALSE(desc.Marshalling(parcel));
}

/**
 * @tc.name: SensorDescriptionIPCUnmarshalling_001
 * @tc.desc: Test SensorDescriptionIPC::Unmarshalling fails on an empty parcel.
 * @tc.type: FUNC
 */
HWTEST_F(SensorIpcTest, SensorDescriptionIPCUnmarshalling_001, TestSize.Level1)
{
    Parcel parcel;
    EXPECT_EQ(SensorDescriptionIPC::Unmarshalling(parcel), nullptr);
}

/**
 * @tc.name: SensorDescriptionIPCUnmarshalling_002
 * @tc.desc: Test SensorDescriptionIPC::Unmarshalling fails field by field.
 * @tc.type: FUNC
 */
HWTEST_F(SensorIpcTest, SensorDescriptionIPCUnmarshalling_002, TestSize.Level1)
{
    Parcel one;
    EXPECT_TRUE(one.WriteInt32(TEST_DEVICE_ID));
    EXPECT_EQ(SensorDescriptionIPC::Unmarshalling(one), nullptr);
    Parcel two;
    EXPECT_TRUE(two.WriteInt32(TEST_DEVICE_ID));
    EXPECT_TRUE(two.WriteInt32(TEST_SENSOR_TYPE_ID));
    EXPECT_EQ(SensorDescriptionIPC::Unmarshalling(two), nullptr);
    Parcel three;
    EXPECT_TRUE(three.WriteInt32(TEST_DEVICE_ID));
    EXPECT_TRUE(three.WriteInt32(TEST_SENSOR_TYPE_ID));
    EXPECT_TRUE(three.WriteInt32(TEST_SENSOR_ID));
    EXPECT_EQ(SensorDescriptionIPC::Unmarshalling(three), nullptr);
}
} // namespace
} // namespace Sensors
} // namespace OHOS
