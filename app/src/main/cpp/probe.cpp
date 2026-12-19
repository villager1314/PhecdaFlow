#include <android/NeuralNetworks.h>
#include <jni.h>
#include <sstream>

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
    std::ostringstream out;
    if (rc) out << "NNAPI error " << rc;
    else if (!count) out << "No NNAPI devices";
    for (uint32_t i = 0; !rc && i < count; ++i) {
        ANeuralNetworksDevice* device = nullptr;
        const char *name = nullptr, *version = nullptr;
        int32_t type = 0;
        int64_t level = 0;
        if (i) out << "\n\n";
        int status = ANeuralNetworks_getDevice(i, &device);
        if (status || !device) {
            out << "#" << i << " device error " << status;
            continue;
        }
        ANeuralNetworksDevice_getType(device, &type);
        ANeuralNetworksDevice_getName(device, &name);
        ANeuralNetworksDevice_getVersion(device, &version);
        out << label(type) << "  /  " << (name ? name : "?")
            << "\nDriver " << (version ? version : "?");
        if (!ANeuralNetworksDevice_getFeatureLevel(device, &level))
            out << "  ·  FL " << level;
    }
    return env->NewStringUTF(out.str().c_str());
}
