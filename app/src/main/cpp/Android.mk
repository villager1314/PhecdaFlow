LOCAL_PATH := $(call my-dir)

include $(CLEAR_VARS)
LOCAL_MODULE := phecda
LOCAL_SRC_FILES := probe.cpp benchmark.cpp
LOCAL_LDLIBS := -lneuralnetworks
LOCAL_LDFLAGS := -Wl,-z,max-page-size=16384
include $(BUILD_SHARED_LIBRARY)
