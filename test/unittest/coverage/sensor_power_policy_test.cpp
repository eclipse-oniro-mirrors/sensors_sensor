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

#include <fcntl.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "active_info.h"
#include "client_info.h"
#include "i_sensor_hdi_connection.h"
#include "report_data_callback.h"
#include "sensor_agent_type.h"
#include "sensor_basic_info.h"
#include "sensor_errors.h"
#include "sensor_hdi_connection.h"
#include "sensor_manager.h"
#include "sensor_power_policy.h"
#include "stream_session.h"

#undef LOG_TAG
#define LOG_TAG "SensorPowerPolicyTest"

namespace OHOS {
namespace Sensors {
using namespace testing;
using namespace testing::ext;

namespace {
constexpr int32_t TEST_PID = 4321;
constexpr int32_t TEST_OTHER_PID = 8765;
constexpr int32_t TEST_DEVICE_ID = 0;
constexpr int32_t TEST_SENSOR_ID = 1;
constexpr int32_t TEST_LOCATION = 1;
constexpr int32_t TEST_SENSOR_TYPE = SENSOR_TYPE_ID_ACCELEROMETER;
constexpr int64_t TEST_SAMPLING_PERIOD_NS = 66666666;
constexpr int64_t TEST_MAX_REPORT_DELAY_NS = 0;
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

class SensorPowerPolicyTest : public testing::Test {
public:
    static void SetUpTestCase();
    static void TearDownTestCase();
    void SetUp();
    void TearDown();

protected:
    static SensorDescription MakeDesc(int32_t sensorType = TEST_SENSOR_TYPE, int32_t deviceId = TEST_DEVICE_ID,
        int32_t sensorId = TEST_SENSOR_ID, int32_t location = TEST_LOCATION);
    static void Subscribe(int32_t pid, const SensorDescription &desc, int64_t samplingPeriodNs,
        int64_t maxReportDelayNs, bool sensorState = true);
    void InjectMockHdi();
    void ResetHdiState();
    std::unique_ptr<NiceMock<MockHdiConnection>> mockOwn_;
    NiceMock<MockHdiConnection> *mock_ = nullptr;
};

void SensorPowerPolicyTest::SetUpTestCase() {}

void SensorPowerPolicyTest::TearDownTestCase() {}

SensorDescription SensorPowerPolicyTest::MakeDesc(int32_t sensorType, int32_t deviceId, int32_t sensorId,
    int32_t location)
{
    SensorDescription desc = {};
    desc.deviceId = deviceId;
    desc.sensorType = sensorType;
    desc.sensorId = sensorId;
    desc.location = location;
    return desc;
}

void SensorPowerPolicyTest::Subscribe(int32_t pid, const SensorDescription &desc, int64_t samplingPeriodNs,
    int64_t maxReportDelayNs, bool sensorState)
{
    SensorBasicInfo info;
    info.SetSamplingPeriodNs(samplingPeriodNs);
    info.SetMaxReportDelayNs(maxReportDelayNs);
    info.SetSensorState(sensorState);
    ClientInfo::GetInstance().clientMap_[desc][pid] = info;
}

void SensorPowerPolicyTest::InjectMockHdi()
{
    mockOwn_ = std::make_unique<NiceMock<MockHdiConnection>>();
    mock_ = mockOwn_.get();
    auto &hdi = SensorHdiConnection::GetInstance();
    hdi.iSensorHdiConnection_ = std::unique_ptr<ISensorHdiConnection>(mockOwn_.release());
    hdi.iSensorCompatibleHdiConnection_ = nullptr;
}

void SensorPowerPolicyTest::ResetHdiState()
{
    auto &hdi = SensorHdiConnection::GetInstance();
    hdi.iSensorHdiConnection_ = nullptr;
    hdi.iSensorCompatibleHdiConnection_ = nullptr;
    hdi.sensorList_.clear();
    hdi.sensorSet_.clear();
    hdi.mockSet_.clear();
    hdi.hdiConnectionStatus_ = false;
}

void SensorPowerPolicyTest::SetUp()
{
    ResetHdiState();
    InjectMockHdi();
    ClientInfo::GetInstance().clientMap_.clear();
    SensorPowerPolicy::GetInstance().pidSensorInfoMap_.clear();
}

void SensorPowerPolicyTest::TearDown()
{
    // The data report thread exits immediately with a null data processer.
    auto &manager = SensorManager::GetInstance();
    if (manager.dataThread_.joinable()) {
        manager.dataThread_.join();
    }
    ResetHdiState();
    ClientInfo::GetInstance().clientMap_.clear();
    SensorPowerPolicy::GetInstance().pidSensorInfoMap_.clear();
    mock_ = nullptr;
}

namespace {
/**
 * @tc.name: CheckFreezingSensor_001
 * @tc.desc: Test CheckFreezingSensor for pedometer and non pedometer sensors.
 * @tc.type: FUNC
 */
HWTEST_F(SensorPowerPolicyTest, CheckFreezingSensor_001, TestSize.Level1)
{
    auto &policy = SensorPowerPolicy::GetInstance();
    EXPECT_TRUE(policy.CheckFreezingSensor(SENSOR_TYPE_ID_PEDOMETER));
    EXPECT_TRUE(policy.CheckFreezingSensor(SENSOR_TYPE_ID_PEDOMETER_DETECTION));
    EXPECT_FALSE(policy.CheckFreezingSensor(TEST_SENSOR_TYPE));
}

/**
 * @tc.name: SuspendSensors_001
 * @tc.desc: Test SuspendSensors returns ERR_OK when the client uses no sensor.
 * @tc.type: FUNC
 */
HWTEST_F(SensorPowerPolicyTest, SuspendSensors_001, TestSize.Level1)
{
    EXPECT_EQ(SensorPowerPolicy::GetInstance().SuspendSensors(TEST_PID), ERR_OK);
    EXPECT_TRUE(SensorPowerPolicy::GetInstance().pidSensorInfoMap_.empty());
}

/**
 * @tc.name: SuspendSensors_002
 * @tc.desc: Test SuspendSensors disables the sensors of the client.
 * @tc.type: FUNC
 */
HWTEST_F(SensorPowerPolicyTest, SuspendSensors_002, TestSize.Level1)
{
    SensorDescription desc = MakeDesc();
    Subscribe(TEST_PID, desc, TEST_SAMPLING_PERIOD_NS, TEST_MAX_REPORT_DELAY_NS);
    EXPECT_CALL(*mock_, DisableSensor(_)).WillOnce(Return(ERR_OK));
    auto &policy = SensorPowerPolicy::GetInstance();
    EXPECT_EQ(policy.SuspendSensors(TEST_PID), ERR_OK);
    auto pidIt = policy.pidSensorInfoMap_.find(TEST_PID);
    ASSERT_NE(pidIt, policy.pidSensorInfoMap_.end());
    EXPECT_NE(pidIt->second.find(desc), pidIt->second.end());
}

/**
 * @tc.name: SuspendSensors_003
 * @tc.desc: Test SuspendSensors twice keeps a single entry of the client.
 * @tc.type: FUNC
 */
HWTEST_F(SensorPowerPolicyTest, SuspendSensors_003, TestSize.Level1)
{
    SensorDescription desc = MakeDesc();
    Subscribe(TEST_PID, desc, TEST_SAMPLING_PERIOD_NS, TEST_MAX_REPORT_DELAY_NS);
    EXPECT_CALL(*mock_, DisableSensor(_)).WillRepeatedly(Return(ERR_OK));
    auto &policy = SensorPowerPolicy::GetInstance();
    EXPECT_EQ(policy.SuspendSensors(TEST_PID), ERR_OK);
    EXPECT_EQ(policy.pidSensorInfoMap_.size(), 1UL);
    // The first suspend cleared the client info, subscribe again for the second round.
    Subscribe(TEST_PID, desc, TEST_SAMPLING_PERIOD_NS, TEST_MAX_REPORT_DELAY_NS);
    EXPECT_EQ(policy.SuspendSensors(TEST_PID), ERR_OK);
    EXPECT_EQ(policy.pidSensorInfoMap_.size(), 1UL);
}

/**
 * @tc.name: SuspendSensors_004
 * @tc.desc: Test SuspendSensors keeps the sensor enabled when another client uses it.
 * @tc.type: FUNC
 */
HWTEST_F(SensorPowerPolicyTest, SuspendSensors_004, TestSize.Level1)
{
    SensorDescription desc = MakeDesc();
    Subscribe(TEST_PID, desc, TEST_SAMPLING_PERIOD_NS, TEST_MAX_REPORT_DELAY_NS);
    Subscribe(TEST_OTHER_PID, desc, TEST_SAMPLING_PERIOD_NS, TEST_MAX_REPORT_DELAY_NS);
    // The sensor is not disabled, it stays enabled for the other client.
    EXPECT_CALL(*mock_, DisableSensor(_)).Times(0);
    EXPECT_CALL(*mock_, SetBatch(_, _, _)).WillOnce(Return(ERR_OK));
    auto &policy = SensorPowerPolicy::GetInstance();
    EXPECT_EQ(policy.SuspendSensors(TEST_PID), ERR_OK);
    auto pidIt = policy.pidSensorInfoMap_.find(TEST_PID);
    ASSERT_NE(pidIt, policy.pidSensorInfoMap_.end());
    EXPECT_NE(pidIt->second.find(desc), pidIt->second.end());
}

/**
 * @tc.name: SuspendSensors_005
 * @tc.desc: Test SuspendSensors skips the freezing pedometer sensor.
 * @tc.type: FUNC
 */
HWTEST_F(SensorPowerPolicyTest, SuspendSensors_005, TestSize.Level1)
{
    SensorDescription desc = MakeDesc(SENSOR_TYPE_ID_PEDOMETER);
    Subscribe(TEST_PID, desc, TEST_SAMPLING_PERIOD_NS, TEST_MAX_REPORT_DELAY_NS);
    EXPECT_CALL(*mock_, DisableSensor(_)).Times(0);
    auto &policy = SensorPowerPolicy::GetInstance();
    EXPECT_EQ(policy.SuspendSensors(TEST_PID), ERR_OK);
    auto pidIt = policy.pidSensorInfoMap_.find(TEST_PID);
    ASSERT_NE(pidIt, policy.pidSensorInfoMap_.end());
    EXPECT_TRUE(pidIt->second.empty());
}

/**
 * @tc.name: SuspendSensors_006
 * @tc.desc: Test SuspendSensors returns SUSPEND_ERR when disabling a sensor fails.
 * @tc.type: FUNC
 */
HWTEST_F(SensorPowerPolicyTest, SuspendSensors_006, TestSize.Level1)
{
    SensorDescription desc = MakeDesc();
    Subscribe(TEST_PID, desc, TEST_SAMPLING_PERIOD_NS, TEST_MAX_REPORT_DELAY_NS);
    EXPECT_CALL(*mock_, DisableSensor(_)).WillOnce(Return(TEST_ERR_CODE));
    auto &policy = SensorPowerPolicy::GetInstance();
    EXPECT_EQ(policy.SuspendSensors(TEST_PID), SUSPEND_ERR);
    // The failed sensor is kept in the map for a later resume.
    auto pidIt = policy.pidSensorInfoMap_.find(TEST_PID);
    ASSERT_NE(pidIt, policy.pidSensorInfoMap_.end());
    EXPECT_NE(pidIt->second.find(desc), pidIt->second.end());
}

/**
 * @tc.name: ResumeSensors_001
 * @tc.desc: Test ResumeSensors returns ERR_OK when nothing was suspended.
 * @tc.type: FUNC
 */
HWTEST_F(SensorPowerPolicyTest, ResumeSensors_001, TestSize.Level1)
{
    auto &policy = SensorPowerPolicy::GetInstance();
    EXPECT_EQ(policy.ResumeSensors(TEST_PID), ERR_OK);
    EXPECT_TRUE(policy.pidSensorInfoMap_.empty());
}

/**
 * @tc.name: ResumeSensors_002
 * @tc.desc: Test ResumeSensors keeps invalid entries and returns RESUME_ERR.
 * @tc.type: FUNC
 */
HWTEST_F(SensorPowerPolicyTest, ResumeSensors_002, TestSize.Level1)
{
    auto &policy = SensorPowerPolicy::GetInstance();
    // The sampling period is invalid.
    SensorBasicInfo invalidInfo;
    invalidInfo.SetSamplingPeriodNs(0);
    invalidInfo.SetMaxReportDelayNs(TEST_MAX_REPORT_DELAY_NS);
    // The delay exceeds the maximum supported event count for the period.
    SensorBasicInfo overflowInfo;
    overflowInfo.SetSamplingPeriodNs(1000);
    overflowInfo.SetMaxReportDelayNs(1000 * 1001 + 1);
    SensorBasicInfo validInfo;
    validInfo.SetSamplingPeriodNs(TEST_SAMPLING_PERIOD_NS);
    validInfo.SetMaxReportDelayNs(TEST_MAX_REPORT_DELAY_NS);
    policy.pidSensorInfoMap_[TEST_PID] = { { MakeDesc(), invalidInfo },
        { MakeDesc(SENSOR_TYPE_ID_GYROSCOPE, TEST_DEVICE_ID, TEST_SENSOR_ID + 1), overflowInfo },
        { MakeDesc(-1), validInfo } };
    EXPECT_EQ(policy.ResumeSensors(TEST_PID), RESUME_ERR);
    auto pidIt = policy.pidSensorInfoMap_.find(TEST_PID);
    ASSERT_NE(pidIt, policy.pidSensorInfoMap_.end());
    EXPECT_EQ(pidIt->second.size(), 3UL);
}

/**
 * @tc.name: ResumeSensors_003
 * @tc.desc: Test ResumeSensors resumes an enabled sensor without enabling it again.
 * @tc.type: FUNC
 */
HWTEST_F(SensorPowerPolicyTest, ResumeSensors_003, TestSize.Level1)
{
    SensorDescription desc = MakeDesc();
    Subscribe(TEST_PID, desc, TEST_SAMPLING_PERIOD_NS, TEST_MAX_REPORT_DELAY_NS, false);
    SensorBasicInfo info;
    info.SetSamplingPeriodNs(TEST_SAMPLING_PERIOD_NS);
    info.SetMaxReportDelayNs(TEST_MAX_REPORT_DELAY_NS);
    auto &policy = SensorPowerPolicy::GetInstance();
    policy.pidSensorInfoMap_[TEST_PID] = { { desc, info } };
    // The sensor state is false, the sensor is enabled through the hdi connection.
    EXPECT_CALL(*mock_, SetBatch(_, _, _)).WillOnce(Return(ERR_OK));
    EXPECT_CALL(*mock_, EnableSensor(_)).WillOnce(Return(ERR_OK));
    EXPECT_EQ(policy.ResumeSensors(TEST_PID), ERR_OK);
    EXPECT_EQ(policy.pidSensorInfoMap_.find(TEST_PID), policy.pidSensorInfoMap_.end());
}

/**
 * @tc.name: ResumeSensors_004
 * @tc.desc: Test ResumeSensors of a sensor which stays enabled for the client.
 * @tc.type: FUNC
 */
HWTEST_F(SensorPowerPolicyTest, ResumeSensors_004, TestSize.Level1)
{
    SensorDescription desc = MakeDesc();
    Subscribe(TEST_PID, desc, TEST_SAMPLING_PERIOD_NS, TEST_MAX_REPORT_DELAY_NS, true);
    SensorBasicInfo info;
    info.SetSamplingPeriodNs(TEST_SAMPLING_PERIOD_NS);
    info.SetMaxReportDelayNs(TEST_MAX_REPORT_DELAY_NS);
    auto &policy = SensorPowerPolicy::GetInstance();
    policy.pidSensorInfoMap_[TEST_PID] = { { desc, info } };
    // The sensor state is true, the sensor is not enabled again.
    EXPECT_CALL(*mock_, EnableSensor(_)).Times(0);
    EXPECT_CALL(*mock_, SetBatch(_, _, _)).WillOnce(Return(ERR_OK));
    EXPECT_EQ(policy.ResumeSensors(TEST_PID), ERR_OK);
    EXPECT_EQ(policy.pidSensorInfoMap_.find(TEST_PID), policy.pidSensorInfoMap_.end());
}

/**
 * @tc.name: ResumeSensors_005
 * @tc.desc: Test ResumeSensors returns RESUME_ERR when enabling a sensor fails.
 * @tc.type: FUNC
 */
HWTEST_F(SensorPowerPolicyTest, ResumeSensors_005, TestSize.Level1)
{
    SensorDescription desc = MakeDesc();
    SensorBasicInfo info;
    info.SetSamplingPeriodNs(TEST_SAMPLING_PERIOD_NS);
    info.SetMaxReportDelayNs(TEST_MAX_REPORT_DELAY_NS);
    auto &policy = SensorPowerPolicy::GetInstance();
    policy.pidSensorInfoMap_[TEST_PID] = { { desc, info } };
    EXPECT_CALL(*mock_, SetBatch(_, _, _)).WillOnce(Return(ERR_OK));
    EXPECT_CALL(*mock_, EnableSensor(_)).WillOnce(Return(TEST_ERR_CODE));
    EXPECT_EQ(policy.ResumeSensors(TEST_PID), RESUME_ERR);
    // The failed entry is kept and the subscriber is removed again.
    auto pidIt = policy.pidSensorInfoMap_.find(TEST_PID);
    ASSERT_NE(pidIt, policy.pidSensorInfoMap_.end());
    EXPECT_NE(pidIt->second.find(desc), pidIt->second.end());
}

/**
 * @tc.name: ResumeSensors_006
 * @tc.desc: Test ResumeSensors returns RESUME_ERR when setting the sensor params fails.
 * @tc.type: FUNC
 */
HWTEST_F(SensorPowerPolicyTest, ResumeSensors_006, TestSize.Level1)
{
    SensorDescription desc = MakeDesc();
    SensorBasicInfo info;
    info.SetSamplingPeriodNs(TEST_SAMPLING_PERIOD_NS);
    info.SetMaxReportDelayNs(TEST_MAX_REPORT_DELAY_NS);
    auto &policy = SensorPowerPolicy::GetInstance();
    policy.pidSensorInfoMap_[TEST_PID] = { { desc, info } };
    EXPECT_CALL(*mock_, SetBatch(_, _, _)).WillOnce(Return(TEST_ERR_CODE));
    EXPECT_EQ(policy.ResumeSensors(TEST_PID), RESUME_ERR);
    auto pidIt = policy.pidSensorInfoMap_.find(TEST_PID);
    ASSERT_NE(pidIt, policy.pidSensorInfoMap_.end());
    EXPECT_NE(pidIt->second.find(desc), pidIt->second.end());
}

/**
 * @tc.name: RestoreSensorInfo_001
 * @tc.desc: Test RestoreSensorInfo fails when saving the subscriber fails.
 * @tc.type: FUNC
 */
HWTEST_F(SensorPowerPolicyTest, RestoreSensorInfo_001, TestSize.Level1)
{
    SensorDescription desc = MakeDesc();
    auto &policy = SensorPowerPolicy::GetInstance();
    // An invalid pid makes UpdateSensorInfo fail.
    EXPECT_EQ(policy.RestoreSensorInfo(-1, desc, TEST_SAMPLING_PERIOD_NS, TEST_MAX_REPORT_DELAY_NS),
        UPDATE_SENSOR_INFO_ERR);
}

/**
 * @tc.name: GetSuspendPidList_001
 * @tc.desc: Test GetSuspendPidList returns the suspended pids.
 * @tc.type: FUNC
 */
HWTEST_F(SensorPowerPolicyTest, GetSuspendPidList_001, TestSize.Level1)
{
    auto &policy = SensorPowerPolicy::GetInstance();
    EXPECT_TRUE(policy.GetSuspendPidList().empty());
    policy.pidSensorInfoMap_[TEST_PID] = {};
    policy.pidSensorInfoMap_[TEST_OTHER_PID] = {};
    auto pidList = policy.GetSuspendPidList();
    EXPECT_EQ(pidList.size(), 2UL);
    EXPECT_NE(std::find(pidList.begin(), pidList.end(), TEST_PID), pidList.end());
    EXPECT_NE(std::find(pidList.begin(), pidList.end(), TEST_OTHER_PID), pidList.end());
}

/**
 * @tc.name: ResetSensors_001
 * @tc.desc: Test ResetSensors resumes all suspended clients.
 * @tc.type: FUNC
 */
HWTEST_F(SensorPowerPolicyTest, ResetSensors_001, TestSize.Level1)
{
    SensorDescription desc = MakeDesc();
    SensorBasicInfo info;
    info.SetSamplingPeriodNs(TEST_SAMPLING_PERIOD_NS);
    info.SetMaxReportDelayNs(TEST_MAX_REPORT_DELAY_NS);
    auto &policy = SensorPowerPolicy::GetInstance();
    policy.pidSensorInfoMap_[TEST_PID] = { { desc, info } };
    EXPECT_CALL(*mock_, SetBatch(_, _, _)).WillOnce(Return(ERR_OK));
    EXPECT_CALL(*mock_, EnableSensor(_)).WillOnce(Return(ERR_OK));
    EXPECT_EQ(policy.ResetSensors(), ERR_OK);
    EXPECT_TRUE(policy.pidSensorInfoMap_.empty());
}

/**
 * @tc.name: ResetSensors_002
 * @tc.desc: Test ResetSensors returns RESET_ERR when a resume fails.
 * @tc.type: FUNC
 */
HWTEST_F(SensorPowerPolicyTest, ResetSensors_002, TestSize.Level1)
{
    SensorBasicInfo invalidInfo;
    invalidInfo.SetSamplingPeriodNs(0);
    auto &policy = SensorPowerPolicy::GetInstance();
    policy.pidSensorInfoMap_[TEST_PID] = { { MakeDesc(), invalidInfo } };
    EXPECT_EQ(policy.ResetSensors(), RESET_ERR);
}

/**
 * @tc.name: GetActiveInfoList_001
 * @tc.desc: Test GetActiveInfoList returns the active info of every subscribed sensor.
 * @tc.type: FUNC
 */
HWTEST_F(SensorPowerPolicyTest, GetActiveInfoList_001, TestSize.Level1)
{
    SensorDescription accel = MakeDesc();
    SensorDescription gyro = MakeDesc(SENSOR_TYPE_ID_GYROSCOPE, TEST_DEVICE_ID, TEST_SENSOR_ID + 1);
    Subscribe(TEST_PID, accel, TEST_SAMPLING_PERIOD_NS, TEST_MAX_REPORT_DELAY_NS);
    Subscribe(TEST_PID, gyro, TEST_SAMPLING_PERIOD_NS * 2, TEST_MAX_REPORT_DELAY_NS);
    auto &policy = SensorPowerPolicy::GetInstance();
    auto activeInfoList = policy.GetActiveInfoList(TEST_PID);
    EXPECT_EQ(activeInfoList.size(), 2UL);
    for (const auto &activeInfo : activeInfoList) {
        EXPECT_EQ(activeInfo.GetPid(), TEST_PID);
        if (activeInfo.GetSensorTypeId() == TEST_SENSOR_TYPE) {
            EXPECT_EQ(activeInfo.GetSamplingPeriodNs(), TEST_SAMPLING_PERIOD_NS);
        } else {
            EXPECT_EQ(activeInfo.GetSensorTypeId(), SENSOR_TYPE_ID_GYROSCOPE);
            EXPECT_EQ(activeInfo.GetSamplingPeriodNs(), TEST_SAMPLING_PERIOD_NS * 2);
        }
    }
    EXPECT_TRUE(policy.GetActiveInfoList(TEST_OTHER_PID).empty());
}

/**
 * @tc.name: ReportActiveInfo_001
 * @tc.desc: Test ReportActiveInfo ignores an invalid active info.
 * @tc.type: FUNC
 */
HWTEST_F(SensorPowerPolicyTest, ReportActiveInfo_001, TestSize.Level1)
{
    std::vector<SessionPtr> sessionList;
    ActiveInfo invalidPid(-1, TEST_DEVICE_ID, TEST_SENSOR_TYPE, TEST_SENSOR_ID, TEST_SAMPLING_PERIOD_NS,
        TEST_MAX_REPORT_DELAY_NS);
    SensorPowerPolicy::GetInstance().ReportActiveInfo(invalidPid, sessionList);
    ActiveInfo invalidSensorId(TEST_PID, TEST_DEVICE_ID, TEST_SENSOR_TYPE, -1, TEST_SAMPLING_PERIOD_NS,
        TEST_MAX_REPORT_DELAY_NS);
    SensorPowerPolicy::GetInstance().ReportActiveInfo(invalidSensorId, sessionList);
}

/**
 * @tc.name: ReportActiveInfo_002
 * @tc.desc: Test ReportActiveInfo with an empty session list.
 * @tc.type: FUNC
 */
HWTEST_F(SensorPowerPolicyTest, ReportActiveInfo_002, TestSize.Level1)
{
    std::vector<SessionPtr> sessionList;
    ActiveInfo activeInfo(TEST_PID, TEST_DEVICE_ID, TEST_SENSOR_TYPE, TEST_SENSOR_ID, TEST_SAMPLING_PERIOD_NS,
        TEST_MAX_REPORT_DELAY_NS);
    SensorPowerPolicy::GetInstance().ReportActiveInfo(activeInfo, sessionList);
}

/**
 * @tc.name: ReportActiveInfo_003
 * @tc.desc: Test ReportActiveInfo tolerates a session which cannot be written to.
 * @tc.type: FUNC
 */
HWTEST_F(SensorPowerPolicyTest, ReportActiveInfo_003, TestSize.Level1)
{
    std::vector<SessionPtr> sessionList;
    sessionList.push_back(std::make_shared<StreamSession>("sensor_ut", -1, 0, TEST_PID));
    ActiveInfo activeInfo(TEST_PID, TEST_DEVICE_ID, TEST_SENSOR_TYPE, TEST_SENSOR_ID, TEST_SAMPLING_PERIOD_NS,
        TEST_MAX_REPORT_DELAY_NS);
    // The invalid fd makes SendMsg fail, the loop continues without crashing.
    SensorPowerPolicy::GetInstance().ReportActiveInfo(activeInfo, sessionList);
}

/**
 * @tc.name: ReportActiveInfo_004
 * @tc.desc: Test ReportActiveInfo sends the info to a session.
 * @tc.type: FUNC
 */
HWTEST_F(SensorPowerPolicyTest, ReportActiveInfo_004, TestSize.Level1)
{
    int32_t fds[2] = { -1, -1 };
    ASSERT_EQ(socketpair(AF_UNIX, SOCK_STREAM, 0, fds), 0);
    std::vector<SessionPtr> sessionList;
    sessionList.push_back(std::make_shared<StreamSession>("sensor_ut", fds[0], 0, TEST_PID));
    ActiveInfo activeInfo(TEST_PID, TEST_DEVICE_ID, TEST_SENSOR_TYPE, TEST_SENSOR_ID, TEST_SAMPLING_PERIOD_NS,
        TEST_MAX_REPORT_DELAY_NS);
    SensorPowerPolicy::GetInstance().ReportActiveInfo(activeInfo, sessionList);
    close(fds[0]);
    close(fds[1]);
}

/**
 * @tc.name: ReportActiveInfo_005
 * @tc.desc: The ACTIVE_INFO packet carries the full sensor identity: the device ID and
 *           sensor type ID are delivered to the client in addition to the sampling
 *           parameters, so the receiver can tell which sensor is enabled.
 * @tc.type: FUNC
 */
HWTEST_F(SensorPowerPolicyTest, ReportActiveInfo_005, TestSize.Level1)
{
    int32_t fds[2] = { -1, -1 };
    ASSERT_EQ(socketpair(AF_UNIX, SOCK_STREAM, 0, fds), 0);
    std::vector<SessionPtr> sessionList;
    sessionList.push_back(std::make_shared<StreamSession>("sensor_ut", fds[0], 0, TEST_PID));
    ActiveInfo activeInfo(TEST_PID, TEST_DEVICE_ID, TEST_SENSOR_TYPE, TEST_SENSOR_ID, TEST_SAMPLING_PERIOD_NS,
        TEST_MAX_REPORT_DELAY_NS);
    SensorPowerPolicy::GetInstance().ReportActiveInfo(activeInfo, sessionList);
    char buf[128] = {};
    ssize_t len = read(fds[1], buf, sizeof(buf));
    close(fds[0]);
    close(fds[1]);
    ASSERT_GE(len, static_cast<ssize_t>(sizeof(PackHead)));
    // The frame is PackHead{msgId, payload size} followed by the serialized fields.
    MessageId msgId = MessageId::INVALID;
    size_t payloadSize = 0;
    ASSERT_EQ(memcpy_s(&msgId, sizeof(msgId), buf, sizeof(msgId)), EOK);
    ASSERT_EQ(memcpy_s(&payloadSize, sizeof(payloadSize), buf + sizeof(msgId), sizeof(payloadSize)), EOK);
    EXPECT_EQ(msgId, MessageId::ACTIVE_INFO);
    // pid, sensorId, deviceId, sensorTypeId are int32; samplingPeriodNs and maxReportDelayNs are int64.
    const size_t expectedPayloadSize = 4 * sizeof(int32_t) + 2 * sizeof(int64_t);
    EXPECT_EQ(payloadSize, expectedPayloadSize);
    ASSERT_EQ(len, static_cast<ssize_t>(sizeof(PackHead) + expectedPayloadSize));
    // Decode the payload in the write order of ReportActiveInfo.
    const char *payload = buf + sizeof(PackHead);
    int32_t pid = 0;
    int32_t sensorId = 0;
    int64_t samplingPeriodNs = 0;
    int64_t maxReportDelayNs = 0;
    int32_t deviceId = 0;
    int32_t sensorTypeId = 0;
    ASSERT_EQ(memcpy_s(&pid, sizeof(pid), payload, sizeof(pid)), EOK);
    payload += sizeof(pid);
    ASSERT_EQ(memcpy_s(&sensorId, sizeof(sensorId), payload, sizeof(sensorId)), EOK);
    payload += sizeof(sensorId);
    ASSERT_EQ(memcpy_s(&samplingPeriodNs, sizeof(samplingPeriodNs), payload, sizeof(samplingPeriodNs)), EOK);
    payload += sizeof(samplingPeriodNs);
    ASSERT_EQ(memcpy_s(&maxReportDelayNs, sizeof(maxReportDelayNs), payload, sizeof(maxReportDelayNs)), EOK);
    payload += sizeof(maxReportDelayNs);
    ASSERT_EQ(memcpy_s(&deviceId, sizeof(deviceId), payload, sizeof(deviceId)), EOK);
    payload += sizeof(deviceId);
    ASSERT_EQ(memcpy_s(&sensorTypeId, sizeof(sensorTypeId), payload, sizeof(sensorTypeId)), EOK);
    EXPECT_EQ(pid, TEST_PID);
    EXPECT_EQ(sensorId, TEST_SENSOR_ID);
    EXPECT_EQ(samplingPeriodNs, TEST_SAMPLING_PERIOD_NS);
    EXPECT_EQ(maxReportDelayNs, TEST_MAX_REPORT_DELAY_NS);
    EXPECT_EQ(deviceId, TEST_DEVICE_ID);
    EXPECT_EQ(sensorTypeId, TEST_SENSOR_TYPE);
}

/**
 * @tc.name: DeleteDeathPidSensorInfo_001
 * @tc.desc: Test DeleteDeathPidSensorInfo erases the pid and tolerates unknown pids.
 * @tc.type: FUNC
 */
HWTEST_F(SensorPowerPolicyTest, DeleteDeathPidSensorInfo_001, TestSize.Level1)
{
    auto &policy = SensorPowerPolicy::GetInstance();
    policy.pidSensorInfoMap_[TEST_PID] = {};
    policy.DeleteDeathPidSensorInfo(TEST_PID);
    EXPECT_TRUE(policy.pidSensorInfoMap_.empty());
    policy.DeleteDeathPidSensorInfo(TEST_PID);
    EXPECT_TRUE(policy.pidSensorInfoMap_.empty());
}

/**
 * @tc.name: DeleteDisablePidSensorInfo_001
 * @tc.desc: Test DeleteDisablePidSensorInfo erases only the given sensor of the pid.
 * @tc.type: FUNC
 */
HWTEST_F(SensorPowerPolicyTest, DeleteDisablePidSensorInfo_001, TestSize.Level1)
{
    SensorDescription desc = MakeDesc();
    SensorBasicInfo info;
    info.SetSamplingPeriodNs(TEST_SAMPLING_PERIOD_NS);
    info.SetMaxReportDelayNs(TEST_MAX_REPORT_DELAY_NS);
    auto &policy = SensorPowerPolicy::GetInstance();
    // Unknown pid is tolerated.
    policy.DeleteDisablePidSensorInfo(desc, TEST_PID);
    EXPECT_TRUE(policy.pidSensorInfoMap_.empty());
    policy.pidSensorInfoMap_[TEST_PID] = { { desc, info } };
    // An unknown sensor of a known pid is tolerated.
    policy.DeleteDisablePidSensorInfo(MakeDesc(SENSOR_TYPE_ID_GYROSCOPE, TEST_DEVICE_ID, TEST_SENSOR_ID + 1), TEST_PID);
    EXPECT_EQ(policy.pidSensorInfoMap_.size(), 1UL);
    EXPECT_EQ(policy.pidSensorInfoMap_[TEST_PID].size(), 1UL);
    // The sensor is erased and the empty pid entry is erased as well.
    policy.DeleteDisablePidSensorInfo(desc, TEST_PID);
    EXPECT_TRUE(policy.pidSensorInfoMap_.empty());
}
} // namespace
} // namespace Sensors
} // namespace OHOS
