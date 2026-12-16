# 专家经验 — 约束与反模式

## 约束

### 权限
- 权限校验在 Sensor Service 端完成（`services/src/sensor_service.cpp`），客户端不做额外校验（来源：codewiki modules.md §2 §7.2）
- 系统 API 传感器接口需检查 `IsSystemCalling()`，否则返回错误码 202（来源：core.md §7.2.1）
- 加速度计/陀螺仪需 `ohos.permission.ACCELEROMETER`/`GYROSCOPE`（system_grant）；计步器/心率需 `ACTIVITY_MOTION`/`READ_HEALTH_DATA`（user_grant）
- 敏感权限调用后必须调用 `AddPermissionUsedRecord()` 记录（来源：core.md §7.1.2）

### 线程安全
- 传感器代理使用延迟单例模板 `SensorDelayedSpSingleton`，确保多线程安全初始化（来源：utils/common/include/sensor_delayed_sp_singleton.h）
- NAPI 回调通过 `EmitUvEventLoop` + `napi_send_event` 跨线程投递到 JS 线程，不可直接在数据回调线程调用 JS 函数（来源：modules.md §1 §8.3）
- `g_onCallbackInfos` / `g_onceCallbackInfos` 使用 `std::mutex` 保护（来源：modules.md §1 §6.2）

### 内存安全
- 使用 `memcpy_s` 而非 `memcpy`（来源：core.md §7.2.3）
- 环形缓冲区 `CircularEventBuf`（CIRCULAR_BUF_LEN=1024）覆盖式写入，防止溢出（来源：core.md §5.5）
- 消息包 `NetPacket` 带长度校验，防止畸形数据（来源：core.md §7.2.3）
- NAPI 回调必须使用 `napi_open_handle_scope` / `napi_close_handle_scope` 包裹（来源：modules.md §1 §8.3）

### 数据结构
- `SensorDescription` = `{deviceId, sensorType, sensorId, location}` 四元组，逻辑上唯一标识传感器实例，作为 `subscribeMap_` 的 key，不可拆分使用（来源：core.md §5.1.1）
- `SensorDescriptionIPC` 是 `SensorDescription` 的 IPC Parcel 序列化结构，通过 `ISensorService.idl` 传递，字段顺序必须与 IDL 定义一致（来源：modules.md §2 §5.3）
- `SensorDescription`（逻辑描述符）和 `SensorDescriptionIPC`（IPC 序列化结构）是同一数据的两种表示，文档中 `SensorDescription` 泛指两者

### HDI 连接
- HDI 服务死亡时自动重连，最多重试 25 次，超出后写 HiSysEvent（来源：core.md §3.5）
- 重连成功后自动调用 `ReEnableSensor()` 恢复已启用的传感器（来源：core.md §3.5）
- ENG 版本支持 Mock 传感器（`HdiServiceImpl`），非 ENG 版本不可使用（来源：core.md §3.1）

### 数据传输
- 服务端与客户端使用 `AF_UNIX SOCK_SEQPACKET` Socket 传输数据，FD 通过 Binder 传递（来源：core.md §5.3）
- `TransferDataChannel` 传递的是发送端 FD，客户端创建接收端（来源：modules.md §2 §5.3）

### 生命周期
- 订阅顺序必须为 Subscribe → SetBatch → Activate，取消顺序为 Deactivate → Unsubscribe（来源：core.md §3.4）
- NAPI 模块注册 `napi_add_env_cleanup_hook` 清理钩子，JS 环境销毁时清理回调（来源：modules.md §1 §7.4）
- once 模式回调执行后必须检查是否需要 `UnsubscribeSensor`（来源：modules.md §1 §8.5）

### 数据阻断与管控
- `SensorDataBlockPolicy` 由 inner API 控制某些应用不上报某些传感器数据，新增数据上报路径需检查是否受此策略影响
- `SensorShakeControlManager` 受产品策略控制，生效时摇一摇相关传感器数据会被管控
- `fifo_cache_data` 相关的 FIFO 缓存数据上报目前不支持

