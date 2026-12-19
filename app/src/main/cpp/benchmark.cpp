#include <android/NeuralNetworks.h>
#include <jni.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <initializer_list>

namespace {
constexpr int ops[] = {
    ANEURALNETWORKS_ADD, ANEURALNETWORKS_MUL, ANEURALNETWORKS_CONV_2D,
    ANEURALNETWORKS_FULLY_CONNECTED, ANEURALNETWORKS_BATCH_MATMUL,
    ANEURALNETWORKS_SOFTMAX, ANEURALNETWORKS_RESHAPE, ANEURALNETWORKS_TRANSPOSE,
    ANEURALNETWORKS_LOGISTIC
};
constexpr int types[] = {ANEURALNETWORKS_TENSOR_FLOAT32, ANEURALNETWORKS_TENSOR_FLOAT16,
                         ANEURALNETWORKS_TENSOR_QUANT8_ASYMM_SIGNED};

double ms() {
    timespec t{};
    clock_gettime(CLOCK_MONOTONIC, &t);
    return 1000.0 * t.tv_sec + t.tv_nsec / 1e6;
}

struct Tensor {
    alignas(16) unsigned char bytes[64]{};
    void put(int i, int fmt, float v) {
        if (fmt == 0) memcpy(bytes + 4*i, &v, 4);
        if (fmt == 1) {
            _Float16 h = v;
            memcpy(bytes + 2*i, &h, 2);
        }
        if (fmt == 2) {
            int8_t q = lroundf(v * 8);
            memcpy(bytes + i, &q, 1);
        }
    }
    float get(int i, int fmt, float scale, int zero) const {
        if (fmt == 0) {
            float v;
            memcpy(&v, bytes + 4*i, 4);
            return v;
        }
        if (fmt == 1) {
            _Float16 h;
            memcpy(&h, bytes + 2*i, 2);
            return h;
        }
        int8_t q;
        memcpy(&q, bytes + i, 1);
        return (q - zero) * scale;
    }
};

// The 16 values are four rows of four channels, or four NHWC pixels.
float x(int i) { return ((i * 7 + 3) % 17 - 8) / 8.f; }
float w(int i) { return ((i * 3 + 1) % 11 - 5) / 8.f; }
float reference(int op, int i) {
    int row = i / 4, col = i % 4;
    float sum = 0;
    switch (op) {
        case ANEURALNETWORKS_ADD: return x(i) + w(i);
        case ANEURALNETWORKS_MUL: return x(i) * w(i);
        case ANEURALNETWORKS_RESHAPE: return x(i);
        case ANEURALNETWORKS_TRANSPOSE: return x(col*4 + row);
        case ANEURALNETWORKS_LOGISTIC: return 1.f / (1.f + expf(-x(i)));
        case ANEURALNETWORKS_SOFTMAX:
            for (int k = 0; k < 4; ++k) sum += expf(x(row*4+k));
            return expf(x(i)) / sum;
        default:
            for (int k = 0; k < 4; ++k)
                sum += x(row*4+k) * w(op == ANEURALNETWORKS_BATCH_MATMUL ? k*4+col : col*4+k);
            return sum;
    }
}

struct Graph {
    ANeuralNetworksModel* model = nullptr;
    ANeuralNetworksCompilation* compilation = nullptr;
    ANeuralNetworksExecution* exec = nullptr;
    ~Graph() {
        if (exec) ANeuralNetworksExecution_free(exec);
        if (compilation) ANeuralNetworksCompilation_free(compilation);
        if (model) ANeuralNetworksModel_free(model);
    }
    uint32_t ids[12]{}, count = 0;
    int error = 0;
    using Shape = std::initializer_list<uint32_t>;
    void add(int type, Shape dims, float scale = 0, int zero = 0,
             const void* value = nullptr, size_t size = 0) {
        if (error) return;
        ANeuralNetworksOperandType desc{type, uint32_t(dims.size()),
            dims.size() ? dims.begin() : nullptr, scale, zero};
        error = ANeuralNetworksModel_addOperand(model, &desc);
        if (!error && value) error = ANeuralNetworksModel_setOperandValue(model, count, value, size);
        ids[count] = count;
        ++count;
    }
    void scalar(int32_t v) { add(ANEURALNETWORKS_INT32, {}, 0, 0, &v, sizeof(v)); }
};

#define CHECK(stage, call) do { int rc = (call); if (rc) { \
    snprintf(msg, 256, "ERROR %s rc=%d", stage, rc); return; } } while (0)

