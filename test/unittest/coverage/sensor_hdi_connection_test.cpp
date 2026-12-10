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

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "i_sensor_hdi_connection.h"
#include "report_data_callback.h"
#include "sensor_agent_type.h"
#include "sensor_errors.h"
#include "sensor_hdi_connection.h"

#undef LOG_TAG
#define LOG_TAG "SensorHdiConnectionTest"

namespace OHOS {
namespace Sensors {
using namespace testing;
using namespace testing::ext;

namespace {
constexpr int32_t TEST_DEVICE_ID = 0;
constexpr int32_t TEST_SENSOR_ID = 1;
constexpr int32_t TEST_LOCATION = 1;
constexpr int32_t TEST_OTHER_DEVICE_ID = 3;
// Sensor id and location of the gyro reported by the other device, both
// distinct from the local defaults so the two sensors never collide.
constexpr int32_t TEST_OTHER_SENSOR_ID = 2;
constexpr int32_t TEST_OTHER_SENSOR_LOCATION = 0;
constexpr int32_t HDI_DISABLE_SENSOR_TIMEOUT = -23;
constexpr int32_t TEST_ERR_CODE = 145;
} // namespace

class MockHdiConnection : public ISensorHdiConnection {
public:
    MOCK_METHOD(int32_t, ConnectHdi, (), (override));
    MOCK_METHOD(int32_t, GetSensorList, (std::vector<Sensor> &), (override));
    MOCK_METHOD(int32_t, GetSensorListByDevice, (int32_t, std::vector<Sensor> &), (override));
    MOCK_METHOD(int32_t, EnableSensor, (const SensorDescription &), (override));
    MOCK_METHOD(int32_t, DisableSensor, (const SensorDescription &), (override));
    MOCK_METHOD(int32_t, SetBatch, (const SensorDescription &, int64_t, int64_t), (override));
    MOCK_METHOD(int32_t, SetMode, (const SensorDescription &, int32_t), (override));
    MOCK_METHOD(int32_t, RegisterDataReport, (ReportDataCb, sptr<ReportDataCallback>), (override));
    MOCK_METHOD(int32_t, DestroyHdiConnection, (), (override));
    MOCK_METHOD(int32_t, RegSensorPlugCallback, (DevicePlugCallback), (override));
    MOCK_METHOD(DevicePlugCallback, GetSensorPlugCb, (), (override));
    MOCK_METHOD(int32_t, ConnectSensorTransformHdi, (), (override));
    MOCK_METHOD(int32_t, TransformSensorData, (uint32_t, uint32_t, SensorData *), (override));
};

class SensorHdiConnectionTest : public testing::Test {
public:
    static void SetUpTestCase();
    static void TearDownTestCase();
    void SetUp();
    void TearDown();

protected:
    static SensorHdiConnection &Hdi();
    static void ResetHdiState();
    static Sensor MakeSensor(int32_t sensorType, int32_t deviceId = TEST_DEVICE_ID, int32_t sensorId = TEST_SENSOR_ID,
        int32_t location = TEST_LOCATION);
    // mock_ is adopted by the singleton in SetUp, compatibleMock_ stays owned by
    // compatibleOwn_ until a test adopts it explicitly.
    std::unique_ptr<NiceMock<MockHdiConnection>> mockOwn_;
    std::unique_ptr<NiceMock<MockHdiConnection>> compatibleOwn_;
    NiceMock<MockHdiConnection> *mock_ = nullptr;
    NiceMock<MockHdiConnection> *compatibleMock_ = nullptr;
    std::vector<Sensor> mockList_;

