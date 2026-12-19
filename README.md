# 玑流 · PhecdaFlow

面向天玑设备的离线视频生成实验项目。**0.2.1 支持 NNAPI 指定设备算子测试**，没有集成生成模型或厂商 SDK。代码独立编写，不依赖 Anima。

## 在平板上测试

1. 在 Android 12 及以上 ARM64 设备启动应用，查看概览中的 SoC 和可用内存。
2. 进入「诊断」，选择单个加速器或「全部」，点击「开始测试」。保持应用在前台，避免旋转屏幕。停止请求在当前测试项结束后生效。
3. 点击「导出诊断报告到 Download」保存 UTF-8 文本，也可点击「复制报告」。测试中导出只包含点击时的进度和已有结果。报告包含设备、驱动、各项状态与计时，不含设备序列号。重新检测会清空结果。

每个加速器分别运行 ADD、MUL、CONV_2D、FULLY_CONNECTED、BATCH_MATMUL、SOFTMAX、RESHAPE、TRANSPOSE 和 LOGISTIC，覆盖 FP32、FP16、带符号非对称 INT8。每图仅一个算子，输入有 16 个元素。卷积使用 1×1 卷积核。每次仅向 createForDevices 提交一个加速器，不包含 nnapi-reference。驱动内部调度不可见。

- PASS 表示 6 次执行的所有输出均通过校验。FP32、FP16 的绝对误差上限分别为 0.0001、0.005，INT8 允许约一个量化步长。
- UNSUPPORTED 表示驱动报告不支持此特定计算图。
- ERROR 给出失败阶段和可用的 NNAPI 返回码。MISMATCH 给出第一个偏差位置与实际值、参考值。
- compile 为创建并完成编译的时间，first 和 avg5 分别为首次同步执行及后五次同步执行的平均时间，单位毫秒。maxErr 为最大绝对误差。微型图耗时包含调度开销，不能用于估算完整视频模型速度。

应用无需 Root、网络或存储权限。

## 构建

Debug 构建显式开启 debuggable。可使用 `adb shell run-as io.villager1314.phecdaflow id` 验证。Release 保持默认设置。

使用 JDK 17、Gradle 8.13、AGP 8.13.0、Android SDK 36、Build Tools 36.0.0、NDK r27d（27.3.13750724）。使用 ndk-build，无需 CMake。

默认使用 SDK 中的 NDK。独立安装时，设置环境变量 PF_NDK_PATH 指向含 source.properties 的 NDK 根目录。例如在 PowerShell 中执行：

```powershell
$env:PF_NDK_PATH = "D:\Tools\android-ndk-r27d"
.\gradlew.bat :app:assembleDebug
```

Linux 或 macOS：

```sh
./gradlew :app:assembleDebug
```

输出位于 `app/build/outputs/apk/debug/app-debug.apk`。Windows 下可运行 `gradlew.bat :app:assembleDebug`。

默认采用 Android 调试签名。不同环境生成的临时签名可能不同，不能保证覆盖安装。要使用自己的测试证书，在本地设置 PF_STORE（P12 绝对路径）、PF_ALIAS、PF_PASSWORD，密钥密码不同时另设 PF_KEY_PASSWORD。不要提交证书或密码。
