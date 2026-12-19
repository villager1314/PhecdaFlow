# 玑流 · PhecdaFlow

面向天玑设备的离线视频生成实验项目。**0.1.0 仅提供 Android 推理环境诊断**，没有集成生成模型或厂商 SDK。代码独立编写，不依赖 Anima。

## 在平板上测试

1. 在 Android 12 及以上 ARM64 设备启动应用，查看概览中的 SoC 和可用内存。
2. 打开「诊断」，点「重新检测」，再点「复制报告」。报告包含设备型号、系统版本、内存和 NNAPI 驱动信息，不含设备序列号。
3. 核对每个条目的类型、驱动版本和特性等级。Accelerator 是驱动声明的类别，不能据此认定 NPU 已执行推理。只显示 CPU 时，其他厂商接口仍需另行验证。

应用无需 Root、网络或存储权限。下一阶段将对指定设备运行小型计算图并核对输出。

## 构建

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
