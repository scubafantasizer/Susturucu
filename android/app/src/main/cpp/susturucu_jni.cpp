// susturucu_jni.cpp — JNI bridge
// ---------------------------------------------------------------------------
// Exposes the OboeEngine to Kotlin/Java via JNI.
// Called from MainActivity.kt and the Flutter MethodChannel handler.
// ---------------------------------------------------------------------------

#include <jni.h>
#include <memory>
#include <android/log.h>
#include "oboe_engine.h"

#define TAG "Susturucu/JNI"

static std::unique_ptr<OboeEngine> g_engine;

extern "C" {

JNIEXPORT jboolean JNICALL
Java_com_scubafantasizer_susturucu_AudioEngine_nativeStart(JNIEnv*, jobject) {
    if (!g_engine) {
        g_engine = std::make_unique<OboeEngine>();
    }
    bool ok = g_engine->start();
    __android_log_print(ANDROID_LOG_INFO, TAG, "Engine start: %s", ok ? "OK" : "FAILED");
    return (jboolean)ok;
}

JNIEXPORT void JNICALL
Java_com_scubafantasizer_susturucu_AudioEngine_nativeStop(JNIEnv*, jobject) {
    if (g_engine) {
        g_engine->stop();
        g_engine.reset();
    }
}

JNIEXPORT void JNICALL
Java_com_scubafantasizer_susturucu_AudioEngine_nativeSetEnabled(JNIEnv*, jobject, jboolean enabled) {
    if (g_engine) g_engine->setEnabled((bool)enabled);
}

JNIEXPORT jboolean JNICALL
Java_com_scubafantasizer_susturucu_AudioEngine_nativeIsEnabled(JNIEnv*, jobject) {
    return g_engine ? (jboolean)g_engine->isEnabled() : JNI_FALSE;
}

JNIEXPORT jboolean JNICALL
Java_com_scubafantasizer_susturucu_AudioEngine_nativeStartCalibration(JNIEnv*, jobject) {
    if (!g_engine) return JNI_FALSE;
    return (jboolean)g_engine->startCalibration();
}

// Returns: 0=Idle, 1=Playing, 2=Correlating, 3=Done, 4=Failed
JNIEXPORT jint JNICALL
Java_com_scubafantasizer_susturucu_AudioEngine_nativeCalibrationState(JNIEnv*, jobject) {
    if (!g_engine) return 0;
    return (jint)g_engine->calibrationState();
}

JNIEXPORT jint JNICALL
Java_com_scubafantasizer_susturucu_AudioEngine_nativeCalibrationDelaySamples(JNIEnv*, jobject) {
    if (!g_engine) return 0;
    return (jint)g_engine->calibrationDelaySamples();
}

} // extern "C"