    void AdoptCompatibleConnection()
    {
        Hdi().iSensorCompatibleHdiConnection_ =
            std::unique_ptr<ISensorHdiConnection>(compatibleOwn_.release());
    }
};

SensorHdiConnection &SensorHdiConnectionTest::Hdi()
{
    return SensorHdiConnection::GetInstance();
}

void SensorHdiConnectionTest::ResetHdiState()
{
    auto &hdi = SensorHdiConnection::GetInstance();
    hdi.iSensorHdiConnection_ = nullptr;
    hdi.iSensorCompatibleHdiConnection_ = nullptr;
    hdi.sensorList_.clear();
    hdi.sensorSet_.clear();
    hdi.mockSet_.clear();
    hdi.hdiConnectionStatus_ = false;
}

void SensorHdiConnectionTest::SetUpTestCase() {}

void SensorHdiConnectionTest::TearDownTestCase()
{
    SensorHdiConnectionTest::ResetHdiState();
}

void SensorHdiConnectionTest::SetUp()
{
    ResetHdiState();
    mockOwn_ = std::make_unique<NiceMock<MockHdiConnection>>();
    compatibleOwn_ = std::make_unique<NiceMock<MockHdiConnection>>();
    mock_ = mockOwn_.get();
    compatibleMock_ = compatibleOwn_.get();
    // The mock connection is adopted by the singleton and freed in TearDown.
    Hdi().iSensorHdiConnection_ = std::unique_ptr<ISensorHdiConnection>(mockOwn_.release());
    mockList_.clear();
    mockList_.push_back(MakeSensor(SENSOR_TYPE_ID_ACCELEROMETER));
    mockList_.push_back(MakeSensor(SENSOR_TYPE_ID_GYROSCOPE, TEST_OTHER_DEVICE_ID, TEST_OTHER_SENSOR_ID,
        TEST_OTHER_SENSOR_LOCATION));
}

void SensorHdiConnectionTest::TearDown()
{
    // Adopted mocks are freed here, the remaining ones by the fixture members.
    ResetHdiState();
    mock_ = nullptr;
    compatibleMock_ = nullptr;
}

Sensor SensorHdiConnectionTest::MakeSensor(int32_t sensorType, int32_t deviceId, int32_t sensorId, int32_t location)
{
    Sensor sensor;
    sensor.SetSensorId(sensorId);
    sensor.SetSensorTypeId(sensorType);
    sensor.SetDeviceId(deviceId);
    sensor.SetLocation(location);
    sensor.SetSensorName("sensor_ut");
    return sensor;
}

namespace {
/**
 * @tc.name: ConnectHdiService_001
 * @tc.desc: Test ConnectHdiService when the inner connection returns an error.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, ConnectHdiService_001, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    EXPECT_CALL(*mock_, ConnectHdi()).WillOnce(Return(TEST_ERR_CODE));
    EXPECT_EQ(hdi.ConnectHdiService(), CONNECT_SENSOR_HDF_ERR);
}

/**
 * @tc.name: ConnectHdiService_002
 * @tc.desc: Test ConnectHdiService when GetSensorList of the inner connection fails.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, ConnectHdiService_002, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    EXPECT_CALL(*mock_, ConnectHdi()).WillOnce(Return(ERR_OK));
    EXPECT_CALL(*mock_, GetSensorList(_)).WillOnce(Return(TEST_ERR_CODE));
    EXPECT_EQ(hdi.ConnectHdiService(), GET_SENSOR_LIST_ERR);
}

/**
 * @tc.name: ConnectHdiService_003
 * @tc.desc: Test ConnectHdiService succeeds and fills the sensor set.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, ConnectHdiService_003, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    EXPECT_CALL(*mock_, ConnectHdi()).WillOnce(Return(ERR_OK));
    EXPECT_CALL(*mock_, GetSensorList(_)).WillOnce(DoAll(SetArgReferee<0>(mockList_), Return(ERR_OK)));
    EXPECT_EQ(hdi.ConnectHdiService(), ERR_OK);
    EXPECT_EQ(hdi.sensorSet_.size(), mockList_.size());
    EXPECT_NE(hdi.sensorSet_.find(SENSOR_TYPE_ID_ACCELEROMETER), hdi.sensorSet_.end());
    EXPECT_NE(hdi.sensorSet_.find(SENSOR_TYPE_ID_GYROSCOPE), hdi.sensorSet_.end());
}

#ifdef BUILD_VARIANT_ENG
/**
 * @tc.name: FindAllInSensorSet_001
 * @tc.desc: Test FindAllInSensorSet when all sensors exist in the sensor set.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, FindAllInSensorSet_001, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    hdi.iSensorHdiConnection_ = nullptr;
    hdi.sensorSet_.insert(SENSOR_TYPE_ID_ACCELEROMETER);
    hdi.sensorSet_.insert(SENSOR_TYPE_ID_GYROSCOPE);
    std::unordered_set<int32_t> sensors = { SENSOR_TYPE_ID_ACCELEROMETER, SENSOR_TYPE_ID_GYROSCOPE };
    EXPECT_TRUE(hdi.FindAllInSensorSet(sensors));
    EXPECT_TRUE(hdi.mockSet_.empty());
}

/**
 * @tc.name: FindAllInSensorSet_002
 * @tc.desc: Test FindAllInSensorSet when some sensors are missing from the sensor set.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, FindAllInSensorSet_002, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    hdi.iSensorHdiConnection_ = nullptr;
    hdi.sensorSet_.insert(SENSOR_TYPE_ID_ACCELEROMETER);
    std::unordered_set<int32_t> sensors = { SENSOR_TYPE_ID_ACCELEROMETER, SENSOR_TYPE_ID_COLOR };
    EXPECT_FALSE(hdi.FindAllInSensorSet(sensors));
    EXPECT_EQ(hdi.mockSet_.size(), 1UL);
    EXPECT_NE(hdi.mockSet_.find(SENSOR_TYPE_ID_COLOR), hdi.mockSet_.end());
}

/**
 * @tc.name: FindOneInMockSet_001
 * @tc.desc: Test FindOneInMockSet for both present and absent sensor types.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, FindOneInMockSet_001, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    hdi.iSensorHdiConnection_ = nullptr;
    hdi.mockSet_.insert(SENSOR_TYPE_ID_SAR);
    EXPECT_TRUE(hdi.FindOneInMockSet(SENSOR_TYPE_ID_SAR));
    EXPECT_FALSE(hdi.FindOneInMockSet(SENSOR_TYPE_ID_HALL));
}

/**
 * @tc.name: GenerateColorSensor_001
 * @tc.desc: Test GenerateColorSensor fills all fields of the mock color sensor.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, GenerateColorSensor_001, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    hdi.iSensorHdiConnection_ = nullptr;
    auto color = hdi.GenerateColorSensor();
    EXPECT_EQ(color.GetSensorTypeId(), SENSOR_TYPE_ID_COLOR);
    EXPECT_EQ(color.GetSensorName(), "sensor_color");
    EXPECT_EQ(color.GetVendorName(), "default_color");
    EXPECT_EQ(color.GetLocation(), 1);
    EXPECT_GT(color.GetMaxRange(), 0.0f);
    EXPECT_GT(color.GetResolution(), 0.0f);
    EXPECT_GT(color.GetPower(), 0.0f);
}

/**
 * @tc.name: GenerateSarSensor_001
 * @tc.desc: Test GenerateSarSensor fills all fields of the mock sar sensor.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, GenerateSarSensor_001, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    hdi.iSensorHdiConnection_ = nullptr;
    auto sar = hdi.GenerateSarSensor();
    EXPECT_EQ(sar.GetSensorTypeId(), SENSOR_TYPE_ID_SAR);
    EXPECT_EQ(sar.GetSensorName(), "sensor_sar");
    EXPECT_EQ(sar.GetVendorName(), "default_sar");
    EXPECT_EQ(sar.GetLocation(), 1);
}

/**
 * @tc.name: GenerateHeadPostureSensor_001
 * @tc.desc: Test GenerateHeadPostureSensor fills all fields of the mock head posture sensor.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, GenerateHeadPostureSensor_001, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    hdi.iSensorHdiConnection_ = nullptr;
    auto headPosture = hdi.GenerateHeadPostureSensor();
    EXPECT_EQ(headPosture.GetSensorTypeId(), SENSOR_TYPE_ID_HEADPOSTURE);
    EXPECT_EQ(headPosture.GetSensorName(), "sensor_headPosture");
    EXPECT_EQ(headPosture.GetVendorName(), "default_headPosture");
    EXPECT_EQ(headPosture.GetLocation(), 1);
}

/**
 * @tc.name: GenerateProximitySensor_001
 * @tc.desc: Test GenerateProximitySensor fills all fields of the mock proximity sensor.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, GenerateProximitySensor_001, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    hdi.iSensorHdiConnection_ = nullptr;
    auto proximity = hdi.GenerateProximitySensor();
    EXPECT_EQ(proximity.GetSensorTypeId(), SENSOR_TYPE_ID_PROXIMITY1);
    EXPECT_EQ(proximity.GetSensorName(), "sensor_proximity1");
    EXPECT_EQ(proximity.GetVendorName(), "default_proximity1");
    EXPECT_EQ(proximity.GetLocation(), 1);
}

/**
 * @tc.name: ConnectCompatibleHdi_001
 * @tc.desc: Test ConnectCompatibleHdi creates the compatible connection when it is null.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, ConnectCompatibleHdi_001, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    hdi.iSensorHdiConnection_ = nullptr;
    hdi.iSensorCompatibleHdiConnection_ = nullptr;
    // CompatibleConnection::ConnectHdi always returns ERR_OK.
    EXPECT_EQ(hdi.ConnectCompatibleHdi(), ERR_OK);
    EXPECT_NE(hdi.iSensorCompatibleHdiConnection_, nullptr);
}

/**
 * @tc.name: ConnectCompatibleHdi_002
 * @tc.desc: Test ConnectCompatibleHdi when the inner compatible connection fails.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, ConnectCompatibleHdi_002, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    hdi.iSensorHdiConnection_ = nullptr;
    EXPECT_CALL(*compatibleMock_, ConnectHdi()).WillOnce(Return(TEST_ERR_CODE));
    AdoptCompatibleConnection();
    EXPECT_EQ(hdi.ConnectCompatibleHdi(), CONNECT_SENSOR_HDF_ERR);
}

/**
 * @tc.name: ConnectCompatibleHdi_003
 * @tc.desc: Test ConnectCompatibleHdi succeeds with the mock compatible connection.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, ConnectCompatibleHdi_003, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    hdi.iSensorHdiConnection_ = nullptr;
    EXPECT_CALL(*compatibleMock_, ConnectHdi()).WillOnce(Return(ERR_OK));
    AdoptCompatibleConnection();
    EXPECT_EQ(hdi.ConnectCompatibleHdi(), ERR_OK);
}
#endif // BUILD_VARIANT_ENG

/**
 * @tc.name: GetSensorList_001
 * @tc.desc: Test GetSensorList when the inner connection is null.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, GetSensorList_001, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    hdi.iSensorHdiConnection_ = nullptr;
    std::vector<Sensor> sensorList;
    EXPECT_EQ(hdi.GetSensorList(sensorList), GET_SENSOR_LIST_ERR);
}

/**
 * @tc.name: GetSensorList_002
 * @tc.desc: Test GetSensorList caches the sensor list from the inner connection.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, GetSensorList_002, TestSize.Level1)
{
    EXPECT_CALL(*mock_, GetSensorList(_)).WillOnce(DoAll(SetArgReferee<0>(mockList_), Return(ERR_OK)));
    std::vector<Sensor> sensorList;
    EXPECT_EQ(SensorHdiConnection::GetInstance().GetSensorList(sensorList), ERR_OK);
    EXPECT_EQ(sensorList.size(), mockList_.size());
    // The cached sensorList_ is reused, GetSensorList of the inner connection is not called again.
    std::vector<Sensor> sensorListAgain;
    EXPECT_EQ(SensorHdiConnection::GetInstance().GetSensorList(sensorListAgain), ERR_OK);
    EXPECT_EQ(sensorListAgain.size(), mockList_.size());
}

/**
 * @tc.name: GetSensorList_003
 * @tc.desc: Test GetSensorList when GetSensorList of the inner connection fails.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, GetSensorList_003, TestSize.Level1)
{
    EXPECT_CALL(*mock_, GetSensorList(_)).WillOnce(Return(TEST_ERR_CODE));
    std::vector<Sensor> sensorList;
    EXPECT_EQ(SensorHdiConnection::GetInstance().GetSensorList(sensorList), ERR_OK);
    EXPECT_TRUE(sensorList.empty());
}

#ifdef BUILD_VARIANT_ENG
/**
 * @tc.name: GetSensorList_004
 * @tc.desc: Test GetSensorList appends mock sensors when hdi connection is available.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, GetSensorList_004, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    EXPECT_CALL(*mock_, GetSensorList(_)).WillOnce(DoAll(SetArgReferee<0>(mockList_), Return(ERR_OK)));
    hdi.hdiConnectionStatus_ = true;
    hdi.mockSet_ = { SENSOR_TYPE_ID_COLOR, SENSOR_TYPE_ID_SAR, SENSOR_TYPE_ID_HEADPOSTURE,
        SENSOR_TYPE_ID_PROXIMITY1, 31337 };
    std::vector<Sensor> sensorList;
    EXPECT_EQ(hdi.GetSensorList(sensorList), ERR_OK);
    // Four mock sensors are appended, the unknown type hits the default branch.
    EXPECT_EQ(sensorList.size(), mockList_.size() + 4UL);
    bool hasColor = false;
    bool hasSar = false;
    bool hasHeadPosture = false;
    bool hasProximity = false;
    for (const auto &sensor : sensorList) {
        if (sensor.GetSensorTypeId() == SENSOR_TYPE_ID_COLOR) {
            hasColor = true;
            EXPECT_EQ(sensor.GetSensorName(), "sensor_color");
        } else if (sensor.GetSensorTypeId() == SENSOR_TYPE_ID_SAR) {
            hasSar = true;
        } else if (sensor.GetSensorTypeId() == SENSOR_TYPE_ID_HEADPOSTURE) {
            hasHeadPosture = true;
        } else if (sensor.GetSensorTypeId() == SENSOR_TYPE_ID_PROXIMITY1) {
            hasProximity = true;
        }
    }
    EXPECT_TRUE(hasColor);
    EXPECT_TRUE(hasSar);
    EXPECT_TRUE(hasHeadPosture);
    EXPECT_TRUE(hasProximity);
}

/**
 * @tc.name: GetSensorList_005
 * @tc.desc: Test GetSensorList returns early when compatible connection is in use.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, GetSensorList_005, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    EXPECT_CALL(*mock_, GetSensorList(_)).WillOnce(DoAll(SetArgReferee<0>(mockList_), Return(ERR_OK)));
    hdi.hdiConnectionStatus_ = false;
    hdi.mockSet_.insert(SENSOR_TYPE_ID_COLOR);
    std::vector<Sensor> sensorList;
    EXPECT_EQ(hdi.GetSensorList(sensorList), ERR_OK);
    // No mock sensor appended.
    EXPECT_EQ(sensorList.size(), mockList_.size());
}
#endif // BUILD_VARIANT_ENG

/**
 * @tc.name: EnableSensor_001
 * @tc.desc: Test EnableSensor when the inner connection is null.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, EnableSensor_001, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    hdi.iSensorHdiConnection_ = nullptr;
    SensorDescription desc = {};
    desc.deviceId = TEST_DEVICE_ID;
    desc.sensorType = SENSOR_TYPE_ID_ACCELEROMETER;
    desc.sensorId = TEST_SENSOR_ID;
    EXPECT_EQ(hdi.EnableSensor(desc), ENABLE_SENSOR_ERR);
}

/**
 * @tc.name: EnableSensor_002
 * @tc.desc: Test EnableSensor succeeds and fails through the inner connection.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, EnableSensor_002, TestSize.Level1)
{
    SensorDescription desc = {};
    desc.deviceId = TEST_DEVICE_ID;
    desc.sensorType = SENSOR_TYPE_ID_ACCELEROMETER;
    desc.sensorId = TEST_SENSOR_ID;
    EXPECT_CALL(*mock_, EnableSensor(_)).Times(2)
        .WillOnce(Return(ERR_OK))
        .WillOnce(Return(TEST_ERR_CODE));
    auto &hdi = SensorHdiConnection::GetInstance();
    EXPECT_EQ(hdi.EnableSensor(desc), ERR_OK);
    EXPECT_EQ(hdi.EnableSensor(desc), ENABLE_SENSOR_ERR);
}

#ifdef BUILD_VARIANT_ENG
/**
 * @tc.name: EnableSensor_003
 * @tc.desc: Test EnableSensor routes to the compatible connection for mock sensors.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, EnableSensor_003, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    SensorDescription desc = {};
    desc.deviceId = TEST_DEVICE_ID;
    desc.sensorType = SENSOR_TYPE_ID_COLOR;
    desc.sensorId = TEST_SENSOR_ID;
    hdi.mockSet_.insert(SENSOR_TYPE_ID_COLOR);
    // Compatible connection is null.
    hdi.iSensorCompatibleHdiConnection_ = nullptr;
    EXPECT_EQ(hdi.EnableSensor(desc), ENABLE_SENSOR_ERR);
    // Compatible connection succeeds and fails.
    EXPECT_CALL(*compatibleMock_, EnableSensor(_)).Times(2)
        .WillOnce(Return(ERR_OK))
        .WillOnce(Return(TEST_ERR_CODE));
    AdoptCompatibleConnection();
    EXPECT_EQ(hdi.EnableSensor(desc), ERR_OK);
    EXPECT_EQ(hdi.EnableSensor(desc), ENABLE_SENSOR_ERR);
}
#endif // BUILD_VARIANT_ENG

/**
 * @tc.name: DisableSensor_001
 * @tc.desc: Test DisableSensor when the inner connection is null.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, DisableSensor_001, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    hdi.iSensorHdiConnection_ = nullptr;
    SensorDescription desc = {};
    desc.deviceId = TEST_DEVICE_ID;
    desc.sensorType = SENSOR_TYPE_ID_ACCELEROMETER;
    desc.sensorId = TEST_SENSOR_ID;
    EXPECT_EQ(hdi.DisableSensor(desc), DISABLE_SENSOR_ERR);
}

/**
 * @tc.name: DisableSensor_002
 * @tc.desc: Test DisableSensor success, failure and timeout branches.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, DisableSensor_002, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    SensorDescription desc = {};
    desc.deviceId = TEST_DEVICE_ID;
    desc.sensorType = SENSOR_TYPE_ID_ACCELEROMETER;
    desc.sensorId = TEST_SENSOR_ID;
    EXPECT_CALL(*mock_, DisableSensor(_)).Times(3)
        .WillOnce(Return(ERR_OK))
        .WillOnce(Return(TEST_ERR_CODE))
        .WillOnce(Return(HDI_DISABLE_SENSOR_TIMEOUT));
    EXPECT_EQ(hdi.DisableSensor(desc), ERR_OK);
    EXPECT_EQ(hdi.DisableSensor(desc), DISABLE_SENSOR_ERR);
    // The hdi disable timeout is tolerated.
    EXPECT_EQ(hdi.DisableSensor(desc), ERR_OK);
}

#ifdef BUILD_VARIANT_ENG
/**
 * @tc.name: DisableSensor_003
 * @tc.desc: Test DisableSensor routes to the compatible connection for mock sensors.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, DisableSensor_003, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    SensorDescription desc = {};
    desc.deviceId = TEST_DEVICE_ID;
    desc.sensorType = SENSOR_TYPE_ID_SAR;
    desc.sensorId = TEST_SENSOR_ID;
    hdi.mockSet_.insert(SENSOR_TYPE_ID_SAR);
    // Compatible connection is null.
    hdi.iSensorCompatibleHdiConnection_ = nullptr;
    EXPECT_EQ(hdi.DisableSensor(desc), DISABLE_SENSOR_ERR);
    // Compatible connection succeeds and fails.
    EXPECT_CALL(*compatibleMock_, DisableSensor(_)).Times(2)
        .WillOnce(Return(ERR_OK))
        .WillOnce(Return(TEST_ERR_CODE));
    AdoptCompatibleConnection();
    EXPECT_EQ(hdi.DisableSensor(desc), ERR_OK);
    EXPECT_EQ(hdi.DisableSensor(desc), DISABLE_SENSOR_ERR);
}
#endif // BUILD_VARIANT_ENG

/**
 * @tc.name: SetBatch_001
 * @tc.desc: Test SetBatch when the inner connection is null.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, SetBatch_001, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    hdi.iSensorHdiConnection_ = nullptr;
    SensorDescription desc = {};
    desc.deviceId = TEST_DEVICE_ID;
    desc.sensorType = SENSOR_TYPE_ID_ACCELEROMETER;
    desc.sensorId = TEST_SENSOR_ID;
    EXPECT_EQ(hdi.SetBatch(desc, 1, 1), SET_SENSOR_CONFIG_ERR);
}

/**
 * @tc.name: SetBatch_002
 * @tc.desc: Test SetBatch success and failure through the inner connection.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, SetBatch_002, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    SensorDescription desc = {};
    desc.deviceId = TEST_DEVICE_ID;
    desc.sensorType = SENSOR_TYPE_ID_ACCELEROMETER;
    desc.sensorId = TEST_SENSOR_ID;
    EXPECT_CALL(*mock_, SetBatch(_, _, _)).Times(2)
        .WillOnce(Return(ERR_OK))
        .WillOnce(Return(TEST_ERR_CODE));
    EXPECT_EQ(hdi.SetBatch(desc, 1, 2), ERR_OK);
    EXPECT_EQ(hdi.SetBatch(desc, 1, 2), SET_SENSOR_CONFIG_ERR);
}

#ifdef BUILD_VARIANT_ENG
/**
 * @tc.name: SetBatch_003
 * @tc.desc: Test SetBatch routes to the compatible connection for mock sensors.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, SetBatch_003, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    SensorDescription desc = {};
    desc.deviceId = TEST_DEVICE_ID;
    desc.sensorType = SENSOR_TYPE_ID_HEADPOSTURE;
    desc.sensorId = TEST_SENSOR_ID;
    hdi.mockSet_.insert(SENSOR_TYPE_ID_HEADPOSTURE);
    // Compatible connection is null.
    hdi.iSensorCompatibleHdiConnection_ = nullptr;
    EXPECT_EQ(hdi.SetBatch(desc, 1, 2), SET_SENSOR_CONFIG_ERR);
    // Compatible connection succeeds and fails.
    EXPECT_CALL(*compatibleMock_, SetBatch(_, _, _)).Times(2)
        .WillOnce(Return(ERR_OK))
        .WillOnce(Return(TEST_ERR_CODE));
    AdoptCompatibleConnection();
    EXPECT_EQ(hdi.SetBatch(desc, 1, 2), ERR_OK);
    EXPECT_EQ(hdi.SetBatch(desc, 1, 2), SET_SENSOR_CONFIG_ERR);
}
#endif // BUILD_VARIANT_ENG

/**
 * @tc.name: SetMode_001
 * @tc.desc: Test SetMode when the inner connection is null.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, SetMode_001, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    hdi.iSensorHdiConnection_ = nullptr;
    SensorDescription desc = {};
    desc.deviceId = TEST_DEVICE_ID;
    desc.sensorType = SENSOR_TYPE_ID_ACCELEROMETER;
    desc.sensorId = TEST_SENSOR_ID;
    EXPECT_EQ(hdi.SetMode(desc, 1), SET_SENSOR_MODE_ERR);
}

/**
 * @tc.name: SetMode_002
 * @tc.desc: Test SetMode success and failure through the inner connection.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, SetMode_002, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    SensorDescription desc = {};
    desc.deviceId = TEST_DEVICE_ID;
    desc.sensorType = SENSOR_TYPE_ID_ACCELEROMETER;
    desc.sensorId = TEST_SENSOR_ID;
    EXPECT_CALL(*mock_, SetMode(_, _)).Times(2)
        .WillOnce(Return(ERR_OK))
        .WillOnce(Return(TEST_ERR_CODE));
    EXPECT_EQ(hdi.SetMode(desc, 1), ERR_OK);
    EXPECT_EQ(hdi.SetMode(desc, 1), SET_SENSOR_MODE_ERR);
}

#ifdef BUILD_VARIANT_ENG
/**
 * @tc.name: SetMode_003
 * @tc.desc: Test SetMode routes to the compatible connection for mock sensors.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, SetMode_003, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    SensorDescription desc = {};
    desc.deviceId = TEST_DEVICE_ID;
    desc.sensorType = SENSOR_TYPE_ID_PROXIMITY1;
    desc.sensorId = TEST_SENSOR_ID;
    hdi.mockSet_.insert(SENSOR_TYPE_ID_PROXIMITY1);
    // Compatible connection is null.
    hdi.iSensorCompatibleHdiConnection_ = nullptr;
    EXPECT_EQ(hdi.SetMode(desc, 1), SET_SENSOR_MODE_ERR);
    // Compatible connection succeeds and fails.
    EXPECT_CALL(*compatibleMock_, SetMode(_, _)).Times(2)
        .WillOnce(Return(ERR_OK))
        .WillOnce(Return(TEST_ERR_CODE));
    AdoptCompatibleConnection();
    EXPECT_EQ(hdi.SetMode(desc, 1), ERR_OK);
    EXPECT_EQ(hdi.SetMode(desc, 1), SET_SENSOR_MODE_ERR);
}
#endif // BUILD_VARIANT_ENG

/**
 * @tc.name: RegisterDataReport_001
 * @tc.desc: Test RegisterDataReport when the inner connection is null.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, RegisterDataReport_001, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    hdi.iSensorHdiConnection_ = nullptr;
    auto callback = sptr<ReportDataCallback>(new ReportDataCallback());
    EXPECT_EQ(hdi.RegisterDataReport(&ReportDataCallback::ReportEventCallback, callback), REGIST_CALLBACK_ERR);
}

/**
 * @tc.name: RegisterDataReport_002
 * @tc.desc: Test RegisterDataReport success and failure through the inner connection.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, RegisterDataReport_002, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    auto callback = sptr<ReportDataCallback>(new ReportDataCallback());
    EXPECT_CALL(*mock_, RegisterDataReport(_, _)).Times(2)
        .WillOnce(Return(ERR_OK))
        .WillOnce(Return(TEST_ERR_CODE));
    EXPECT_EQ(hdi.RegisterDataReport(&ReportDataCallback::ReportEventCallback, callback), ERR_OK);
    EXPECT_EQ(hdi.RegisterDataReport(&ReportDataCallback::ReportEventCallback, callback), REGIST_CALLBACK_ERR);
}

#ifdef BUILD_VARIANT_ENG
/**
 * @tc.name: RegisterDataReport_003
 * @tc.desc: Test RegisterDataReport with the compatible connection.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, RegisterDataReport_003, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    auto callback = sptr<ReportDataCallback>(new ReportDataCallback());
    EXPECT_CALL(*mock_, RegisterDataReport(_, _)).Times(3).WillRepeatedly(Return(ERR_OK));
    // Compatible connection is null, the result of the normal connection is returned.
    hdi.iSensorCompatibleHdiConnection_ = nullptr;
    EXPECT_EQ(hdi.RegisterDataReport(&ReportDataCallback::ReportEventCallback, callback), ERR_OK);
    // Compatible connection succeeds and fails.
    EXPECT_CALL(*compatibleMock_, RegisterDataReport(_, _)).Times(2)
        .WillOnce(Return(ERR_OK))
        .WillOnce(Return(TEST_ERR_CODE));
    AdoptCompatibleConnection();
    EXPECT_EQ(hdi.RegisterDataReport(&ReportDataCallback::ReportEventCallback, callback), ERR_OK);
    EXPECT_EQ(hdi.RegisterDataReport(&ReportDataCallback::ReportEventCallback, callback), REGIST_CALLBACK_ERR);
}
#endif // BUILD_VARIANT_ENG

/**
 * @tc.name: DestroyHdiConnection_001
 * @tc.desc: Test DestroyHdiConnection when the inner connection is null.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, DestroyHdiConnection_001, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    hdi.iSensorHdiConnection_ = nullptr;
    EXPECT_EQ(hdi.DestroyHdiConnection(), DEVICE_ERR);
}

/**
 * @tc.name: DestroyHdiConnection_002
 * @tc.desc: Test DestroyHdiConnection success and failure through the inner connection.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, DestroyHdiConnection_002, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    EXPECT_CALL(*mock_, DestroyHdiConnection()).Times(2)
        .WillOnce(Return(ERR_OK))
        .WillOnce(Return(TEST_ERR_CODE));
    EXPECT_EQ(hdi.DestroyHdiConnection(), ERR_OK);
    EXPECT_EQ(hdi.DestroyHdiConnection(), DEVICE_ERR);
}

#ifdef BUILD_VARIANT_ENG
/**
 * @tc.name: DestroyHdiConnection_003
 * @tc.desc: Test DestroyHdiConnection with the compatible connection.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, DestroyHdiConnection_003, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    EXPECT_CALL(*mock_, DestroyHdiConnection()).Times(3).WillRepeatedly(Return(ERR_OK));
    // Compatible connection is null.
    hdi.iSensorCompatibleHdiConnection_ = nullptr;
    EXPECT_EQ(hdi.DestroyHdiConnection(), ERR_OK);
    // Compatible connection succeeds and fails.
    EXPECT_CALL(*compatibleMock_, DestroyHdiConnection()).Times(2)
        .WillOnce(Return(ERR_OK))
        .WillOnce(Return(TEST_ERR_CODE));
    AdoptCompatibleConnection();
    EXPECT_EQ(hdi.DestroyHdiConnection(), ERR_OK);
    EXPECT_EQ(hdi.DestroyHdiConnection(), DEVICE_ERR);
}
#endif // BUILD_VARIANT_ENG

/**
 * @tc.name: UpdateSensorList_001
 * @tc.desc: Test UpdateSensorList adds only sensors which are not in the list.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, UpdateSensorList_001, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    hdi.iSensorHdiConnection_ = nullptr;
    hdi.sensorList_.clear();
    std::vector<Sensor> newSensors;
    newSensors.push_back(MakeSensor(SENSOR_TYPE_ID_ACCELEROMETER));
    hdi.UpdateSensorList(newSensors);
    EXPECT_EQ(hdi.sensorList_.size(), 1UL);
    // The same sensor is not added again.
    hdi.UpdateSensorList(newSensors);
    EXPECT_EQ(hdi.sensorList_.size(), 1UL);
    // A different sensor is added.
    newSensors.push_back(MakeSensor(SENSOR_TYPE_ID_GYROSCOPE, TEST_OTHER_DEVICE_ID, 2, 0));
    hdi.UpdateSensorList(newSensors);
    EXPECT_EQ(hdi.sensorList_.size(), 2UL);
}

/**
 * @tc.name: GetSensorListByDevice_001
 * @tc.desc: Test GetSensorListByDevice when the inner connection is null.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, GetSensorListByDevice_001, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    hdi.iSensorHdiConnection_ = nullptr;
    std::vector<Sensor> sensorList;
    EXPECT_EQ(hdi.GetSensorListByDevice(TEST_DEVICE_ID, sensorList), GET_SENSOR_LIST_ERR);
}

/**
 * @tc.name: GetSensorListByDevice_002
 * @tc.desc: Test GetSensorListByDevice when the result of the inner connection is empty.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, GetSensorListByDevice_002, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    EXPECT_CALL(*mock_, GetSensorListByDevice(_, _)).WillOnce(Return(TEST_ERR_CODE));
    std::vector<Sensor> sensorList;
    EXPECT_EQ(hdi.GetSensorListByDevice(TEST_DEVICE_ID, sensorList), ERR_OK);
    EXPECT_TRUE(sensorList.empty());
}

/**
 * @tc.name: GetSensorListByDevice_003
 * @tc.desc: Test GetSensorListByDevice updates the cached sensor list.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, GetSensorListByDevice_003, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    std::vector<Sensor> deviceSensors;
    deviceSensors.push_back(MakeSensor(SENSOR_TYPE_ID_ACCELEROMETER));
    EXPECT_CALL(*mock_, GetSensorListByDevice(_, _))
        .WillOnce(DoAll(SetArgReferee<1>(deviceSensors), Return(ERR_OK)));
    std::vector<Sensor> sensorList;
    EXPECT_EQ(hdi.GetSensorListByDevice(TEST_DEVICE_ID, sensorList), ERR_OK);
    EXPECT_EQ(sensorList.size(), 1UL);
    EXPECT_EQ(hdi.sensorList_.size(), 1UL);
}

#ifdef BUILD_VARIANT_ENG
/**
 * @tc.name: GetSensorListByDevice_004
 * @tc.desc: Test GetSensorListByDevice appends mock sensors for the local device.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, GetSensorListByDevice_004, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    std::vector<Sensor> deviceSensors;
    deviceSensors.push_back(MakeSensor(SENSOR_TYPE_ID_ACCELEROMETER, TEST_DEVICE_ID, TEST_SENSOR_ID, 1));
    EXPECT_CALL(*mock_, GetSensorListByDevice(_, _))
        .WillOnce(DoAll(SetArgReferee<1>(deviceSensors), Return(ERR_OK)));
    hdi.hdiConnectionStatus_ = true;
    hdi.mockSet_ = { SENSOR_TYPE_ID_COLOR, SENSOR_TYPE_ID_SAR, SENSOR_TYPE_ID_HEADPOSTURE,
        SENSOR_TYPE_ID_PROXIMITY1, 31337 };
    std::vector<Sensor> sensorList;
    EXPECT_EQ(hdi.GetSensorListByDevice(TEST_DEVICE_ID, sensorList), ERR_OK);
    EXPECT_EQ(sensorList.size(), deviceSensors.size() + 4UL);
}

/**
 * @tc.name: GetSensorListByDevice_005
 * @tc.desc: Test GetSensorListByDevice returns early for the local device when the
 *          compatible connection is in use.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, GetSensorListByDevice_005, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    std::vector<Sensor> deviceSensors;
    deviceSensors.push_back(MakeSensor(SENSOR_TYPE_ID_ACCELEROMETER, TEST_DEVICE_ID, TEST_SENSOR_ID, 1));
    EXPECT_CALL(*mock_, GetSensorListByDevice(_, _))
        .WillOnce(DoAll(SetArgReferee<1>(deviceSensors), Return(ERR_OK)));
    hdi.hdiConnectionStatus_ = false;
    hdi.mockSet_.insert(SENSOR_TYPE_ID_COLOR);
    std::vector<Sensor> sensorList;
    EXPECT_EQ(hdi.GetSensorListByDevice(TEST_DEVICE_ID, sensorList), ERR_OK);
    EXPECT_EQ(sensorList.size(), deviceSensors.size());
}

/**
 * @tc.name: GetSensorListByDevice_006
 * @tc.desc: Test GetSensorListByDevice skips mock sensors for a non local device.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, GetSensorListByDevice_006, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    std::vector<Sensor> deviceSensors;
    deviceSensors.push_back(MakeSensor(SENSOR_TYPE_ID_ACCELEROMETER, TEST_OTHER_DEVICE_ID, TEST_SENSOR_ID, 2));
    EXPECT_CALL(*mock_, GetSensorListByDevice(_, _))
        .WillOnce(DoAll(SetArgReferee<1>(deviceSensors), Return(ERR_OK)));
    hdi.hdiConnectionStatus_ = true;
    hdi.mockSet_.insert(SENSOR_TYPE_ID_COLOR);
    std::vector<Sensor> sensorList;
    EXPECT_EQ(hdi.GetSensorListByDevice(TEST_OTHER_DEVICE_ID, sensorList), ERR_OK);
    EXPECT_EQ(sensorList.size(), deviceSensors.size());
}
#endif // BUILD_VARIANT_ENG

/**
 * @tc.name: RegSensorPlugCallback_001
 * @tc.desc: Test RegSensorPlugCallback when the inner connection is null.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, RegSensorPlugCallback_001, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    hdi.iSensorHdiConnection_ = nullptr;
    DevicePlugCallback cb = [](const SensorPlugInfo &info) {};
    EXPECT_EQ(hdi.RegSensorPlugCallback(cb), REGIST_CALLBACK_ERR);
}

/**
 * @tc.name: RegSensorPlugCallback_002
 * @tc.desc: Test RegSensorPlugCallback success and failure through the inner connection.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, RegSensorPlugCallback_002, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    DevicePlugCallback cb = [](const SensorPlugInfo &info) {};
    EXPECT_CALL(*mock_, RegSensorPlugCallback(_)).Times(2)
        .WillOnce(Return(ERR_OK))
        .WillOnce(Return(TEST_ERR_CODE));
    EXPECT_EQ(hdi.RegSensorPlugCallback(cb), ERR_OK);
    EXPECT_EQ(hdi.RegSensorPlugCallback(cb), REGIST_CALLBACK_ERR);
}

#ifdef BUILD_VARIANT_ENG
/**
 * @tc.name: RegSensorPlugCallback_003
 * @tc.desc: Test RegSensorPlugCallback with the compatible connection.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, RegSensorPlugCallback_003, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    DevicePlugCallback cb = [](const SensorPlugInfo &info) {};
    EXPECT_CALL(*mock_, RegSensorPlugCallback(_)).Times(3).WillRepeatedly(Return(ERR_OK));
    // Compatible connection is null.
    hdi.iSensorCompatibleHdiConnection_ = nullptr;
    EXPECT_EQ(hdi.RegSensorPlugCallback(cb), ERR_OK);
    // Compatible connection succeeds and fails.
    EXPECT_CALL(*compatibleMock_, RegSensorPlugCallback(_)).Times(2)
        .WillOnce(Return(ERR_OK))
        .WillOnce(Return(TEST_ERR_CODE));
    AdoptCompatibleConnection();
    EXPECT_EQ(hdi.RegSensorPlugCallback(cb), ERR_OK);
    EXPECT_EQ(hdi.RegSensorPlugCallback(cb), REGIST_CALLBACK_ERR);
}
#endif // BUILD_VARIANT_ENG

/**
 * @tc.name: GetSensorPlugCb_001
 * @tc.desc: Test GetSensorPlugCb returns null.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, GetSensorPlugCb_001, TestSize.Level1)
{
    EXPECT_EQ(SensorHdiConnection::GetInstance().GetSensorPlugCb(), nullptr);
}

/**
 * @tc.name: PlugEraseSensorData_001
 * @tc.desc: Test PlugEraseSensorData fails when the sensor list is empty.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, PlugEraseSensorData_001, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    hdi.iSensorHdiConnection_ = nullptr;
    SensorPlugInfo info = {};
    info.deviceSensorInfo.deviceId = TEST_DEVICE_ID;
    info.deviceSensorInfo.sensorType = SENSOR_TYPE_ID_ACCELEROMETER;
    info.deviceSensorInfo.sensorId = TEST_SENSOR_ID;
    EXPECT_FALSE(hdi.PlugEraseSensorData(info));
}

/**
 * @tc.name: PlugEraseSensorData_002
 * @tc.desc: Test PlugEraseSensorData erases a matched sensor.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, PlugEraseSensorData_002, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    hdi.iSensorHdiConnection_ = nullptr;
    hdi.sensorList_.push_back(MakeSensor(SENSOR_TYPE_ID_ACCELEROMETER));
    SensorPlugInfo info = {};
    info.deviceSensorInfo.deviceId = TEST_DEVICE_ID;
    info.deviceSensorInfo.sensorType = SENSOR_TYPE_ID_ACCELEROMETER;
    info.deviceSensorInfo.sensorId = TEST_SENSOR_ID;
    EXPECT_TRUE(hdi.PlugEraseSensorData(info));
    EXPECT_TRUE(hdi.sensorList_.empty());
}

/**
 * @tc.name: PlugEraseSensorData_003
 * @tc.desc: Test PlugEraseSensorData tolerates a sensor which is not in the list.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, PlugEraseSensorData_003, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    hdi.iSensorHdiConnection_ = nullptr;
    hdi.sensorList_.push_back(MakeSensor(SENSOR_TYPE_ID_ACCELEROMETER));
    SensorPlugInfo info = {};
    info.deviceSensorInfo.deviceId = TEST_DEVICE_ID;
    info.deviceSensorInfo.sensorType = SENSOR_TYPE_ID_GYROSCOPE;
    info.deviceSensorInfo.sensorId = TEST_SENSOR_ID;
    EXPECT_TRUE(hdi.PlugEraseSensorData(info));
    EXPECT_EQ(hdi.sensorList_.size(), 1UL);
}

/**
 * @tc.name: ConnectSensorTransformHdi_001
 * @tc.desc: Test ConnectSensorTransformHdi when the inner connection is null.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, ConnectSensorTransformHdi_001, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    hdi.iSensorHdiConnection_ = nullptr;
    EXPECT_EQ(hdi.ConnectSensorTransformHdi(), CONNECT_TRANSFORM_ERR);
}

/**
 * @tc.name: ConnectSensorTransformHdi_002
 * @tc.desc: Test ConnectSensorTransformHdi success and failure through the inner connection.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, ConnectSensorTransformHdi_002, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    EXPECT_CALL(*mock_, ConnectSensorTransformHdi()).Times(2)
        .WillOnce(Return(ERR_OK))
        .WillOnce(Return(TEST_ERR_CODE));
    EXPECT_EQ(hdi.ConnectSensorTransformHdi(), ERR_OK);
    EXPECT_EQ(hdi.ConnectSensorTransformHdi(), CONNECT_TRANSFORM_ERR);
}

/**
 * @tc.name: TransformSensorData_001
 * @tc.desc: Test TransformSensorData when the inner connection is null.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, TransformSensorData_001, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    hdi.iSensorHdiConnection_ = nullptr;
    SensorData sensorData = {};
    EXPECT_EQ(hdi.TransformSensorData(0, 1, &sensorData), CONNECT_TRANSFORM_ERR);
}

/**
 * @tc.name: TransformSensorData_002
 * @tc.desc: Test TransformSensorData with a null sensor data pointer.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, TransformSensorData_002, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    EXPECT_EQ(hdi.TransformSensorData(0, 1, nullptr), ERROR);
}

/**
 * @tc.name: TransformSensorData_003
 * @tc.desc: Test TransformSensorData skips the transform for policies which need no conversion.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, TransformSensorData_003, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    EXPECT_CALL(*mock_, TransformSensorData(_, _, _)).Times(0);
    SensorData sensorData = {};
    EXPECT_EQ(hdi.TransformSensorData(0, 0, &sensorData), ERR_OK);
    EXPECT_EQ(hdi.TransformSensorData(0, 4, &sensorData), ERR_OK);
}

/**
 * @tc.name: TransformSensorData_004
 * @tc.desc: Test TransformSensorData success and failure through the inner connection.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, TransformSensorData_004, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    EXPECT_CALL(*mock_, TransformSensorData(_, _, _)).Times(3)
        .WillOnce(Return(ERR_OK))
        .WillOnce(Return(TEST_ERR_CODE))
        .WillOnce(Return(ERR_OK));
    SensorData sensorData = {};
    EXPECT_EQ(hdi.TransformSensorData(0, 1, &sensorData), ERR_OK);
    EXPECT_EQ(hdi.TransformSensorData(0, 2, &sensorData), CONNECT_TRANSFORM_ERR);
    EXPECT_EQ(hdi.TransformSensorData(0, 3, &sensorData), ERR_OK);
}

/**
 * @tc.name: ConnectHdi_001
 * @tc.desc: Test ConnectHdi connects the real hdi service on the device.
 * @tc.type: FUNC
 */
HWTEST_F(SensorHdiConnectionTest, ConnectHdi_001, TestSize.Level1)
{
    auto &hdi = SensorHdiConnection::GetInstance();
    int32_t ret = hdi.ConnectHdi();
    EXPECT_EQ(ret, ERR_OK);
    EXPECT_NE(hdi.iSensorHdiConnection_, nullptr);
}
} // namespace
} // namespace Sensors
} // namespace OHOS