void run(const ANeuralNetworksDevice* device, int op, int fmt, char* msg) {
    Graph g;
    CHECK("model", ANeuralNetworksModel_create(&g.model));
    const bool quant = fmt == 2;
    const int type = types[fmt];
    const size_t size = 64 >> fmt;
    const float scale = quant ? 0.125f : 0;
    const bool prob = op == ANEURALNETWORKS_SOFTMAX || op == ANEURALNETWORKS_LOGISTIC;
    const float outScale = !quant ? 0 : prob ? 1.f/256 :
        (op == ANEURALNETWORKS_RESHAPE || op == ANEURALNETWORKS_TRANSPOSE) ? scale : 1.f/16;
    const int zero = quant && prob ? -128 : 0;
    Tensor input, weight, output;
    for (int i = 0; i < 16; ++i) {
        input.put(i, fmt, x(i));
        weight.put(i, fmt, w(i));
    }
    Graph::Shape matrix{4,4}, image{1,2,2,4}, batch{1,4,4};
    const auto shape = op == ANEURALNETWORKS_CONV_2D ? image :
        op == ANEURALNETWORKS_BATCH_MATMUL ? batch : matrix;
    g.add(type, shape, scale);
    if (op == ANEURALNETWORKS_ADD || op == ANEURALNETWORKS_MUL ||
        op == ANEURALNETWORKS_BATCH_MATMUL) {
        g.add(type, shape, scale, 0, weight.bytes, size);
        if (op == ANEURALNETWORKS_BATCH_MATMUL) {
            bool transpose = false;
            g.add(ANEURALNETWORKS_BOOL, {}, 0, 0, &transpose, sizeof(bool));
            g.add(ANEURALNETWORKS_BOOL, {}, 0, 0, &transpose, sizeof(bool));
        } else g.scalar(ANEURALNETWORKS_FUSED_NONE);
    } else if (op == ANEURALNETWORKS_CONV_2D || op == ANEURALNETWORKS_FULLY_CONNECTED) {
        Graph::Shape filter{4,1,1,4};
        bool conv = op == ANEURALNETWORKS_CONV_2D;
        g.add(type, conv ? filter : matrix, scale, 0, weight.bytes, size);
        int32_t bias[4]{};
        g.add(quant ? ANEURALNETWORKS_TENSOR_INT32 : type, {4}, scale*scale, 0,
              bias, fmt == 1 ? 8 : 16);
        if (conv) {
            g.scalar(ANEURALNETWORKS_PADDING_VALID);
            g.scalar(1);
            g.scalar(1);
        }
        g.scalar(ANEURALNETWORKS_FUSED_NONE);
    } else if (op == ANEURALNETWORKS_SOFTMAX) {
        float beta = 1;
        _Float16 half = 1;
        if (fmt == 1) g.add(ANEURALNETWORKS_FLOAT16, {}, 0, 0, &half, 2);
        else g.add(ANEURALNETWORKS_FLOAT32, {}, 0, 0, &beta, 4);
    } else if (op == ANEURALNETWORKS_RESHAPE || op == ANEURALNETWORKS_TRANSPOSE) {
        int32_t dims[] = {1,0};
        if (op == ANEURALNETWORKS_RESHAPE) { dims[0] = 2; dims[1] = 8; }
        g.add(ANEURALNETWORKS_TENSOR_INT32, {2}, 0, 0, dims, sizeof(dims));
    }
    uint32_t out = g.count;
    Graph::Shape reshaped{2,8};
    g.add(type, op == ANEURALNETWORKS_RESHAPE ? reshaped : shape, outScale, zero);
    CHECK("operand", g.error);
    CHECK("operation", ANeuralNetworksModel_addOperation(g.model, op, out, g.ids, 1, &out));
    CHECK("io", ANeuralNetworksModel_identifyInputsAndOutputs(g.model, 1, g.ids, 1, &out));
    CHECK("finish", ANeuralNetworksModel_finish(g.model));
    bool supported = false;
    CHECK("query", ANeuralNetworksModel_getSupportedOperationsForDevices(g.model, &device, 1, &supported));
    if (!supported) { strcpy(msg, "UNSUPPORTED"); return; }
    double start = ms();
    CHECK("create", ANeuralNetworksCompilation_createForDevices(g.model, &device, 1, &g.compilation));
    CHECK("compile", ANeuralNetworksCompilation_finish(g.compilation));
    double compile = ms()-start, first = 0, total = 0, maxError = 0;
    for (int n = 0; n < 6; ++n) {
        CHECK("execution", ANeuralNetworksExecution_create(g.compilation, &g.exec));
        memset(output.bytes, 0xff, size);
        CHECK("input", ANeuralNetworksExecution_setInput(g.exec, 0, nullptr, input.bytes, size));
        CHECK("output", ANeuralNetworksExecution_setOutput(g.exec, 0, nullptr, output.bytes, size));
        start = ms();
        CHECK("compute", ANeuralNetworksExecution_compute(g.exec));
        double elapsed = ms()-start;
        if (n == 0) first = elapsed; else total += elapsed;
        ANeuralNetworksExecution_free(g.exec);
        g.exec = nullptr;
        for (int i = 0; i < 16; ++i) {
            float actual = output.get(i, fmt, outScale, zero);
            float expected = reference(op, i);
            float diff = fabsf(actual - expected);
            if (!std::isfinite(actual) || diff > (quant ? outScale*1.01f : fmt ? .005f : .0001f)) {
                snprintf(msg, 256, "MISMATCH run=%d idx=%d got=%.6g expected=%.6g", n+1,i,actual,expected);
                return;
            }
            if (diff > maxError) maxError = diff;
        }
    }
    snprintf(msg, 256, "PASS compile=%.3f first=%.3f avg5=%.3f ms maxErr=%.5g", compile,first,total/5,maxError);
}
} // namespace

