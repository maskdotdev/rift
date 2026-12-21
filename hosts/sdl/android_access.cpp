#include "android_access.hpp"
#include "access_inbox.hpp"
#include <SDL3/SDL_system.h>
#include <jni.h>
#include <rift/agent.hpp>

namespace {
// SDL has one Android activity. Never store a pointer to it or the game in
// Java. Old activity callbacks are rejected even after recreation.
rift::sdl::AccessInbox inbox;

jbyteArray utf8(JNIEnv* env, std::string_view text) {
    // NewStringUTF expects modified UTF-8, which would damage non-BMP labels.
    const auto n = jsize(text.size());
    auto data = env->NewByteArray(n);
    if (data && n) {
        env->SetByteArrayRegion(data, 0, n, reinterpret_cast<const jbyte*>(text.data()));
    }
    return data;
}

bool send(uint32_t token, std::string_view frame, const char* message) {
    auto* env = static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
    if (!env || env->PushLocalFrame(6) < 0) {
        return false;
    }
    const auto activity = static_cast<jobject>(SDL_GetAndroidActivity());
    const auto type = activity ? env->GetObjectClass(activity) : nullptr;
    const auto method = type ? env->GetMethodID(type, "riftAccessibility", "(I[B[B)V") : nullptr;
    bool sent = false;
    if (method) {
        const auto data = utf8(env, frame);
        const auto status = data && !env->ExceptionCheck() ? utf8(env, message) : nullptr;
        if (status && !env->ExceptionCheck()) {
            env->CallVoidMethod(activity, method, jint(token), data, status);
            sent = !env->ExceptionCheck();
        }
    }
    if (env->ExceptionCheck()) {
        env->ExceptionClear();
    }
    env->PopLocalFrame(nullptr);
    return sent;
}
} // namespace

extern "C" JNIEXPORT jboolean JNICALL Java_dev_rift_host_RiftActivity_riftAction(JNIEnv*, jclass,
                                                                                 jint token, jint index,
                                                                                 jboolean press) {
    return inbox.post(uint32_t(token), size_t(index), bool(press)) ? JNI_TRUE : JNI_FALSE;
}

namespace rift::sdl {
void AndroidAccess::cancel() {
    inbox.cancel();
    last_focus_ = {};
}
void AndroidAccess::receive(host::AccessibleControls& access, const Ui& ui) {
    if (const auto request = inbox.take()) {
        (void)access.request(ui, access.generation(), request.index, request.press);
    }
}
void AndroidAccess::publish(const Ui& ui, float scale, const char* status, bool changed,
                            bool feedback) {
    if (ui.recording() || ui.error() != Error::ok || ui.pointer_active()) {
        return;
    }
    const auto focus = ui.navigation() ? ui.focused() : Name{};
    if (changed || !inbox.active()) {
        token_ = inbox.publish();
    } else if (!feedback && focus == last_focus_) {
        return;
    }
    static std::array<char, agent::snapshot_bytes> storage{};
    const auto data = agent::inspect(ui, scale, storage);
    if (data.empty() || !send(token_, data, status)) {
        cancel();
        return;
    }
    last_focus_ = focus;
}
} // namespace rift::sdl
