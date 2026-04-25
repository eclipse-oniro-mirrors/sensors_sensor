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
    if (sum >= minNorm * minNorm) {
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

static void SensorAlgorithmFuzzTest(const uint8_t *data, size_t size)
{
    if (data == nullptr || size < DATA_MIN_SIZE) {
        return;
    }

    FuzzedDataProvider fdp(data, size);
    SensorAlgorithm algo;

    for (size_t i = LOOP_START_INDEX; i < MAX_OPS && fdp.remaining_bytes() > LOOP_START_INDEX; i++) {
        uint8_t op = fdp.ConsumeIntegral<uint8_t>();
        switch (op % OP_COUNT) {
            case OP_CREATE_QUATERNION: {
                std::vector<float> rotationVector = ConsumeFloatVector(fdp, fdp.ConsumeBool() ? VECTOR_SIZE_3 : VECTOR_SIZE_4);
                std::vector<float> quaternion(VECTOR_SIZE_4);
                (void)algo.CreateQuaternion(rotationVector, quaternion);
                break;
            }
            case OP_CREATE_ROTATION_MATRIX: {
                std::vector<float> rotationVector = ConsumeFloatVector(fdp, fdp.ConsumeBool() ? VECTOR_SIZE_3 : VECTOR_SIZE_4);
                std::vector<float> rotationMatrix(fdp.ConsumeBool() ? MATRIX_SIZE_9 : MATRIX_SIZE_16);
                (void)algo.CreateRotationMatrix(rotationVector, rotationMatrix);
                break;
            }
            case OP_TRANSFORM_COORD: {
                size_t len = fdp.ConsumeBool() ? MATRIX_SIZE_9 : MATRIX_SIZE_16;
                std::vector<float> inRotationMatrix = ConsumeFloatVector(fdp, len);
                std::vector<float> outRotationMatrix;
                if (fdp.ConsumeBool()) {
                    outRotationMatrix = inRotationMatrix;
                } else {
                    outRotationMatrix = ConsumeFloatVector(fdp, len);
                }
                int32_t axisX = ConsumeValidAxis(fdp, LOOP_START_INDEX);
                int32_t axisY = ConsumeValidAxis(fdp, axisX);
                (void)algo.TransformCoordinateSystem(inRotationMatrix, axisX, axisY, outRotationMatrix);
                break;
            }
            case OP_GET_ALTITUDE: {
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
                break;
            }
            case OP_GET_GEOMAGNETIC_DIP: {
                std::vector<float> inclinationMatrix = ConsumeFloatVector(fdp, fdp.ConsumeBool() ? MATRIX_SIZE_9 : MATRIX_SIZE_16);
                float dip = INITIAL_FLOAT_ZERO;
                (void)algo.GetGeomagneticDip(inclinationMatrix, &dip);
                break;
            }
            case OP_GET_ANGLE_MODIFY: {
                size_t len = fdp.ConsumeBool() ? MATRIX_SIZE_9 : MATRIX_SIZE_16;
                std::vector<float> curRotationMatrix = ConsumeFloatVector(fdp, len);
                std::vector<float> preRotationMatrix = ConsumeFloatVector(fdp, len);
                std::vector<float> angleChange(VECTOR_SIZE_3);
                (void)algo.GetAngleModify(curRotationMatrix, preRotationMatrix, angleChange);
                break;
            }
            case OP_CREATE_ROTATION_INCLINATION: {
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
                break;
            }
            default:
                break;
        }
    }
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    SensorAlgorithmFuzzTest(data, size);
    return FUZZ_SUCCESS;
}
