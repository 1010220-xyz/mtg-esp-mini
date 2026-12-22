/* Connects Core.java to app_core.cpp. */
#include <jni.h>
#include "app_core.h"

static std::string str(JNIEnv *env, jstring s)
{
    if (!s) return "";
    const char *c = env->GetStringUTFChars(s, nullptr);
    std::string o = c ? c : "";
    if (c) env->ReleaseStringUTFChars(s, c);
    return o;
}

extern "C" JNIEXPORT jint JNICALL Java_xyz_mtgesp_mini_Core_start(JNIEnv *env, jclass, jstring dir, jint port)
{
    return app_start(str(env, dir), port);
}

extern "C" JNIEXPORT void JNICALL Java_xyz_mtgesp_mini_Core_stop(JNIEnv *, jclass) { app_stop(); }

extern "C" JNIEXPORT void JNICALL Java_xyz_mtgesp_mini_Core_setNet(JNIEnv *env, jclass, jstring ssid, jstring pass, jstring ip)
{
    app_set_net(str(env, ssid), str(env, pass), str(env, ip));
}