### HDI 版本
- V3.0 为主路径（`hdi_connection/hardware/`），V1.0 为旧设备兜底（`hdi_connection/adapter/`）
- V3.1 目前不涉及切换；新功能涉及 HDI 时由 HDI 侧一起修改，不单独在 sensor 仓改 HDI 接口

### Taihe 接口层 — 可选字段固定写法
- 涉及接口层修改时，需同步修改 `frameworks/ets/taihe/`（IDL + impl 两处）
- 新增/修改 taihe 代码遇到**可选字段**时，必须使用以下固定写法，不可自创变体：

**IDL 声明（`frameworks/ets/taihe/idl/ohos.sensor.taihe`）**

可选类型只有 `Optional<T>`（`T` 为任意非空类型），字段、参数一律写成 `Optional<T>`，禁止 `T?`、`T | null` 等写法：

```taihe
// 结构体可选字段（例：Sensor 结构）
sensorIndex: Optional<i32>;
deviceName: Optional<String>;
isMockSensor: Optional<bool>;
// 嵌套结构体可选（例：Options）
sensorInfoParam: Optional<SensorInfoParam>;
// 函数可选参数（例：on 系列传 options、off 系列传 opq）
function OnAccelerometerChange(f: (info: AccelerometerResponse) => void,
    @sts_last opq: Opaque, options: Optional<Options>);
function OffAccelerometerChange(sensorInfoParam: Optional<SensorInfoParam>,
    opq: Optional<@sts_type("Function1<AccelerometerResponse, void>") Opaque>);
```
- JSDoc 注释 `@type { Optional<i32> }` 必须与声明保持一致
- `@sts_last` 修饰的 Opaque 参数表示 JS 侧回调句柄，不写成 Optional

**C++ 实现（`frameworks/ets/taihe/author/src/ohos.sensor.impl.cpp`）**

1) **读取**可选参数：函数形参固定用 `taihe::optional_view<T>`（借用视图，不持有对象），逐层 `has_value()` 判断后再 `.value()` 取值：

```cpp
void OnCommon(int32_t sensorTypeId, callbackType cb, uintptr_t opq,
    optional_view<Options> options)
{
    if (options.has_value() && options.value().sensorInfoParam.has_value()) {
        const auto &param = options.value().sensorInfoParam.value();
        if (param.deviceId.has_value()) {
            sensorDesc.deviceId = param.deviceId.value();
        }
    }
}
```

2) **构造**可选字段（返回值/回调数据）：固定用 `taihe::optional<T>(std::in_place_t{}, value)` 原位构造：

```cpp
LightResponse responseData = {
    .intensity = std::get<double>(data["intensity"]),
    .colorTemperature = taihe::optional<double>(std::in_place_t{},
        std::get<double>(data["colorTemperature"])),
};
```

3) 转 native 结构时可用三元 + 默认值：`x = p.has_value() ? p.value() : 默认值;`

## 反模式

| 反模式 | 正确做法 |
|--------|----------|
| 在传感器数据回调中执行耗时操作 | 数据回调是高频路径，耗时操作会阻塞分发；应异步处理 |
| 预先分配分发/渲染上下文 | 保持懒分配，普通默认路径不应预分配 |
| 绕过 `subscribeMap_` 直接调用底层 `EnableSensor` | 必须先 Subscribe 再 Activate，通过 `SensorAgentProxy` 统一管理 |
| 把系统 API 传感器逻辑折叠进通用 on/off 路径 | 系统 API 和公共 API 回调表（`g_subscribeCallbacks` vs `g_onCallbackInfos`）分开维护 |
| 忽略 once 模式的自动取消订阅 | once 回调执行后必须检查无其余订阅时调用 `UnsubscribeSensor` |
| 在 HDI 回调线程直接处理数据 | 应通过 `SensorDataProcesser` 过滤/转换后再投递 |
| 直接 `memcpy` 传感器数据 | 使用 `memcpy_s` 安全拷贝 |
| 修改 `SensorDescriptionIPC` 字段顺序而不更新 IDL | IDL（`ISensorService.idl`）是 IPC 契约，字段顺序必须一致 |
| taihe 可选字段写成 `T?` / `T | null` / `std::optional` 等自创写法 | IDL 固定用 `Optional<T>`，impl 固定用 `taihe::optional_view`（读）/ `taihe::optional`（构造） |
| taihe 可选值不判 `has_value()` 直接 `.value()` | 空值调用 `.value()` 抛 `runtime_error`，必须先 `has_value()` 判断 |
| taihe 构造可选字段省略 `std::in_place_t{}` 或用已废弃的 `make()` | 固定用 `taihe::optional<T>(std::in_place_t{}, value)` |

