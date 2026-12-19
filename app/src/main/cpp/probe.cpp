#include <android/NeuralNetworks.h>
#include <jni.h>
#include <stdio.h>
#include <stdlib.h>
#include <inttypes.h>

static const char* label(int32_t type) {
    switch (type) {
        case ANEURALNETWORKS_DEVICE_ACCELERATOR: return "Accelerator";
        case ANEURALNETWORKS_DEVICE_CPU: return "CPU";
        case ANEURALNETWORKS_DEVICE_GPU: return "GPU";
        default: return "Other";
    }
}

extern "C" JNIEXPORT jstring JNICALL
Java_io_villager1314_phecdaflow_Probe_scan(JNIEnv* env, jobject) {
    uint32_t count = 0;
    int rc = ANeuralNetworks_getDeviceCount(&count);
    char* report = nullptr;
    size_t size = 0;
    FILE* out = open_memstream(&report, &size);
    if (!out) return env->NewStringUTF("NNAPI report allocation failed");
    if (rc) fprintf(out, "NNAPI error %d", rc);
    else if (!count) fputs("No NNAPI devices", out);
    for (uint32_t i = 0; !rc && i < count; ++i) {
        ANeuralNetworksDevice* device = nullptr;
        const char *name = nullptr, *version = nullptr;
        int32_t type = 0;
        int64_t level = 0;
        if (i) fputs("\n\n", out);
        int status = ANeuralNetworks_getDevice(i, &device);
        if (status || !device) {
            fprintf(out, "#%u device error %d", i, status);
            continue;
        }
        ANeuralNetworksDevice_getType(device, &type);
        ANeuralNetworksDevice_getName(device, &name);
        ANeuralNetworksDevice_getVersion(device, &version);
        fprintf(out, "%s  /  %s\nDriver %s", label(type), name ? name : "?", version ? version : "?");
        if (!ANeuralNetworksDevice_getFeatureLevel(device, &level))
            fprintf(out, "  ·  FL %" PRId64, level);
    }
    const bool failed = ferror(out);
    const int closeStatus = fclose(out);
    jstring result = env->NewStringUTF(failed || closeStatus || !report ? "NNAPI report failed" : report);
    free(report);
    return result;
}
