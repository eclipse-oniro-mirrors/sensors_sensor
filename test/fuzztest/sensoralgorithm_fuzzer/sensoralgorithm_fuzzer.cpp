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

#include "sensoralgorithm_fuzzer.h"

#include <cstddef>
#include <cstdint>
#include <cmath>
#include <limits>
#include <vector>

#include <fuzzer/FuzzedDataProvider.h>

#include "sensor_algorithm.h"

namespace {
constexpr size_t DATA_MIN_SIZE = 1;
constexpr size_t MAX_OPS = 6;
constexpr size_t LOOP_START_INDEX = 0;
constexpr float INITIAL_FLOAT_ZERO = 0.0f;
constexpr float FLOAT_EPSILON = 1e-6f;
constexpr float MIN_NORM_GRAVITY = 1.2f;
constexpr float MIN_NORM_GEOMAGNETIC = 1.0f;
constexpr size_t VECTOR_SIZE_3 = 3;
constexpr size_t VECTOR_SIZE_4 = 4;
constexpr size_t MATRIX_SIZE_9 = 9;
constexpr size_t MATRIX_SIZE_16 = 16;
constexpr int32_t AXIS_MIN = 1;
constexpr int32_t AXIS_MAX = 3;
constexpr int32_t AXIS_MASK = 0x3;
constexpr int32_t AXIS_NEGATIVE_FLAG = 0x80;
constexpr int32_t OP_COUNT = 7;
constexpr int FUZZ_SUCCESS = 0;
constexpr uint8_t OP_CREATE_QUATERNION = 0;
constexpr uint8_t OP_CREATE_ROTATION_MATRIX = 1;
constexpr uint8_t OP_TRANSFORM_COORD = 2;
constexpr uint8_t OP_GET_ALTITUDE = 3;
constexpr uint8_t OP_GET_GEOMAGNETIC_DIP = 4;
constexpr uint8_t OP_GET_ANGLE_MODIFY = 5;
constexpr uint8_t OP_CREATE_ROTATION_INCLINATION = 6;
} // namespace

static std::vector<float> ConsumeFloatVector(FuzzedDataProvider &fdp, size_t n)
{
    std::vector<float> v;
    v.reserve(n);
    for (size_t i = LOOP_START_INDEX; i < n; i++) {
        float f = fdp.ConsumeFloatingPoint<float>();
        if (!std::isfinite(f)) {
            f = INITIAL_FLOAT_ZERO;
        }
        v.push_back(f);
    }
    return v;
}

static void NormalizeNonZero(std::vector<float> &v, float minNorm)
{
    float sum = INITIAL_FLOAT_ZERO;
    for (auto f : v) {
        sum += f * f;
    }
    if (sum >= minNorm * minNorm - FLOAT_EPSILON) {
        return;
    }
    if (v.size() >= VECTOR_SIZE_3) {
        v[LOOP_START_INDEX] = minNorm;
        v[AXIS_MIN] = INITIAL_FLOAT_ZERO;
        v[AXIS_MIN + 1] = INITIAL_FLOAT_ZERO;
    }
}

static int32_t ConsumeValidAxis(FuzzedDataProvider &fdp, int32_t avoid)
{
    int32_t idx = fdp.ConsumeIntegralInRange<int32_t>(AXIS_MIN, AXIS_MAX);
    while ((avoid & AXIS_MASK) == idx) {
        idx = (idx % AXIS_MAX) + AXIS_MIN;
    }
    int32_t axis = idx;
    if (fdp.ConsumeBool()) {
        axis |= AXIS_NEGATIVE_FLAG;
    }
    return axis;
}

static void HandleCreateQuaternion(SensorAlgorithm &algo, FuzzedDataProvider &fdp)
{
    size_t inLen = fdp.ConsumeBool() ? VECTOR_SIZE_3 : VECTOR_SIZE_4;
    std::vector<float> rotationVector = ConsumeFloatVector(fdp, inLen);
    std::vector<float> quaternion(VECTOR_SIZE_4);
    (void)algo.CreateQuaternion(rotationVector, quaternion);
}

static void HandleCreateRotationMatrix(SensorAlgorithm &algo, FuzzedDataProvider &fdp)
{
    size_t inLen = fdp.ConsumeBool() ? VECTOR_SIZE_3 : VECTOR_SIZE_4;
    std::vector<float> rotationVector = ConsumeFloatVector(fdp, inLen);
    size_t outLen = fdp.ConsumeBool() ? MATRIX_SIZE_9 : MATRIX_SIZE_16;
    std::vector<float> rotationMatrix(outLen);
    (void)algo.CreateRotationMatrix(rotationVector, rotationMatrix);
}