## 依赖禁忌

- `frameworks/` **不可**直接依赖 `services/` 的内部头文件，只通过 IPC 接口通信
- `services/hdi_connection/adapter/`（V1.0 兜底）和 `hardware/`（V3.0）**不可**互相依赖
- `vibration_convert/` **不可**依赖 `services/`，它是独立算法模块（暂无应用，新需求走 miscdevice 仓）
- `utils/` **不可**依赖 `frameworks/` 或 `services/`，是最底层基础库
- `frameworks/cj/` 由其余团队维护，不在本仓修改范围，本仓不改动
- 涉及接口层修改时，需同步修改 `frameworks/ets/taihe/`

## 代码修改硬禁令

以下规则在代码逻辑修改时**必须遵守**，违反任何一条即不可合入：

### 1. 接口兼容性 — 禁止非兼容性变更
- 所有修改必须符合已有接口定义，接口行为不能变动
- 既有接口的输入输出语义、返回值、错误码含义不可改变
- 新增参数必须有默认值，不可破坏已有调用方

### 2. 公共 API 签名 — 禁止修改
- 禁止修改公共 API 函数签名（参数类型/数量/顺序/返回类型）
- `interfaces/inner_api/` 和 `interfaces/kits/c/` 下的头文件签名不可变
- 新增接口必须新增函数，不可复用已有函数编号或 IPC command code

### 3. SA profile — 禁止绕过
- 禁止绕过 `sa_profile/3601.json` 的配置（SA ID、进程名、libpath、run-on-create 等）
- 服务注册必须通过 `SystemAbilityManager` 标准流程
- 禁止硬编码 SA ID，必须使用配置文件中的值

### 4. JSON 解析 — 必须检查值存在性和类型
- 使用 cJSON 解析时必须检查 key 是否存在（`cJSON_GetObjectItem` 返回非 null）
- 必须检查值类型是否符合预期（`cJSON_IsNumber` / `cJSON_IsString` 等）
- 禁止直接使用未经校验的 JSON 值

### 5. 线程安全 — 跨线程操作必须加锁且排查死锁
- 可能跨线程访问的变量必须加锁保护（`std::mutex` / `std::lock_guard`）
- 加锁后禁止回调外部函数（可能间接获取同一把锁导致死锁）
- 多锁场景必须保证全局统一的加锁顺序，禁止反向获取
- 锁内禁止执行 IPC 调用（IPC 可能触发远端回调，间接获取同一把锁）

### 6. 字符串转数字 — 禁止 std::stoi
- 禁止使用 `std::stoi` 解析系统参数字符串（可能抛异常导致崩溃）
- 必须使用 `std::from_chars` 并检查 `res.ec`：
  ```cpp
  int value = 0;
  auto res = std::from_chars(str.data(), str.data() + str.size(), value);
  if (res.ec != std::errc()) { /* 解析失败处理 */ }
  ```

### 7. Taihe 可选字段 — 必须使用固定写法
- 新增/修改 taihe 代码（`frameworks/ets/taihe/`）遇到可选字段时，写法固定，违反即不可合入：
  - IDL 声明：`fieldName: Optional<T>;`，禁止 `T?`、`T | null` 等变体写法
  - impl 读取：形参用 `taihe::optional_view<T>`，先 `has_value()` 再 `.value()`
  - impl 构造：`taihe::optional<T>(std::in_place_t{}, value)` 原位构造
- 禁止用 `std::optional`、裸指针或已废弃的 `taihe::optional<T>::make()` 替代
- 详细写法与示例见本文档「Taihe 接口层 — 可选字段固定写法」一节
