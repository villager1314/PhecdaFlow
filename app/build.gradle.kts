plugins {
    id("com.android.application") version "8.13.0"
    id("org.jetbrains.kotlin.android") version "2.1.20"
    id("org.jetbrains.kotlin.plugin.compose") version "2.1.20"
}
android {
    namespace = "io.villager1314.phecdaflow"
    compileSdk = 36
    buildToolsVersion = "36.0.0"
    ndkVersion = "27.3.13750724"
    providers.environmentVariable("PF_NDK_PATH").orNull?.let { ndkPath = it }
    defaultConfig {
        applicationId = "io.villager1314.phecdaflow"
        minSdk = 31
        targetSdk = 35
        versionCode = 3
        versionName = "0.2.1"
        ndk { abiFilters += "arm64-v8a" }
    }
    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
    buildTypes.getByName("debug") { isDebuggable = true }
    buildFeatures { compose = true }
    externalNativeBuild { ndkBuild { path = file("src/main/cpp/Android.mk") } }
    System.getenv("PF_STORE")?.let { path ->
        val testKey = signingConfigs.create("testKey") {
            storeFile = file(path)
            storeType = "PKCS12"
            storePassword = System.getenv("PF_PASSWORD")
            keyAlias = System.getenv("PF_ALIAS")
            keyPassword = System.getenv("PF_KEY_PASSWORD") ?: storePassword
        }
        buildTypes.getByName("debug").signingConfig = testKey
    }
}
kotlin {
    compilerOptions {
        jvmTarget.set(org.jetbrains.kotlin.gradle.dsl.JvmTarget.JVM_17)
    }
}
dependencies {
    implementation(platform("androidx.compose:compose-bom:2025.04.01"))
    implementation("androidx.activity:activity-compose:1.10.1")
    implementation("androidx.compose.material3:material3")
    implementation("androidx.compose.material:material-icons-core")
}
