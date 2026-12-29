// Connects RtcSession.java to tailrtc.
//
// tailrtc calls back on its own I/O thread. RtcSession.java only hands these calls on to another thread,
// because nativeDestroy() waits for the I/O thread and must never run on it.

#include "tailrtc.h"

#include <android/log.h>
#include <jni.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

#define MAX_HOST_IPS 8
#define ANSWER_CAP 16384
#define MAX_MESSAGE 65536

typedef struct {
    tailrtc_t *rtc;
    jobject java;
} session_t;

static JavaVM *g_vm;
static pthread_key_t g_attached;
static jmethodID g_on_connected, g_on_disconnected, g_on_keyframe, g_on_bitrate, g_on_open, g_on_message;

static void detach_thread(void *value) {
    (void)value;
    (*g_vm)->DetachCurrentThread(g_vm);
}

// The I/O thread belongs to tailrtc, so Java learns about it on the first call.
static JNIEnv *thread_env(void) {
    JNIEnv *env = NULL;
    if ((*g_vm)->GetEnv(g_vm, (void **)&env, JNI_VERSION_1_6) == JNI_OK) return env;
    JavaVMAttachArgs args = {JNI_VERSION_1_6, "tailrtc", NULL};
    if ((*g_vm)->AttachCurrentThread(g_vm, &env, &args) != JNI_OK) return NULL;
    pthread_setspecific(g_attached, env);
    return env;
}

static void clear_exception(JNIEnv *env) {
    if (!(*env)->ExceptionCheck(env)) return;
    (*env)->ExceptionDescribe(env);
    (*env)->ExceptionClear(env);
}

static void call_void(session_t *s, jmethodID method) {
    JNIEnv *env = thread_env();
    if (!env) return;
    (*env)->CallVoidMethod(env, s->java, method);
    clear_exception(env);
}

static void on_connected(void *user) { call_void(user, g_on_connected); }
static void on_disconnected(void *user) { call_void(user, g_on_disconnected); }
static void on_request_keyframe(void *user) { call_void(user, g_on_keyframe); }

static void on_target_bitrate(void *user, uint32_t bps) {
    session_t *s = user;
    JNIEnv *env = thread_env();
    if (!env) return;
    (*env)->CallVoidMethod(env, s->java, g_on_bitrate, (jint)(bps > INT32_MAX ? INT32_MAX : bps));
    clear_exception(env);
}

static jbyteArray to_bytes(JNIEnv *env, const void *data, size_t len) {
    if (len > MAX_MESSAGE) return NULL;
    jbyteArray out = (*env)->NewByteArray(env, (jsize)len);
    if (out) (*env)->SetByteArrayRegion(env, out, 0, (jsize)len, data);
    return out;
}

static void call_bytes(session_t *s, jmethodID method, const void *data, size_t len) {
    JNIEnv *env = thread_env();
    if (!env || !data) return;
    jbyteArray bytes = to_bytes(env, data, len);
    if (bytes) {
        (*env)->CallVoidMethod(env, s->java, method, bytes);
        clear_exception(env);
        // This thread never returns to Java, so nothing else frees local references.
        (*env)->DeleteLocalRef(env, bytes);
    }
    clear_exception(env);
}

static void on_datachannel_open(void *user, const char *label) {
    if (label) call_bytes(user, g_on_open, label, strlen(label));
}

static void on_datachannel_message(void *user, const uint8_t *data, size_t len) {
    call_bytes(user, g_on_message, data, len);
}

static session_t *session_of(jlong handle) { return (session_t *)(intptr_t)handle; }

static jlong native_create(JNIEnv *env, jobject self, jint max_bps, jint min_bps) {
    session_t *s = calloc(1, sizeof(*s));
    if (!s) return 0;
    s->java = (*env)->NewGlobalRef(env, self);
    tailrtc_config_t config = {
        .user_data = s,
        .on_connected = on_connected,
        .on_disconnected = on_disconnected,
        .on_request_keyframe = on_request_keyframe,
        .on_target_bitrate = on_target_bitrate,
        .on_datachannel_open = on_datachannel_open,
        .on_datachannel_message = on_datachannel_message,
        .max_bitrate_bps = (uint32_t)max_bps,
        .min_bitrate_bps = (uint32_t)min_bps,
        .mtu = 1200,
        .tailscale_only = 0,
    };
    s->rtc = s->java ? tailrtc_create(&config) : NULL;
    if (!s->rtc) {
        if (s->java) (*env)->DeleteGlobalRef(env, s->java);
        free(s);
        return 0;
    }
    tailrtc_set_preferred_codec(s->rtc, "H264");
    return (jlong)(intptr_t)s;
}

static void native_destroy(JNIEnv *env, jclass type, jlong handle) {
    (void)type;
    session_t *s = session_of(handle);
    if (!s) return;
    tailrtc_destroy(s->rtc);
    (*env)->DeleteGlobalRef(env, s->java);
    free(s);
}

static jstring native_answer(JNIEnv *env, jclass type, jlong handle, jstring offer, jobjectArray ips) {
    (void)type;
    const char *addresses[MAX_HOST_IPS] = {0};
    jstring strings[MAX_HOST_IPS] = {0};
    jsize count = (*env)->GetArrayLength(env, ips);
    if (count > MAX_HOST_IPS) count = MAX_HOST_IPS;
    size_t used = 0;
    for (jsize i = 0; i < count; i++) {
        jstring ip = (*env)->GetObjectArrayElement(env, ips, i);
        const char *text = ip ? (*env)->GetStringUTFChars(env, ip, NULL) : NULL;
        if (!text) continue;
        strings[used] = ip;
        addresses[used++] = text;
    }
    const char *sdp = (*env)->GetStringUTFChars(env, offer, NULL);
    char *answer = calloc(1, ANSWER_CAP);
    int rc = -1;
    if (sdp && answer && used > 0) {
        rc = tailrtc_handle_offer(session_of(handle)->rtc, sdp, addresses, used, answer, ANSWER_CAP);
    }
    if (rc != 0) __android_log_print(ANDROID_LOG_WARN, "TailRemote", "offer refused (%d)", rc);
    if (sdp) (*env)->ReleaseStringUTFChars(env, offer, sdp);
    for (size_t i = 0; i < used; i++) (*env)->ReleaseStringUTFChars(env, strings[i], addresses[i]);
    jstring out = rc == 0 ? (*env)->NewStringUTF(env, answer) : NULL;
    free(answer);
    return out;
}

