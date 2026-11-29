/* ============================================================
 * tomlc17_dyn.c - dlopen 模拟链接：tomlc17 (C17/C99)
 * ------------------------------------------------------------
 * 纯手写封装，逐条对照 tomlc17.h 的 12 个公开函数。
 * toml_table_find 是 static inline，不封装。
 *
 * 编译期需要 tomlc17.h；链接期不需要 tomlc17，仅需 -ldl。
 * 上游默认只安装 libtomlc17.a；本封装要求调用方提供共享库。
 * 加载顺序：显式路径 > TOMLC17_DYN_LIB > LD_LIBRARY_PATH > soname >
 *           .so > Nix > 平台默认；成功后不卸载。
 * ============================================================ */

#if defined(__GNUC__)
#pragma GCC diagnostic ignored "-Wcast-function-type"
#endif

#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <errno.h>
#include <unistd.h>

#include <tomlc17.h>

/* ---------- 平台适配层 ---------- */
#ifdef _WIN32
 #include <windows.h>
 typedef HMODULE tomlc17_lib_handle_t;
 static tomlc17_lib_handle_t tomlc17_load_lib(const char *path) { return LoadLibraryA(path); }
 static void *tomlc17_get_sym(tomlc17_lib_handle_t h, const char *name) { return (void *)GetProcAddress(h, name); }
 static void tomlc17_free_lib(tomlc17_lib_handle_t h) { if (h) FreeLibrary(h); }
 static const char *tomlc17_lib_error(void) { return "LoadLibrary failed"; }
 #define TOMLC17_PATH_SEP ';'
#else
 #include <dlfcn.h>
 typedef void *tomlc17_lib_handle_t;
 static tomlc17_lib_handle_t tomlc17_load_lib(const char *path) { return dlopen(path, RTLD_LAZY | RTLD_LOCAL); }
 static void *tomlc17_get_sym(tomlc17_lib_handle_t h, const char *name) { return dlsym(h, name); }
 static void tomlc17_free_lib(tomlc17_lib_handle_t h) { if (h) dlclose(h); }
 static const char *tomlc17_lib_error(void) { return dlerror(); }
 #define TOMLC17_PATH_SEP ':'
#endif

/* ============================================================
 * 动态加载（多候选路径）
 * ============================================================ */
static tomlc17_lib_handle_t tomlc17_handle = NULL;
static int tomlc17_init_state = 0;

static void *tomlc17_sym(const char *name) {
    return tomlc17_handle ? tomlc17_get_sym(tomlc17_handle, name) : NULL;
}

static int tomlc17_do_load(const char *library_path) {
    static char bufs[96][1024];
    const char *candidates[96];
#ifdef __APPLE__
    const char *so_soname = "libtomlc17.0.dylib";
    const char *so_alt = "libtomlc17.dylib";
    const char *so_plain = "libtomlc17.dylib";
#elif defined(_WIN32)
    const char *so_soname = "tomlc17.dll";
    const char *so_alt = "libtomlc17.dll";
    const char *so_plain = "tomlc17.dll";
#else
    const char *so_soname = "libtomlc17.so.0";
    const char *so_alt = "libtomlc17.so";
    const char *so_plain = "libtomlc17.so";
#endif
    int n = 0, i;
    int res = -1;

    if (tomlc17_handle) return 0;

    if (library_path && *library_path) {
        snprintf(bufs[n], sizeof bufs[0], "%s", library_path);
        candidates[n] = bufs[n]; n++;
    }
    {
        const char *e = getenv("TOMLC17_DYN_LIB");
        if (e && *e) {
            snprintf(bufs[n], sizeof bufs[0], "%s", e);
            candidates[n] = bufs[n]; n++;
        }
    }
    {
#ifdef _WIN32
        const char *env_path = getenv("PATH");
#elif defined(__APPLE__)
        const char *env_path = getenv("DYLD_LIBRARY_PATH");
#else
        const char *env_path = getenv("LD_LIBRARY_PATH");
#endif
        if (env_path && *env_path) {
            char *copy = strdup(env_path);
            if (copy) {
                char *q = copy;
                while (q && *q && n < 80) {
                    char *sep = strchr(q, TOMLC17_PATH_SEP);
                    if (sep) *sep = 0;
                    if (*q) {
                        snprintf(bufs[n], sizeof bufs[0], "%s/%s", q, so_soname);
                        candidates[n] = bufs[n]; n++;
                        snprintf(bufs[n], sizeof bufs[0], "%s/%s", q, so_alt);
                        candidates[n] = bufs[n]; n++;
                        snprintf(bufs[n], sizeof bufs[0], "%s/%s", q, so_plain);
                        candidates[n] = bufs[n]; n++;
                    }
                    q = sep ? sep + 1 : NULL;
                }
                free(copy);
            }
        }
    }
    candidates[n++] = so_soname;
    candidates[n++] = so_alt;
    candidates[n++] = so_plain;
#ifndef _WIN32
    {
        const char *home = getenv("HOME");
        if (home && *home) {
            snprintf(bufs[n], sizeof bufs[0], "%s/.nix-profile/lib/%s", home, so_soname);
            candidates[n] = bufs[n]; n++;
        }
        snprintf(bufs[n], sizeof bufs[0], "/nix/var/nix/profiles/default/lib/%s", so_soname);
        candidates[n] = bufs[n]; n++;
    }
#endif
#ifdef __APPLE__
    candidates[n++] = "/opt/homebrew/lib/libtomlc17.0.dylib";
    candidates[n++] = "/opt/homebrew/lib/libtomlc17.dylib";
    candidates[n++] = "/usr/local/lib/libtomlc17.0.dylib";
    candidates[n++] = "/usr/local/lib/libtomlc17.dylib";
#elif defined(_WIN32)
    candidates[n++] = "tomlc17.dll";
    candidates[n++] = "libtomlc17.dll";
#else
    snprintf(bufs[n], sizeof bufs[0], "/usr/local/lib/%s", so_soname);
    candidates[n] = bufs[n]; n++;
    snprintf(bufs[n], sizeof bufs[0], "/usr/lib/%s", so_soname);
    candidates[n] = bufs[n]; n++;
#endif

    for (i = 0; i < n; i++) {
        tomlc17_handle = tomlc17_load_lib(candidates[i]);
        if (tomlc17_handle) { res = i; break; }
    }
    if (!tomlc17_handle || !tomlc17_sym("toml_parse")) {
        fprintf(stderr, "tomlc17_dyn: cannot load tomlc17 (%s)\n", tomlc17_lib_error());
        if (tomlc17_handle) { tomlc17_free_lib(tomlc17_handle); tomlc17_handle = NULL; }
        return -1;
    }
    fprintf(stderr, "tomlc17_dyn: loaded %d %s\n", res, candidates[res]);
    return 0;
}

