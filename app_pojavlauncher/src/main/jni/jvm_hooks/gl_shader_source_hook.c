//
// Amethyst::Dras: join GLSL line continuations before the renderer sees a shader.
//
// A backslash at the end of a line continues it (GLSL 4.20+), but desktop drivers also accept it in "#version 150/330"
// shaders, so server resource packs ship them (e.g. FantasyBlock's text effects: "#define TEXT_EFFECT(COLOR) \").
// MobileGlues then hands the untranslated source to the GLES compiler ("Invalid #version"), Krypton Wrapper fails with
// "wrong operand types", the pack reload fails and the client disconnects. Joining the lines is what the preprocessor
// would do anyway, so it is safe for every renderer.
//

#include "jvm_hooks.h"

#include <dlfcn.h>
#include <stdlib.h>
#include <string.h>

#define TAG __FILE_NAME__
#include <log.h>

typedef void (*shader_source_t)(unsigned int shader, int count, const char *const *strings, const int *lengths);
typedef void *(*get_proc_address_t)(const char *name);

static shader_source_t real_shader_source;
static shader_source_t real_shader_source_arb;
static get_proc_address_t real_glx_get_proc_address;
static get_proc_address_t real_glx_get_proc_address_arb;
static get_proc_address_t real_egl_get_proc_address;

// Returns a malloc'd copy of the shader without line continuations, or NULL if it has none.
static char *join_continuations(int count, const char *const *strings, const int *lengths) {
    size_t total = 0;
    for (int i = 0; i < count; i++) {
        if (strings[i] == NULL) continue;
        total += (lengths != NULL && lengths[i] >= 0) ? (size_t) lengths[i] : strlen(strings[i]);
    }
    char *joined = malloc(total + 1);
    if (joined == NULL) return NULL;
    size_t pos = 0;
    for (int i = 0; i < count; i++) {
        if (strings[i] == NULL) continue;
        size_t len = (lengths != NULL && lengths[i] >= 0) ? (size_t) lengths[i] : strlen(strings[i]);
        memcpy(joined + pos, strings[i], len);
        pos += len;
    }
    joined[pos] = '\0';

    size_t out = 0;
    int found = 0;
    for (size_t in = 0; in < pos; in++) {
        if (joined[in] == '\\') {
            size_t next = in + 1;
            if (next < pos && joined[next] == '\r') next++;
            if (next < pos && joined[next] == '\n') {
                in = next;
                found = 1;
                continue;
            }
        }
        joined[out++] = joined[in];
    }
    joined[out] = '\0';
    if (!found) {
        free(joined);
        return NULL;
    }
    return joined;
}

static void call_shader_source(shader_source_t real, unsigned int shader, int count, const char *const *strings,
                               const int *lengths) {
    char *joined = join_continuations(count, strings, lengths);
    if (joined == NULL) {
        real(shader, count, strings, lengths);
        return;
    }
    LOGI("Joined GLSL line continuations in shader %u", shader);
    const char *one[1] = {joined};
    real(shader, 1, one, NULL);
    free(joined);
}

static void hooked_shader_source(unsigned int shader, int count, const char *const *strings, const int *lengths) {
    call_shader_source(real_shader_source, shader, count, strings, lengths);
}

static void hooked_shader_source_arb(unsigned int shader, int count, const char *const *strings, const int *lengths) {
    call_shader_source(real_shader_source_arb, shader, count, strings, lengths);
}

// Swaps the shader source entry points for the hooks; any other symbol passes through.
static void *wrap_symbol(const char *name, void *address) {
    if (address == NULL || name == NULL) return address;
    if (strcmp(name, "glShaderSource") == 0) {
        real_shader_source = (shader_source_t) address;
        return (void *) hooked_shader_source;
    }
    if (strcmp(name, "glShaderSourceARB") == 0) {
        real_shader_source_arb = (shader_source_t) address;
        return (void *) hooked_shader_source_arb;
    }
    return address;
}

static void *hooked_glx_get_proc_address(const char *name) {
    return wrap_symbol(name, real_glx_get_proc_address(name));
}

static void *hooked_glx_get_proc_address_arb(const char *name) {
    return wrap_symbol(name, real_glx_get_proc_address_arb(name));
}

static void *hooked_egl_get_proc_address(const char *name) {
    return wrap_symbol(name, real_egl_get_proc_address(name));
}

static jlong ndlsym_hook(__attribute__((unused)) JNIEnv *env, __attribute__((unused)) jclass class, jlong handle,
                         jlong name_ptr) {
    const char *name = (const char *) name_ptr;
    void *address = dlsym((void *) handle, name);
    if (address == NULL || name == NULL) return (jlong) address;
    if (strcmp(name, "glXGetProcAddress") == 0) {
        real_glx_get_proc_address = (get_proc_address_t) address;
        return (jlong) hooked_glx_get_proc_address;
    }
    if (strcmp(name, "glXGetProcAddressARB") == 0) {
        real_glx_get_proc_address_arb = (get_proc_address_t) address;
        return (jlong) hooked_glx_get_proc_address_arb;
    }
    if (strcmp(name, "eglGetProcAddress") == 0) {
        real_egl_get_proc_address = (get_proc_address_t) address;
        return (jlong) hooked_egl_get_proc_address;
    }
    return (jlong) wrap_symbol(name, address);
}

/**
 * Hook LWJGL's dlsym() so the shader source entry points it resolves go through join_continuations().
 */
void installGlShaderSourceHook(JNIEnv *env) {
    LOGI("Installing LWJGL dlsym() hook for glShaderSource");
    jclass dynamicLinkLoader = (*env)->FindClass(env, "org/lwjgl/system/linux/DynamicLinkLoader");
    if (dynamicLinkLoader == NULL) {
        LOGE("Failed to find the target class");
        (*env)->ExceptionClear(env);
        return;
    }
    JNINativeMethod ndlsymMethod[] = {
            {"ndlsym", "(JJ)J", &ndlsym_hook}
    };
    if ((*env)->RegisterNatives(env, dynamicLinkLoader, ndlsymMethod, 1) != 0) {
        LOGE("Failed to register the hooked method");
        (*env)->ExceptionClear(env);
    }
}
