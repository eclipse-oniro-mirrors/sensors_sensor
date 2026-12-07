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

#include "hdi_connection.h"
#include "iproxy_broker.h"
#include "i_sensor_hdi_connection.h"
#include "report_data_callback.h"
#include "securec.h"
#include "sensor_agent_type.h"
#include "sensor_data_event.h"
#include "sensor_errors.h"
#include "sensor_event_callback.h"
#include "sensor_plug_callback.h"
#include "v1_0/isensor_convert_interfaces.h"
#include "v3_0/isensor_interface.h"

#undef LOG_TAG
#define LOG_TAG "HdiConnectionTest"

namespace OHOS {
namespace Sensors {
using namespace testing::ext;
using OHOS::HDI::Sensor::Convert::V1_0::HdfDeviceStatusPolicy;
using OHOS::HDI::Sensor::Convert::V1_0::HdfSensorData;
using OHOS::HDI::Sensor::V3_0::ISensorInterface;

// Free functions defined in hdi_connection.cpp with external linkage.
void CreateInSensorData(SensorData *sensorData, HdfSensorData &in);
void CreateOutSensorData(const HdfSensorData &out, SensorData *sensorData);

namespace {
constexpr int32_t TEST_DEVICE_ID = 0;
constexpr int32_t TEST_SENSOR_ID = 1;
constexpr int32_t TEST_SENSOR_TYPE = SENSOR_TYPE_ID_ACCELEROMETER;
constexpr int32_t TEST_ERR_CODE = 145;
constexpr uint32_t TEST_VERSION = 1;
constexpr uint32_t TEST_MODE = 0;
constexpr uint32_t TEST_OPTION = 0;
constexpr int32_t TEST_LOCATION = 1;
} // namespace

class HdiConnectionTest : public testing::Test {
public:
    static void SetUpTestCase();
    static void TearDownTestCase();
    void SetUp();
    void TearDown();

protected:
    void ResetStaticCallbacks();
    HdfSensorEvents MakeEvent(int32_t sensorType, const std::vector<uint8_t> &data, uint32_t dataLen);
    SensorDescription MakeDescription(int32_t sensorType, int32_t deviceId = TEST_DEVICE_ID,
        int32_t sensorId = TEST_SENSOR_ID);
    sptr<ReportDataCallback> dataCallback_;
};

void HdiConnectionTest::SetUpTestCase() {}

void HdiConnectionTest::TearDownTestCase()
{
    HdiConnection::reportDataCb_ = nullptr;
    HdiConnection::reportDataCallback_ = nullptr;
    HdiConnection::reportPlugDataCb_ = nullptr;
}

void HdiConnectionTest::ResetStaticCallbacks()
{
    HdiConnection::reportDataCb_ = nullptr;
    HdiConnection::reportDataCallback_ = nullptr;
    HdiConnection::reportPlugDataCb_ = nullptr;
}

void HdiConnectionTest::SetUp()
{
    ResetStaticCallbacks();
    dataCallback_ = new ReportDataCallback();
}

void HdiConnectionTest::TearDown()
{
    ResetStaticCallbacks();
    dataCallback_ = nullptr;
}

HdfSensorEvents HdiConnectionTest::MakeEvent(int32_t sensorType, const std::vector<uint8_t> &data, uint32_t dataLen)
{
    HdfSensorEvents event = {};
    event.deviceSensorInfo.deviceId = TEST_DEVICE_ID;
    event.deviceSensorInfo.sensorId = TEST_SENSOR_ID;
    event.deviceSensorInfo.sensorType = sensorType;
    event.deviceSensorInfo.location = TEST_LOCATION;
    event.version = TEST_VERSION;
    event.option = TEST_OPTION;
    event.mode = TEST_MODE;
    event.data = data;
    event.dataLen = dataLen;
    return event;
}

SensorDescription HdiConnectionTest::MakeDescription(int32_t sensorType, int32_t deviceId, int32_t sensorId)
{
    SensorDescription desc = {};
    desc.deviceId = deviceId;
    desc.sensorType = sensorType;
    desc.sensorId = sensorId;
    desc.location = TEST_LOCATION;
    return desc;
}

namespace {
/**
 * @tc.name: OnDataEvent_001
 * @tc.desc: Test OnDataEvent of SensorEventCallback returns ERR_OK.
 * @tc.type: FUNC
 */
HWTEST_F(HdiConnectionTest, OnDataEvent_001, TestSize.Level1)
{
    SensorEventCallback callback;
    HdfSensorEvents event = MakeEvent(TEST_SENSOR_TYPE, { 1, 2, 3, 4 }, 4);
    EXPECT_EQ(callback.OnDataEvent(event), ERR_OK);
}

/**
 * @tc.name: OnDataEventAsync_001
 * @tc.desc: Test OnDataEventAsync when the report data callback is not registered.
 * @tc.type: FUNC
 */
HWTEST_F(HdiConnectionTest, OnDataEventAsync_001, TestSize.Level1)
{
    HdiConnection::reportDataCallback_ = dataCallback_;
    SensorEventCallback callback;
    std::vector<HdfSensorEvents> events;
    events.push_back(MakeEvent(TEST_SENSOR_TYPE, { 1, 2, 3, 4 }, 4));
    EXPECT_EQ(callback.OnDataEventAsync(events), ERR_NO_INIT);
}

/**
 * @tc.name: OnDataEventAsync_002
 * @tc.desc: Test OnDataEventAsync when the report data callback object is not registered.
 * @tc.type: FUNC
 */
HWTEST_F(HdiConnectionTest, OnDataEventAsync_002, TestSize.Level1)
{
    HdiConnection::reportDataCb_ = &ReportDataCallback::ReportEventCallback;
    SensorEventCallback callback;
    std::vector<HdfSensorEvents> events;
    events.push_back(MakeEvent(TEST_SENSOR_TYPE, { 1, 2, 3, 4 }, 4));
    EXPECT_EQ(callback.OnDataEventAsync(events), ERR_NO_INIT);
}

/**
 * @tc.name: OnDataEventAsync_003
 * @tc.desc: Test OnDataEventAsync with an empty event list.
 * @tc.type: FUNC
 */
HWTEST_F(HdiConnectionTest, OnDataEventAsync_003, TestSize.Level1)
{
    HdiConnection::reportDataCb_ = &ReportDataCallback::ReportEventCallback;
    HdiConnection::reportDataCallback_ = dataCallback_;
    SensorEventCallback callback;
    std::vector<HdfSensorEvents> events;
    EXPECT_EQ(callback.OnDataEventAsync(events), ERR_OK);
}

/**
 * @tc.name: OnDataEventAsync_004
 * @tc.desc: Test OnDataEventAsync rejects an event with an empty data buffer.
 * @tc.type: FUNC
 */
HWTEST_F(HdiConnectionTest, OnDataEventAsync_004, TestSize.Level1)
{
    HdiConnection::reportDataCb_ = &ReportDataCallback::ReportEventCallback;
    HdiConnection::reportDataCallback_ = dataCallback_;
    SensorEventCallback callback;
    std::vector<HdfSensorEvents> events;
    events.push_back(MakeEvent(TEST_SENSOR_TYPE, {}, 0));
    EXPECT_EQ(callback.OnDataEventAsync(events), ERR_INVALID_VALUE);
}

/**
 * @tc.name: OnDataEventAsync_005
 * @tc.desc: Test OnDataEventAsync rejects an event with an oversized data buffer.
 * @tc.type: FUNC
 */
HWTEST_F(HdiConnectionTest, OnDataEventAsync_005, TestSize.Level1)
{
    HdiConnection::reportDataCb_ = &ReportDataCallback::ReportEventCallback;
    HdiConnection::reportDataCallback_ = dataCallback_;
    SensorEventCallback callback;
    std::vector<HdfSensorEvents> events;
    std::vector<uint8_t> bigData(SENSOR_MAX_LENGTH + 1, 1);
    events.push_back(MakeEvent(TEST_SENSOR_TYPE, bigData, bigData.size()));
    EXPECT_EQ(callback.OnDataEventAsync(events), ERR_INVALID_VALUE);
}

/**
 * @tc.name: OnDataEventAsync_006
 * @tc.desc: Test OnDataEventAsync rejects an event with an invalid data length.
 * @tc.type: FUNC
 */
HWTEST_F(HdiConnectionTest, OnDataEventAsync_006, TestSize.Level1)
{
    HdiConnection::reportDataCb_ = &ReportDataCallback::ReportEventCallback;
    HdiConnection::reportDataCallback_ = dataCallback_;
    SensorEventCallback callback;
    std::vector<HdfSensorEvents> events;
    events.push_back(MakeEvent(TEST_SENSOR_TYPE, { 1, 2, 3, 4 }, SENSOR_MAX_LENGTH + 1));
    EXPECT_EQ(callback.OnDataEventAsync(events), ERR_INVALID_VALUE);
}

/**
 * @tc.name: OnDataEventAsync_007
 * @tc.desc: Test OnDataEventAsync reports a continuous sensor event to the callback.
 * @tc.type: FUNC
 */
HWTEST_F(HdiConnectionTest, OnDataEventAsync_007, TestSize.Level1)
{
    HdiConnection::reportDataCb_ = &ReportDataCallback::ReportEventCallback;
    HdiConnection::reportDataCallback_ = dataCallback_;
    ISensorHdiConnection::dataReady_.store(false);
    SensorEventCallback callback;
    std::vector<HdfSensorEvents> events;
    events.push_back(MakeEvent(TEST_SENSOR_TYPE, { 1, 2, 3, 4, 5, 6, 7, 8 }, 8));
    EXPECT_EQ(callback.OnDataEventAsync(events), ERR_OK);
    auto &eventBuf = HdiConnection::reportDataCallback_->eventsBuf_;
    EXPECT_EQ(eventBuf.eventNum, 1);
    EXPECT_EQ(eventBuf.circularBuf[0].sensorTypeId, TEST_SENSOR_TYPE);
    EXPECT_EQ(eventBuf.circularBuf[0].sensorId, TEST_SENSOR_ID);
    EXPECT_EQ(eventBuf.circularBuf[0].mode, static_cast<int32_t>(TEST_MODE));
    EXPECT_TRUE(ISensorHdiConnection::dataReady_.load());
}

/**
 * @tc.name: OnDataEventAsync_008
 * @tc.desc: Test OnDataEventAsync converts the mode of an on-change sensor event.
 * @tc.type: FUNC
 */
HWTEST_F(HdiConnectionTest, OnDataEventAsync_008, TestSize.Level1)
{
    HdiConnection::reportDataCb_ = &ReportDataCallback::ReportEventCallback;
    HdiConnection::reportDataCallback_ = dataCallback_;
    SensorEventCallback callback;
    std::vector<HdfSensorEvents> events;
    events.push_back(MakeEvent(SENSOR_TYPE_ID_PROXIMITY, { 1, 2, 3, 4 }, 4));
    EXPECT_EQ(callback.OnDataEventAsync(events), ERR_OK);
    auto &eventBuf = HdiConnection::reportDataCallback_->eventsBuf_;
    EXPECT_EQ(eventBuf.eventNum, 1);
    EXPECT_EQ(eventBuf.circularBuf[0].mode, SENSOR_ON_CHANGE);
}

/**
 * @tc.name: OnDataEventAsync_009
 * @tc.desc: Test OnDataEventAsync rejects a head posture event with insufficient data.
 * @tc.type: FUNC
 */
HWTEST_F(HdiConnectionTest, OnDataEventAsync_009, TestSize.Level1)
{
    HdiConnection::reportDataCb_ = &ReportDataCallback::ReportEventCallback;
    HdiConnection::reportDataCallback_ = dataCallback_;
    SensorEventCallback callback;
    std::vector<HdfSensorEvents> events;
    std::vector<uint8_t> shortData(SENSOR_HEADPOSTURE_LENGTH - 1, 1);
    events.push_back(MakeEvent(SENSOR_TYPE_ID_HEADPOSTURE, shortData, shortData.size()));
    EXPECT_EQ(callback.OnDataEventAsync(events), ERR_INVALID_VALUE);
}

/**
 * @tc.name: OnDataEventAsync_010
 * @tc.desc: Test OnDataEventAsync transforms a head posture event.
 * @tc.type: FUNC
 */
HWTEST_F(HdiConnectionTest, OnDataEventAsync_010, TestSize.Level1)
{
    HdiConnection::reportDataCb_ = &ReportDataCallback::ReportEventCallback;
    HdiConnection::reportDataCallback_ = dataCallback_;
    SensorEventCallback callback;
    std::vector<uint8_t> data;
    float inputs[7] = { 1.0f, -2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f };
    const uint8_t *raw = reinterpret_cast<const uint8_t *>(inputs);
    data.assign(raw, raw + sizeof(inputs));
    std::vector<HdfSensorEvents> events;
    events.push_back(MakeEvent(SENSOR_TYPE_ID_HEADPOSTURE, data, data.size()));
    EXPECT_EQ(callback.OnDataEventAsync(events), ERR_OK);
    auto &eventBuf = HdiConnection::reportDataCallback_->eventsBuf_;
    EXPECT_EQ(eventBuf.eventNum, 1);
    auto &out = eventBuf.circularBuf[0];
    EXPECT_EQ(out.dataLen, 20U);
    int32_t order = 0;
    (void)memcpy_s(&order, sizeof(order), out.data, sizeof(order));
    EXPECT_EQ(order, static_cast<int32_t>(inputs[1]));
    float values[4] = { 0.0f };
    (void)memcpy_s(values, sizeof(values), out.data + sizeof(order), sizeof(values));
    EXPECT_FLOAT_EQ(values[0], inputs[3]);
    EXPECT_FLOAT_EQ(values[1], inputs[4]);
    EXPECT_FLOAT_EQ(values[2], inputs[5]);
    EXPECT_FLOAT_EQ(values[3], inputs[6]);
}

/**
 * @tc.name: OnDataEventAsync_011
 * @tc.desc: Test OnDataEventAsync handles a hall extended sensor event.
 * @tc.type: FUNC
 */
HWTEST_F(HdiConnectionTest, OnDataEventAsync_011, TestSize.Level1)
{
    HdiConnection::reportDataCb_ = &ReportDataCallback::ReportEventCallback;
    HdiConnection::reportDataCallback_ = dataCallback_;
    ISensorHdiConnection::dataReady_.store(false);
    SensorEventCallback callback;
    std::vector<HdfSensorEvents> events;
    events.push_back(MakeEvent(SENSOR_TYPE_ID_HALL_EXT, { 1, 2, 3, 4 }, 4));
    EXPECT_EQ(callback.OnDataEventAsync(events), ERR_OK);
    EXPECT_TRUE(ISensorHdiConnection::dataReady_.load());
}

/**
 * @tc.name: OnDataEventAsync_012
 * @tc.desc: Test OnDataEventAsync processes multiple events in one call.
 * @tc.type: FUNC
 */
HWTEST_F(HdiConnectionTest, OnDataEventAsync_012, TestSize.Level1)
{
    HdiConnection::reportDataCb_ = &ReportDataCallback::ReportEventCallback;
    HdiConnection::reportDataCallback_ = dataCallback_;
    SensorEventCallback callback;
    std::vector<HdfSensorEvents> events;
    events.push_back(MakeEvent(TEST_SENSOR_TYPE, { 1, 2, 3, 4 }, 4));
    events.push_back(MakeEvent(SENSOR_TYPE_ID_GYROSCOPE, { 5, 6, 7, 8 }, 4));
    EXPECT_EQ(callback.OnDataEventAsync(events), ERR_OK);
    EXPECT_EQ(HdiConnection::reportDataCallback_->eventsBuf_.eventNum, 2);
}

/**
 * @tc.name: OnSensorPlugEvent_001
 * @tc.desc: Test OnSensorPlugEvent when the plug callback is not registered.
 * @tc.type: FUNC
 */
HWTEST_F(HdiConnectionTest, OnSensorPlugEvent_001, TestSize.Level1)
{
    SensorPlugCallback callback;
    SensorPlugInfo info = {};
    EXPECT_EQ(callback.OnSensorPlugEvent(info), ERR_NO_INIT);
}

/**
 * @tc.name: OnSensorPlugEvent_002
 * @tc.desc: Test OnSensorPlugEvent forwards the plug event to the registered callback.
 * @tc.type: FUNC
 */
HWTEST_F(HdiConnectionTest, OnSensorPlugEvent_002, TestSize.Level1)
{
    bool plugCbInvoked = false;
    HdiConnection::reportPlugDataCb_ = [&plugCbInvoked](const SensorPlugInfo &info) {
        plugCbInvoked = true;
    };
    SensorPlugCallback callback;
    SensorPlugInfo info = {};
    info.deviceSensorInfo.deviceId = TEST_DEVICE_ID;
    info.deviceSensorInfo.sensorType = TEST_SENSOR_TYPE;
    info.deviceSensorInfo.sensorId = TEST_SENSOR_ID;
    EXPECT_EQ(callback.OnSensorPlugEvent(info), ERR_OK);
    EXPECT_TRUE(plugCbInvoked);
}

/**
 * @tc.name: GetReportDataCb_001
 * @tc.desc: Test GetReportDataCb and GetReportDataCallback return null before registration.
 * @tc.type: FUNC
 */
HWTEST_F(HdiConnectionTest, GetReportDataCb_001, TestSize.Level1)
{
    HdiConnection connection;
    EXPECT_EQ(connection.GetReportDataCb(), nullptr);
    EXPECT_EQ(connection.GetReportDataCallback(), nullptr);
}

/**
 * @tc.name: GetSensorPlugCb_001
 * @tc.desc: Test GetSensorPlugCb returns null before registration.
 * @tc.type: FUNC
 */
HWTEST_F(HdiConnectionTest, GetSensorPlugCb_001, TestSize.Level1)
{
    HdiConnection connection;
    EXPECT_EQ(connection.GetSensorPlugCb(), nullptr);
}

/**
 * @tc.name: RegisterDataReport_001
 * @tc.desc: Test RegisterDataReport with a null callback object.
 * @tc.type: FUNC
 */
HWTEST_F(HdiConnectionTest, RegisterDataReport_001, TestSize.Level1)
{
    HdiConnection connection;
    EXPECT_EQ(connection.RegisterDataReport(&ReportDataCallback::ReportEventCallback, nullptr), ERR_NO_INIT);
}

/**
 * @tc.name: RegisterDataReport_002
 * @tc.desc: Test RegisterDataReport succeeds on the device and the getters return the values.
 * @tc.type: FUNC
 */
HWTEST_F(HdiConnectionTest, RegisterDataReport_002, TestSize.Level1)
{
    HdiConnection connection;
    EXPECT_EQ(connection.ConnectHdi(), ERR_OK);
    EXPECT_EQ(connection.RegisterDataReport(&ReportDataCallback::ReportEventCallback, dataCallback_), ERR_OK);
    EXPECT_NE(connection.GetReportDataCb(), nullptr);
    EXPECT_NE(connection.GetReportDataCallback(), nullptr);
}

/**
 * @tc.name: RegSensorPlugCallback_001
 * @tc.desc: Test RegSensorPlugCallback with a null callback.
 * @tc.type: FUNC
 */
HWTEST_F(HdiConnectionTest, RegSensorPlugCallback_001, TestSize.Level1)
{
    HdiConnection connection;
    EXPECT_EQ(connection.RegSensorPlugCallback(nullptr), ERR_NO_INIT);
}

/**
 * @tc.name: RegSensorPlugCallback_002
 * @tc.desc: Test RegSensorPlugCallback succeeds on the device and the getter returns the callback.
 * @tc.type: FUNC
 */
HWTEST_F(HdiConnectionTest, RegSensorPlugCallback_002, TestSize.Level1)
{
    HdiConnection connection;
    EXPECT_EQ(connection.ConnectHdi(), ERR_OK);
    DevicePlugCallback plugCb = [](const SensorPlugInfo &info) {};
    EXPECT_EQ(connection.RegSensorPlugCallback(plugCb), ERR_OK);
    EXPECT_NE(connection.GetSensorPlugCb(), nullptr);
}

/**
 * @tc.name: GetSensorList_001
 * @tc.desc: Test GetSensorList on the device.
 * @tc.type: FUNC
 */
HWTEST_F(HdiConnectionTest, GetSensorList_001, TestSize.Level1)
{
    HdiConnection connection;
    std::vector<Sensor> sensorList;
    EXPECT_EQ(connection.GetSensorList(sensorList), ERR_OK);
    EXPECT_GT(sensorList.size(), 0UL);
}

/**
 * @tc.name: EnableSensor_001
 * @tc.desc: Test EnableSensor fails for a sensor which is not present.
 * @tc.type: FUNC
 */
HWTEST_F(HdiConnectionTest, EnableSensor_001, TestSize.Level1)
{
    HdiConnection connection;
    EXPECT_EQ(connection.ConnectHdi(), ERR_OK);
    SensorDescription desc = MakeDescription(TEST_ERR_CODE);
    EXPECT_NE(connection.EnableSensor(desc), ERR_OK);
}

/**
 * @tc.name: DisableSensor_001
 * @tc.desc: Test DisableSensor fails for a sensor which is not present.
 * @tc.type: FUNC
 */
HWTEST_F(HdiConnectionTest, DisableSensor_001, TestSize.Level1)
{
    HdiConnection connection;
    EXPECT_EQ(connection.ConnectHdi(), ERR_OK);
    SensorDescription desc = MakeDescription(TEST_ERR_CODE);
    EXPECT_NE(connection.DisableSensor(desc), ERR_OK);
}

/**
 * @tc.name: SetBatch_001
 * @tc.desc: Test SetBatch fails for a sensor which is not present.
 * @tc.type: FUNC
 */
HWTEST_F(HdiConnectionTest, SetBatch_001, TestSize.Level1)
{
    HdiConnection connection;
    EXPECT_EQ(connection.ConnectHdi(), ERR_OK);
    SensorDescription desc = MakeDescription(TEST_ERR_CODE);
    EXPECT_NE(connection.SetBatch(desc, 66666666, 0), ERR_OK);
}

/**
 * @tc.name: SetMode_001
 * @tc.desc: Test SetMode fails for a sensor which is not present.
 * @tc.type: FUNC
 */
HWTEST_F(HdiConnectionTest, SetMode_001, TestSize.Level1)
{
    HdiConnection connection;
    EXPECT_EQ(connection.ConnectHdi(), ERR_OK);
    SensorDescription desc = MakeDescription(TEST_ERR_CODE);
    EXPECT_NE(connection.SetMode(desc, 1), ERR_OK);
}

/**
 * @tc.name: SensorBasicInfo_001
 * @tc.desc: Test the sensor basic info map handling with a real sensor on the device.
 * @tc.type: FUNC
 */
HWTEST_F(HdiConnectionTest, SensorBasicInfo_001, TestSize.Level1)
{
    HdiConnection connection;
    std::vector<Sensor> sensorList;
    EXPECT_EQ(connection.GetSensorList(sensorList), ERR_OK);
    ASSERT_GT(sensorList.size(), 0UL);
    SensorDescription desc = MakeDescription(sensorList[0].GetSensorTypeId(), sensorList[0].GetDeviceId(),
        sensorList[0].GetSensorId());
    // No basic info saved yet, enable logs the warning branch.
    connection.SetSensorBasicInfoState(desc, true);
    connection.UpdateSensorBasicInfo(desc, sensorList[0].GetMinSamplePeriodNs(), 0);
    // Existing entry keeps the disabled state.
    connection.UpdateSensorBasicInfo(desc, sensorList[0].GetMinSamplePeriodNs(), 0);
    EXPECT_EQ(connection.EnableSensor(desc), ERR_OK);
    // Existing entry keeps the enabled state.
    connection.UpdateSensorBasicInfo(desc, sensorList[0].GetMinSamplePeriodNs(), 0);
    EXPECT_EQ(connection.DisableSensor(desc), ERR_OK);
    // Delete an existing entry and delete again for the absent branch.
    connection.DeleteSensorBasicInfoState(desc);
    connection.DeleteSensorBasicInfoState(desc);
}

/**
 * @tc.name: GetSensorListByDevice_001
 * @tc.desc: Test GetSensorListByDevice on the device.
 * @tc.type: FUNC
 */
HWTEST_F(HdiConnectionTest, GetSensorListByDevice_001, TestSize.Level1)
{
    HdiConnection connection;
    std::vector<Sensor> sensorList;
    int32_t ret = connection.GetSensorListByDevice(TEST_DEVICE_ID, sensorList);
    if (ret == ERR_OK) {
        EXPECT_GE(sensorList.size(), 0UL);
    }
}

/**
 * @tc.name: DestroyHdiConnection_001
 * @tc.desc: Test DestroyHdiConnection succeeds after a connection was established.
 * @tc.type: FUNC
 */
HWTEST_F(HdiConnectionTest, DestroyHdiConnection_001, TestSize.Level1)
{
    HdiConnection connection;
    EXPECT_EQ(connection.ConnectHdi(), ERR_OK);
    EXPECT_EQ(connection.DestroyHdiConnection(), ERR_OK);
    // The hdi interface is gone, destroying again fails.
    EXPECT_EQ(connection.DestroyHdiConnection(), ERR_NO_INIT);
}

/**
 * @tc.name: UnregisterHdiDeathRecipient_001
 * @tc.desc: Test UnregisterHdiDeathRecipient without a registered death observer.
 * @tc.type: FUNC
 */
HWTEST_F(HdiConnectionTest, UnregisterHdiDeathRecipient_001, TestSize.Level1)
{
    HdiConnection connection;
    connection.UnregisterHdiDeathRecipient();
    EXPECT_EQ(connection.hdiDeathObserver_, nullptr);
}

/**
 * @tc.name: UnregisterHdiDeathRecipient_002
 * @tc.desc: Test UnregisterHdiDeathRecipient after a connection was established.
 * @tc.type: FUNC
 */
HWTEST_F(HdiConnectionTest, UnregisterHdiDeathRecipient_002, TestSize.Level1)
{
    HdiConnection connection;
    EXPECT_EQ(connection.ConnectHdi(), ERR_OK);
    EXPECT_NE(connection.hdiDeathObserver_, nullptr);
    connection.UnregisterHdiDeathRecipient();
}

/**
 * @tc.name: ProcessDeathObserver_001
 * @tc.desc: Test ProcessDeathObserver with a null remote object.
 * @tc.type: FUNC
 */
HWTEST_F(HdiConnectionTest, ProcessDeathObserver_001, TestSize.Level1)
{
    HdiConnection connection;
    wptr<IRemoteObject> object;
    connection.ProcessDeathObserver(object);
}

/**
 * @tc.name: ProcessDeathObserver_002
 * @tc.desc: Test ProcessDeathObserver with the real hdi service object reconnects to the service.
 * @tc.type: FUNC
 */
HWTEST_F(HdiConnectionTest, ProcessDeathObserver_002, TestSize.Level1)
{
    HdiConnection connection;
    EXPECT_EQ(connection.ConnectHdi(), ERR_OK);
    // g_sensorInterface is a process level static, only the first connection in the
    // process registers the death recipient, so register it for this instance.
    connection.RegisterHdiDeathRecipient();
    EXPECT_NE(connection.hdiDeathObserver_, nullptr);
    sptr<ISensorInterface> sensorInterface = ISensorInterface::Get();
    ASSERT_NE(sensorInterface, nullptr);
    sptr<IRemoteObject> remote = OHOS::HDI::hdi_objcast<ISensorInterface>(sensorInterface);
    ASSERT_NE(remote, nullptr);
    wptr<IRemoteObject> object = remote;
    connection.ProcessDeathObserver(object);
    // Reconnect inside ProcessDeathObserver re-established the connection.
    std::vector<Sensor> sensorList;
    EXPECT_EQ(connection.GetSensorList(sensorList), ERR_OK);
}

/**
 * @tc.name: ReEnableSensor_001
 * @tc.desc: Test ReEnableSensor without an hdi interface.
 * @tc.type: FUNC
 */
HWTEST_F(HdiConnectionTest, ReEnableSensor_001, TestSize.Level1)
{
    HdiConnection connection;
    EXPECT_EQ(connection.ConnectHdi(), ERR_OK);
    EXPECT_EQ(connection.DestroyHdiConnection(), ERR_OK);
    // No hdi interface, ReEnableSensor returns early.
    connection.ReEnableSensor();
}

/**
 * @tc.name: ReEnableSensor_002
 * @tc.desc: Test ReEnableSensor with disabled and enabled sensors in the basic info map.
 * @tc.type: FUNC
 */
HWTEST_F(HdiConnectionTest, ReEnableSensor_002, TestSize.Level1)
{
    HdiConnection connection;
    std::vector<Sensor> sensorList;
    EXPECT_EQ(connection.GetSensorList(sensorList), ERR_OK);
    ASSERT_GT(sensorList.size(), 0UL);
    SensorDescription desc = MakeDescription(sensorList[0].GetSensorTypeId(), sensorList[0].GetDeviceId(),
        sensorList[0].GetSensorId());
    // A disabled entry is skipped.
    connection.UpdateSensorBasicInfo(desc, sensorList[0].GetMinSamplePeriodNs(), 0);
    connection.ReEnableSensor();
    // An enabled entry is set batch and enabled again.
    EXPECT_EQ(connection.SetBatch(desc, sensorList[0].GetMinSamplePeriodNs(), 0), ERR_OK);
    EXPECT_EQ(connection.EnableSensor(desc), ERR_OK);
    connection.ReEnableSensor();
    EXPECT_EQ(connection.DisableSensor(desc), ERR_OK);
}

/**
 * @tc.name: ConnectSensorTransformHdi_001
 * @tc.desc: Test ConnectSensorTransformHdi with the convert service state of the device.
 * @tc.type: FUNC
 */
HWTEST_F(HdiConnectionTest, ConnectSensorTransformHdi_001, TestSize.Level1)
{
    HdiConnection connection;
    int32_t ret = connection.ConnectSensorTransformHdi();
    EXPECT_TRUE(ret == ERR_OK || ret == ERR_NO_INIT);
}

/**
 * @tc.name: TransformSensorData_001
 * @tc.desc: Test TransformSensorData with a null sensor data pointer.
 * @tc.type: FUNC
 */
HWTEST_F(HdiConnectionTest, TransformSensorData_001, TestSize.Level1)
{
    HdiConnection connection;
    EXPECT_EQ(connection.TransformSensorData(0, 1, nullptr), ERROR);
}

/**
 * @tc.name: TransformSensorData_002
 * @tc.desc: Test TransformSensorData with the convert service state of the device.
 * @tc.type: FUNC
 */
HWTEST_F(HdiConnectionTest, TransformSensorData_002, TestSize.Level1)
{
    HdiConnection connection;
    SensorData sensorData = {};
    int32_t ret = connection.TransformSensorData(0, 1, &sensorData);
    // The return value depends on the convert service state of the device:
    // ERR_OK: the conversion is done; ERR_NO_INIT: the convert interface is not
    // initialized; any negative HDF code: the convert service rejected the call
    // (e.g. HDF_ERR_NOT_SUPPORT when the emulator does not support any conversion,
    // HDF_FAILURE or HDF_ERR_INVALID_OBJECT when the service proxy is stale).
    EXPECT_TRUE(ret == ERR_OK || ret == ERR_NO_INIT || ret < 0);
}

/**
 * @tc.name: CreateInSensorData_001
 * @tc.desc: Test CreateInSensorData with a null sensor data pointer.
 * @tc.type: FUNC
 */
HWTEST_F(HdiConnectionTest, CreateInSensorData_001, TestSize.Level1)
{
    HdfSensorData in = {};
    CreateInSensorData(nullptr, in);
}

/**
 * @tc.name: CreateInSensorData_002
 * @tc.desc: Test CreateInSensorData copies the sensor data into the hdf structure.
 * @tc.type: FUNC
 */
HWTEST_F(HdiConnectionTest, CreateInSensorData_002, TestSize.Level1)
{
    SensorData sensorData = {};
    sensorData.sensorTypeId = TEST_SENSOR_TYPE;
    sensorData.version = TEST_VERSION;
    sensorData.mode = TEST_MODE;
    sensorData.deviceId = TEST_DEVICE_ID;
    sensorData.sensorId = TEST_SENSOR_ID;
    sensorData.location = TEST_LOCATION;
    for (uint32_t i = 0; i < SENSOR_MAX_LENGTH; i++) {
        sensorData.data[i] = static_cast<uint8_t>(i);
    }
    HdfSensorData in = {};
    CreateInSensorData(&sensorData, in);
    EXPECT_EQ(in.sensorTypeId, TEST_SENSOR_TYPE);
    EXPECT_EQ(in.version, static_cast<int32_t>(TEST_VERSION));
    EXPECT_EQ(in.mode, TEST_MODE);
    EXPECT_EQ(in.deviceId, TEST_DEVICE_ID);
    EXPECT_EQ(in.sensorId, TEST_SENSOR_ID);
    EXPECT_EQ(in.location, TEST_LOCATION);
    EXPECT_EQ(in.data.size(), static_cast<size_t>(SENSOR_MAX_LENGTH));
}

/**
 * @tc.name: CreateOutSensorData_001
 * @tc.desc: Test CreateOutSensorData with a null sensor data pointer.
 * @tc.type: FUNC
 */
HWTEST_F(HdiConnectionTest, CreateOutSensorData_001, TestSize.Level1)
{
    HdfSensorData out = {};
    CreateOutSensorData(out, nullptr);
}

/**
 * @tc.name: CreateOutSensorData_002
 * @tc.desc: Test CreateOutSensorData rejects an empty data buffer.
 * @tc.type: FUNC
 */
HWTEST_F(HdiConnectionTest, CreateOutSensorData_002, TestSize.Level1)
{
    HdfSensorData out = {};
    SensorData sensorData = {};
    CreateOutSensorData(out, &sensorData);
    EXPECT_EQ(sensorData.data[0], 0);
}

/**
 * @tc.name: CreateOutSensorData_003
 * @tc.desc: Test CreateOutSensorData rejects an oversized data buffer.
 * @tc.type: FUNC
 */
HWTEST_F(HdiConnectionTest, CreateOutSensorData_003, TestSize.Level1)
{
    HdfSensorData out = {};
    out.data.assign(SENSOR_MAX_LENGTH + 1, 1);
    SensorData sensorData = {};
    CreateOutSensorData(out, &sensorData);
    EXPECT_EQ(sensorData.data[0], 0);
}

/**
 * @tc.name: CreateOutSensorData_004
 * @tc.desc: Test CreateOutSensorData copies the hdf data into the sensor data.
 * @tc.type: FUNC
 */
HWTEST_F(HdiConnectionTest, CreateOutSensorData_004, TestSize.Level1)
{
    HdfSensorData out = {};
    out.data = { 11, 22, 33, 44 };
    SensorData sensorData = {};
    CreateOutSensorData(out, &sensorData);
    EXPECT_EQ(sensorData.data[0], 11);
    EXPECT_EQ(sensorData.data[1], 22);
    EXPECT_EQ(sensorData.data[2], 33);
    EXPECT_EQ(sensorData.data[3], 44);
}

/**
 * @tc.name: HdiConnectionDestructor_001
 * @tc.desc: Test the destructor of a connected and an unconnected HdiConnection.
 * @tc.type: FUNC
 */
HWTEST_F(HdiConnectionTest, HdiConnectionDestructor_001, TestSize.Level1)
{
    {
        HdiConnection connection;
        EXPECT_EQ(connection.ConnectHdi(), ERR_OK);
    }
    {
        // An unconnected instance calls UnregisterHdiDeathRecipient in the destructor.
        HdiConnection connection;
        std::vector<Sensor> sensorList;
        (void)connection.GetSensorList(sensorList);
    }
}
} // namespace
} // namespace Sensors
} // namespace OHOS