static void HandleTransformCoord(SensorAlgorithm &algo, FuzzedDataProvider &fdp)
{
    size_t len = fdp.ConsumeBool() ? MATRIX_SIZE_9 : MATRIX_SIZE_16;
    std::vector<float> inRotationMatrix = ConsumeFloatVector(fdp, len);
    std::vector<float> outRotationMatrix = fdp.ConsumeBool() ?
        inRotationMatrix : ConsumeFloatVector(fdp, len);
    int32_t axisX = ConsumeValidAxis(fdp, LOOP_START_INDEX);
    int32_t axisY = ConsumeValidAxis(fdp, axisX);
    (void)algo.TransformCoordinateSystem(inRotationMatrix, axisX, axisY, outRotationMatrix);
}

static void HandleGetAltitude(SensorAlgorithm &algo, FuzzedDataProvider &fdp)
{
    float seaPressure = fdp.ConsumeFloatingPoint<float>();
    float currentPressure = fdp.ConsumeFloatingPoint<float>();
    if (!std::isfinite(seaPressure)) {
        seaPressure = INITIAL_FLOAT_ZERO;
    }
    if (!std::isfinite(currentPressure)) {
        currentPressure = INITIAL_FLOAT_ZERO;
    }
    float altitude = INITIAL_FLOAT_ZERO;
    (void)algo.GetAltitude(seaPressure, currentPressure, &altitude);
}

static void HandleGetGeomagneticDip(SensorAlgorithm &algo, FuzzedDataProvider &fdp)
{
    size_t len = fdp.ConsumeBool() ? MATRIX_SIZE_9 : MATRIX_SIZE_16;
    std::vector<float> inclinationMatrix = ConsumeFloatVector(fdp, len);
    float dip = INITIAL_FLOAT_ZERO;
    (void)algo.GetGeomagneticDip(inclinationMatrix, &dip);
}

static void HandleGetAngleModify(SensorAlgorithm &algo, FuzzedDataProvider &fdp)
{
    size_t len = fdp.ConsumeBool() ? MATRIX_SIZE_9 : MATRIX_SIZE_16;
    std::vector<float> curRotationMatrix = ConsumeFloatVector(fdp, len);
    std::vector<float> preRotationMatrix = ConsumeFloatVector(fdp, len);
    std::vector<float> angleChange(VECTOR_SIZE_3);
    (void)algo.GetAngleModify(curRotationMatrix, preRotationMatrix, angleChange);
}

static void HandleCreateRotationInclination(SensorAlgorithm &algo, FuzzedDataProvider &fdp)
{
    std::vector<float> gravity = ConsumeFloatVector(fdp, VECTOR_SIZE_3);
    std::vector<float> geomagnetic = ConsumeFloatVector(fdp, VECTOR_SIZE_3);
    NormalizeNonZero(gravity, MIN_NORM_GRAVITY);
    NormalizeNonZero(geomagnetic, MIN_NORM_GEOMAGNETIC);
    size_t len = fdp.ConsumeBool() ? MATRIX_SIZE_9 : MATRIX_SIZE_16;
    std::vector<float> rotationMatrix(len);
    std::vector<float> inclinationMatrix(len);
    (void)algo.CreateRotationAndInclination(gravity, geomagnetic, rotationMatrix, inclinationMatrix);
    std::vector<float> rotationAngle(VECTOR_SIZE_3);
    (void)algo.GetDirection(rotationMatrix, rotationAngle);
}

static void DispatchAlgorithmOp(SensorAlgorithm &algo, FuzzedDataProvider &fdp, uint8_t op)
{
    switch (op % OP_COUNT) {
        case OP_CREATE_QUATERNION:
            HandleCreateQuaternion(algo, fdp);
            break;
        case OP_CREATE_ROTATION_MATRIX:
            HandleCreateRotationMatrix(algo, fdp);
            break;
        case OP_TRANSFORM_COORD:
            HandleTransformCoord(algo, fdp);
            break;
        case OP_GET_ALTITUDE:
            HandleGetAltitude(algo, fdp);
            break;
        case OP_GET_GEOMAGNETIC_DIP:
            HandleGetGeomagneticDip(algo, fdp);
            break;
        case OP_GET_ANGLE_MODIFY:
            HandleGetAngleModify(algo, fdp);
            break;
        case OP_CREATE_ROTATION_INCLINATION:
            HandleCreateRotationInclination(algo, fdp);
            break;
        default:
            break;
    }
}

static void SensorAlgorithmFuzzTest(const uint8_t *data, size_t size)
{
    if (data == nullptr || size < DATA_MIN_SIZE) {
        return;
    }
    FuzzedDataProvider fdp(data, size);
    SensorAlgorithm algo;
    for (size_t i = LOOP_START_INDEX;
         i < MAX_OPS && fdp.remaining_bytes() > LOOP_START_INDEX; i++) {
        uint8_t op = fdp.ConsumeIntegral<uint8_t>();
        DispatchAlgorithmOp(algo, fdp, op);
    }
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    SensorAlgorithmFuzzTest(data, size);
    return FUZZ_SUCCESS;
}