extern "C" JNIEXPORT jstring JNICALL
Java_io_villager1314_phecdaflow_Probe_test(JNIEnv* env, jobject, jstring target, jint op, jint fmt) {
    if (op < 0 || op >= 9 || fmt < 0 || fmt >= 3) return env->NewStringUTF("ERROR invalid case");
    const char* wanted = env->GetStringUTFChars(target, nullptr);
    if (!wanted) return nullptr;
    uint32_t count = 0;
    char msg[256] = "ERROR accelerator unavailable";
    int rc = ANeuralNetworks_getDeviceCount(&count);
    if (rc) snprintf(msg, sizeof(msg), "ERROR enumeration rc=%d", rc);
    for (uint32_t i = 0; !rc && i < count; ++i) {
        ANeuralNetworksDevice* d = nullptr;
        const char* name = nullptr;
        int32_t type = 0;
        if (ANeuralNetworks_getDevice(i, &d) || !d || ANeuralNetworksDevice_getType(d, &type) ||
            type != ANEURALNETWORKS_DEVICE_ACCELERATOR || ANeuralNetworksDevice_getName(d, &name) ||
            !name || strcmp(wanted, name)) continue;
        run(d, ops[op], fmt, msg);
        break;
    }
    env->ReleaseStringUTFChars(target, wanted);
    return env->NewStringUTF(msg);
}