// `frame` is an H.264 picture with start codes (Annex B) in a direct buffer.
static jint native_send_frame(JNIEnv *env, jclass type, jlong handle, jobject frame, jint offset, jint size,
                              jint rtp_time, jboolean keyframe) {
    (void)type;
    const uint8_t *data = (*env)->GetDirectBufferAddress(env, frame);
    jlong capacity = (*env)->GetDirectBufferCapacity(env, frame);
    if (!data || offset < 0 || size <= 0 || (jlong)offset + size > capacity) return -1;
    tailrtc_video_frame_t out = {
        .codec = TAILRTC_CODEC_H264,
        .data = data + offset,
        .len = (size_t)size,
        .rtp_timestamp_90khz = (uint32_t)rtp_time,
        .is_keyframe = keyframe ? 1 : 0,
    };
    return tailrtc_send_video_frame_ex(session_of(handle)->rtc, &out);
}

static jint native_send(JNIEnv *env, jclass type, jlong handle, jbyteArray message, jboolean binary) {
    (void)type;
    jsize len = (*env)->GetArrayLength(env, message);
    jbyte *data = (*env)->GetByteArrayElements(env, message, NULL);
    if (!data) return -1;
    tailrtc_t *rtc = session_of(handle)->rtc;
    int rc = binary ? tailrtc_send_datachannel_binary(rtc, (const uint8_t *)data, (size_t)len)
                    : tailrtc_send_datachannel(rtc, (const char *)data, (size_t)len);
    (*env)->ReleaseByteArrayElements(env, message, data, JNI_ABORT);
    return rc;
}

static jint native_send_audio(JNIEnv *env, jclass type, jlong handle, jbyteArray packet, jint rtp_time) {
    (void)type;
    jsize len = (*env)->GetArrayLength(env, packet);
    if (len <= 0 || len > 1200) return -1;
    jbyte *data = (*env)->GetByteArrayElements(env, packet, NULL);
    if (!data) return -1;
    int rc = tailrtc_send_audio_packet(session_of(handle)->rtc, (const uint8_t *)data, (size_t)len,
                                       (uint32_t)rtp_time);
    (*env)->ReleaseByteArrayElements(env, packet, data, JNI_ABORT);
    return rc;
}

static void native_set_max_bitrate(JNIEnv *env, jclass type, jlong handle, jint min_bps, jint max_bps) {
    (void)env;
    (void)type;
    tailrtc_set_bitrate_limits(session_of(handle)->rtc, (uint32_t)min_bps, (uint32_t)max_bps);
}

static jstring native_profile(JNIEnv *env, jclass type, jlong handle) {
    (void)type;
    tailrtc_stats_t stats;
    memset(&stats, 0, sizeof(stats));
    tailrtc_get_stats(session_of(handle)->rtc, &stats);
    return (*env)->NewStringUTF(env, stats.negotiated_profile_level_id);
}

static const JNINativeMethod k_methods[] = {
    {"nativeCreate", "(II)J", (void *)native_create},
    {"nativeDestroy", "(J)V", (void *)native_destroy},
    {"nativeAnswer", "(JLjava/lang/String;[Ljava/lang/String;)Ljava/lang/String;", (void *)native_answer},
    {"nativeSendFrame", "(JLjava/nio/ByteBuffer;IIIZ)I", (void *)native_send_frame},
    {"nativeSend", "(J[BZ)I", (void *)native_send},
    {"nativeSendAudio", "(J[BI)I", (void *)native_send_audio},
    {"nativeSetBitrateLimits", "(JII)V", (void *)native_set_max_bitrate},
    {"nativeProfile", "(J)Ljava/lang/String;", (void *)native_profile},
};

JNIEXPORT jint JNI_OnLoad(JavaVM *vm, void *reserved) {
    (void)reserved;
    JNIEnv *env = NULL;
    g_vm = vm;
    if ((*vm)->GetEnv(vm, (void **)&env, JNI_VERSION_1_6) != JNI_OK) return JNI_ERR;
    if (pthread_key_create(&g_attached, detach_thread) != 0) return JNI_ERR;
    jclass type = (*env)->FindClass(env, "com/tailremote/viewer/RtcSession");
    if (!type) return JNI_ERR;
    g_on_connected = (*env)->GetMethodID(env, type, "onConnected", "()V");
    g_on_disconnected = (*env)->GetMethodID(env, type, "onDisconnected", "()V");
    g_on_keyframe = (*env)->GetMethodID(env, type, "onKeyframeWanted", "()V");
    g_on_bitrate = (*env)->GetMethodID(env, type, "onTargetBitrate", "(I)V");
    g_on_open = (*env)->GetMethodID(env, type, "onChannelOpen", "([B)V");
    g_on_message = (*env)->GetMethodID(env, type, "onMessage", "([B)V");
    if ((*env)->ExceptionCheck(env)) return JNI_ERR;
    if ((*env)->RegisterNatives(env, type, k_methods, sizeof(k_methods) / sizeof(k_methods[0])) != 0) return JNI_ERR;
    return JNI_VERSION_1_6;
}
