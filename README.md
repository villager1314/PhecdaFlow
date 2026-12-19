<div align="center">

<img src="docs/assets/phecdaflow.svg" width="128" alt="玑流应用图标"/>

# 玑流 · PhecdaFlow

**在 Android 设备上离线测试联发科 AI 加速器，无需 Root。**

![Version](https://img.shields.io/badge/version-0.2.1-6554AE?style=for-the-badge)
![Android](https://img.shields.io/badge/Android-12%2B-23856F?style=for-the-badge&logo=android&logoColor=white)
![Architecture](https://img.shields.io/badge/architecture-ARM64-363365?style=for-the-badge)
[![License](https://img.shields.io/badge/license-GPL--3.0-6554AE?style=for-the-badge)](LICENSE)

[快速开始](#-快速开始) · [真机结果](#-真机结果) · [从源码构建](#-从源码构建) · [反馈问题](https://github.com/villager1314/PhecdaFlow/issues)

</div>

---

玑流的目标是在手机和平板上离线生成图像和视频，优先使用联发科 NPU。当前版本专注于验证推理后端，尚未接入生成模型或厂商 SDK。项目独立开发，未使用 Anima 代码。

## ✨ 功能

| 功能 | 说明 |
| --- | --- |
| 设备预检 | 查看 SoC、系统版本、可用内存以及 NNAPI 设备和驱动版本 |
| 指定加速器 | 选择一个加速器或依次测试全部加速器，每个接口运行 27 项测试 |
| 精度与性能 | 校验输出，分别记录编译、首次执行和后续 5 次执行的平均耗时 |
| 报告导出 | 随时复制报告，或将当前进度和已有结果保存为 UTF-8 文本 |

## 🚀 快速开始

1. 按[构建说明](#-从源码构建)生成 APK，安装后打开「玑流」。
2. 在「概览」确认设备信息和加速器数量。若只显示 CPU，当前应用未通过 NNAPI 枚举到专用加速器。
3. 打开「诊断」，选择「全部」或一个加速器，点击「开始测试」。测试时保持应用在前台，避免旋转屏幕。点击停止后，应用会先完成当前测试项。
4. 点击「导出诊断报告到 Download」。在系统文件管理器的「下载」中打开 `PhecdaFlow-yyyyMMdd-HHmmss.txt`。测试中导出只保存点击时的进度。

> 重新检测会清空界面上的测试记录。建议先导出报告。报告包含设备型号、系统和驱动信息，不含设备序列号。

## 📋 设备要求

- Android 12（API 31）及以上，ARM64（`arm64-v8a`）。
- 运行算子测试需要系统通过 NNAPI 暴露加速器。不同设备和驱动的支持范围可能不同。
- 无需 Root、联网或额外存储权限。应用通过 MediaStore 写入系统下载目录。

## 📊 真机结果

vivo Pad 5 Pro（iPA2575） · 天玑 9400（MT8799） · Android 16 · 驱动 8.1.6

下表记录 v0.2.1 的一次完整测试。每格为通过数 / 测试数。

| NNAPI 接口 | FP32 | FP16 | INT8 | 合计 |
| --- | ---: | ---: | ---: | ---: |
| `mtk-dsp_shim` | 4/9 | 4/9 | 6/9 | 14/27 |
| `mtk-mdla_shim` | 0/9 | 9/9 | 9/9 | 18/27 |
| `mtk-neuron_shim` | 8/9 | 9/9 | 9/9 | 26/27 |

共 81 项，58 项通过，23 项由驱动报告不支持，未出现执行错误或数值不匹配。MDLA 和 Neuron 均通过了本次全部 FP16、INT8 测试。Neuron 唯一未支持的组合是 FP32 的 `BATCH_MATMUL`。

## ⚙️ 工作原理

界面使用 Kotlin 和 Jetpack Compose，通过 JNI 调用 C++ 测试代码。每次调用 `ANeuralNetworksCompilation_createForDevices` 只传入一个加速器，排除 `nnapi-reference`，避免 NNAPI 自身回退到 CPU。

每种算子分别测试 FP32、FP16 和有符号非对称 INT8。

| 类别 | 算子 |
| --- | --- |
| 逐元素计算 | `ADD`、`MUL`、`LOGISTIC` |
| 卷积与矩阵计算 | `CONV_2D`、`FULLY_CONNECTED`、`BATCH_MATMUL` |
| 归一化与张量变换 | `SOFTMAX`、`RESHAPE`、`TRANSPOSE` |

### 如何读报告

- `PASS` 表示 6 次执行的所有输出均通过校验。FP32、FP16 的绝对误差上限分别为 0.0001、0.005，INT8 允许约一个量化步长。
- `UNSUPPORTED` 表示驱动报告不支持该计算图。`ERROR` 给出失败阶段及可用的 NNAPI 返回码。`MISMATCH` 标出首个偏差位置、实际值和参考值。
- `compile`、`first`、`avg5` 分别为编译、首次同步执行和后续 5 次执行的平均耗时，单位为毫秒。`maxErr` 表示最大绝对误差。

## 🧪 当前限制

每张计算图只有一个算子，输入仅 16 个元素，卷积核为 1×1。计时包含驱动调度开销。应用无法观察驱动内部如何分配计算，因此这些结果不能确认实际执行单元，也不能预测完整生成模型的兼容性或速度。

## 🛠️ 从源码构建

```sh
git clone https://github.com/villager1314/PhecdaFlow.git
cd PhecdaFlow
```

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

## 🔗 项目链接

[源代码](https://github.com/villager1314/PhecdaFlow) · [问题反馈](https://github.com/villager1314/PhecdaFlow/issues) · [Android NNAPI 文档](https://developer.android.com/ndk/guides/neuralnetworks)

## 📄 许可证

玑流采用 [GNU 通用公共许可证第 3 版](LICENSE)（`GPL-3.0-only`）。