int tomlc17_libok(void) {
    if (tomlc17_init_state == 0)
        tomlc17_init_state = (tomlc17_do_load(NULL) == 0) ? 1 : -1;
    return (tomlc17_init_state == 1 && tomlc17_handle != NULL) ? 1 : 0;
}

int tomlc17_dyn_init(const char *library_path) {
    if (tomlc17_do_load(library_path) == 0) {
        tomlc17_init_state = 1;
        return 0;
    }
    if (tomlc17_init_state == 0) tomlc17_init_state = -1;
    return -1;
}

void tomlc17_dyn_cleanup(void) {
    if (tomlc17_handle) { tomlc17_free_lib(tomlc17_handle); tomlc17_handle = NULL; }
    tomlc17_init_state = 0;
}

int tomlc17_dyn_has_symbol(const char *name) {
    if (!tomlc17_libok()) return 0;
    return tomlc17_sym(name) != NULL;
}

/* ============================================================
 * WRAP 宏（支持结构体返回值）
 * ============================================================ */
#define TOMLC17_WRAP_RET(ret, name, params, args, fallback)                            \
ret name params {                                                              \
    static ret (*fn) params = NULL;                                            \
    if (!fn) {                                                                 \
        if (!tomlc17_libok()) return fallback;                                 \
        *(void **)(&fn) = tomlc17_sym(#name);                                  \
        if (!fn) {                                                             \
            fprintf(stderr, "tomlc17_dyn: dlsym failed: %s\n", #name);         \
            return fallback;                                                   \
        }                                                                      \
    }                                                                          \
    return fn args;                                                            \
}
#define TOMLC17_WRAP_VOID(name, params, args)                                          \
void name params {                                                             \
    static void (*fn) params = NULL;                                           \
    if (!fn) {                                                                 \
        if (!tomlc17_libok()) return;                                          \
        *(void **)(&fn) = tomlc17_sym(#name);                                  \
        if (!fn) {                                                             \
            fprintf(stderr, "tomlc17_dyn: dlsym failed: %s\n", #name);         \
            return;                                                            \
        }                                                                      \
    }                                                                          \
    fn args;                                                                   \
}

/* ============================================================
 * 公开 API 封装（函数名保持 tomlc17 原生名称）
 * ============================================================ */
TOMLC17_WRAP_RET(toml_result_t, toml_parse,
    (const char *src, int len), (src, len), (toml_result_t){0})
TOMLC17_WRAP_RET(toml_result_t, toml_parse_named,
    (const char *src, int len, const char *name), (src, len, name),
    (toml_result_t){0})
TOMLC17_WRAP_RET(toml_result_t, toml_parse_file,
    (FILE *fp), (fp), (toml_result_t){0})
TOMLC17_WRAP_RET(toml_result_t, toml_parse_file_named,
    (FILE *fp, const char *name), (fp, name), (toml_result_t){0})
TOMLC17_WRAP_RET(toml_result_t, toml_parse_file_ex,
    (const char *fname), (fname), (toml_result_t){0})
TOMLC17_WRAP_VOID(toml_free, (toml_result_t result), (result))

TOMLC17_WRAP_RET(toml_datum_t, toml_get,
    (toml_datum_t table, const char *key), (table, key), (toml_datum_t){0})
TOMLC17_WRAP_RET(toml_datum_t, toml_seek,
    (toml_datum_t table, const char *multipart_key), (table, multipart_key),
    (toml_datum_t){0})

TOMLC17_WRAP_RET(toml_result_t, toml_merge,
    (const toml_result_t *r1, const toml_result_t *r2), (r1, r2),
    (toml_result_t){0})
TOMLC17_WRAP_RET(bool, toml_equiv,
    (const toml_result_t *r1, const toml_result_t *r2), (r1, r2), false)

TOMLC17_WRAP_RET(toml_option_t, toml_default_option, (void), (),
    (toml_option_t){0})
TOMLC17_WRAP_VOID(toml_set_option, (toml_option_t opt), (opt))
