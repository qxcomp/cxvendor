/* ============================================================================
 * dav1d_dyn.c — dav1d 动态加载封装层（公开头文件 API 全量封装）
 *
 * 统计：导出函数 20 / 封装 19 / 跳过 1 / 数据符号 0 /
 *       static inline 0 / 函数式宏 4（沿用官方头，不 dlsym）
 * 目标库：dav1d 1.5.5（API_VERSION 7.0.0，SONAME=libdav1d.so.7）
 * 设计要点（与 rtdb/libetpan1_dyn.c / libetpan2_dyn.c 一致）：
 *   1. 单文件、无自定义 .h、无 wrapper 层；链接期不链接目标库（只 -ldl）。
 *   2. 每个封装函数首次调用时才 dlsym 并缓存；未调用的 API 不解析。
 *   3. 编译期引入官方头 <dav1d/dav1d.h> 校验强类型签名与结构布局；
 *      缺头时直接 #error；运行时校验 ABI 版本错位。
 *   4. 加载顺序：显式路径 > DAV1D_DYN_LIB > 系统 search path > soname
 *      > Nix > 平台默认路径。默认只尝试 ABI 7，不回退旧 ABI。
 *   5. 数据符号 0 个，保留空的 dav1d_dyn_sync_globals() 以对齐同族封装。
 *   6. dav1d_dyn_cleanup() 只复位状态，不 dlclose。
 *   7. 多线程首次并发调用前需先显式调用 dav1d_dyn_init(NULL)。
 *   8. 公开 API 函数名保持原样；helper / 宏统一 dav1d_dyn_ / DAV1D_DYN_ 前缀。
 *
 * 未封装的导出符号（1 个，公开头未声明，视为内部/未文档化 API）：
 *   dav1d_set_cpu_flags_mask
 * ========================================================================== */

#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stddef.h>
#include <sys/types.h>

#if defined(__has_include)
#  if __has_include(<dav1d/dav1d.h>)
#    include <dav1d/dav1d.h>
#    define DAV1D_DYN_HAVE_HEADER 1
#  endif
#endif
#ifndef DAV1D_DYN_HAVE_HEADER
#  error "dav1d_dyn.c requires dav1d <dav1d/dav1d.h> at compile time"
#endif

/* ============================================================
 * 平台适配层：统一动态库 API 与默认库名
 * ============================================================ */
#ifdef _WIN32
#  include <windows.h>
typedef HMODULE dav1d_dyn_lib_handle_t;
static dav1d_dyn_lib_handle_t dav1d_dyn_load_lib(const char *path) { return LoadLibraryA(path); }
static void *dav1d_dyn_get_sym(dav1d_dyn_lib_handle_t h, const char *name) {
    return (void *)GetProcAddress(h, name);
}
static void dav1d_dyn_free_lib(dav1d_dyn_lib_handle_t h) { if (h) FreeLibrary(h); }
static const char *dav1d_dyn_lib_error(void) { return "LoadLibrary failed"; }
#  define DAV1D_DYN_PATH_SEP ';'
#else
#  include <dlfcn.h>
typedef void *dav1d_dyn_lib_handle_t;
static dav1d_dyn_lib_handle_t dav1d_dyn_load_lib(const char *path) {
    return dlopen(path, RTLD_LAZY | RTLD_LOCAL);
}
static void *dav1d_dyn_get_sym(dav1d_dyn_lib_handle_t h, const char *name) { return dlsym(h, name); }
static void dav1d_dyn_free_lib(dav1d_dyn_lib_handle_t h) { if (h) dlclose(h); }
static const char *dav1d_dyn_lib_error(void) { return dlerror(); }
#  define DAV1D_DYN_PATH_SEP ':'
#endif

/* ============================================================
 * 全局状态
 * ============================================================ */
static dav1d_dyn_lib_handle_t dav1d_dyn_handle = NULL;
static int dav1d_dyn_init_state = 0;

#define DAV1D_DYN_MAX_CANDIDATES 64
#define DAV1D_DYN_PATH_BUF_LEN   1024
#define DAV1D_DYN_PACK(maj, min, pat) (((maj) << 16) | ((min) << 8) | (pat))

static const char *dav1d_dyn_defaults[] = {
    "libdav1d.so.7", "libdav1d.so",
    "libdav1d.7.dylib", "libdav1d.dylib",
    "dav1d.dll", "libdav1d.dll"
};

static void *dav1d_dyn_sym(const char *name) {
    return dav1d_dyn_handle ? dav1d_dyn_get_sym(dav1d_dyn_handle, name) : NULL;
}

/* 官方头的 free 回调类型，避免宏参数里的复杂函数指针语法 */
typedef void (*dav1d_dyn_free_cb)(const uint8_t *buf, void *cookie);

/* ============================================================
 * 数据符号同步（dav1d 无导出数据符号，保留空实现以对齐同族封装）
 * ============================================================ */
void dav1d_dyn_sync_globals(void) {
}

/* ============================================================
 * ABI 校验：公开结构体布局随 API 版本演进，必须防止错位
 * ============================================================ */
static int dav1d_dyn_check_abi(void) {
    unsigned int (*api_fn)(void) = NULL;
    const char *(*ver_fn)(void) = NULL;
    unsigned int runtime, compiled;

    *(void **)(&api_fn) = dav1d_dyn_get_sym(dav1d_dyn_handle, "dav1d_version_api");
    if (!api_fn) {
        fprintf(stderr, "dav1d_dyn: loaded library does not export dav1d_version_api\n");
        return -1;
    }
    *(void **)(&ver_fn) = dav1d_dyn_get_sym(dav1d_dyn_handle, "dav1d_version");

    runtime = api_fn();
    compiled = DAV1D_DYN_PACK(DAV1D_API_VERSION_MAJOR,
                              DAV1D_API_VERSION_MINOR,
                              DAV1D_API_VERSION_PATCH);
    fprintf(stderr, "dav1d_dyn: runtime %s api=0x%08x (compiled 0x%08x)\n",
            ver_fn ? ver_fn() : "?", runtime, compiled);
    if (DAV1D_API_MAJOR(runtime) != DAV1D_API_VERSION_MAJOR || runtime < compiled) {
        fprintf(stderr, "dav1d_dyn: ABI mismatch: require major %d and api >= 0x%08x\n",
                DAV1D_API_VERSION_MAJOR, compiled);
        return -1;
    }
    return 0;
}

/* ============================================================
 * 库加载
 * ============================================================ */
static int dav1d_dyn_do_load(const char *library_path) {
    if (dav1d_dyn_handle) return 0;

    static char bufs[DAV1D_DYN_MAX_CANDIDATES][DAV1D_DYN_PATH_BUF_LEN];
    const char *candidates[DAV1D_DYN_MAX_CANDIDATES];
    int n = 0, i;

    if (library_path && *library_path && n < DAV1D_DYN_MAX_CANDIDATES - 1) {
        snprintf(bufs[n], DAV1D_DYN_PATH_BUF_LEN, "%s", library_path);
        candidates[n] = bufs[n]; n++;
    }
    const char *explicit_lib = getenv("DAV1D_DYN_LIB");
    if (explicit_lib && *explicit_lib && n < DAV1D_DYN_MAX_CANDIDATES - 1) {
        snprintf(bufs[n], DAV1D_DYN_PATH_BUF_LEN, "%s", explicit_lib);
        candidates[n] = bufs[n]; n++;
    }

    const char *env_path = getenv(
#ifdef _WIN32
        "PATH"
#elif defined(__APPLE__)
        "DYLD_LIBRARY_PATH"
#else
        "LD_LIBRARY_PATH"
#endif
    );
    if (env_path && *env_path) {
        char *copy = strdup(env_path);
        if (copy) {
            char *p = copy;
            while (p && *p && n < DAV1D_DYN_MAX_CANDIDATES - 2) {
                char *sep = strchr(p, DAV1D_DYN_PATH_SEP);
                if (sep) *sep = '\0';
                if (*p) {
                    for (i = 0; i < (int)(sizeof(dav1d_dyn_defaults)/sizeof(dav1d_dyn_defaults[0])); i++) {
                        if (n >= DAV1D_DYN_MAX_CANDIDATES - 2) break;
                        snprintf(bufs[n], DAV1D_DYN_PATH_BUF_LEN, "%s/%s", p, dav1d_dyn_defaults[i]);
                        candidates[n] = bufs[n]; n++;
                    }
                }
                p = sep ? sep + 1 : NULL;
            }
            free(copy);
        }
    }

    for (i = 0; i < (int)(sizeof(dav1d_dyn_defaults)/sizeof(dav1d_dyn_defaults[0])) &&
              n < DAV1D_DYN_MAX_CANDIDATES - 1; i++) {
        candidates[n++] = dav1d_dyn_defaults[i];
    }
    const char *home = getenv("HOME");
    if (home && *home && n < DAV1D_DYN_MAX_CANDIDATES - 1) {
        snprintf(bufs[n], DAV1D_DYN_PATH_BUF_LEN, "%s/.nix-profile/lib/%s", home, dav1d_dyn_defaults[0]);
        candidates[n] = bufs[n]; n++;
    }
    if (n < DAV1D_DYN_MAX_CANDIDATES - 1) {
        snprintf(bufs[n], DAV1D_DYN_PATH_BUF_LEN, "/nix/var/nix/profiles/default/lib/%s", dav1d_dyn_defaults[0]);
        candidates[n] = bufs[n]; n++;
    }
    candidates[n] = NULL;

    for (i = 0; i < n; i++) {
        dav1d_dyn_handle = dav1d_dyn_load_lib(candidates[i]);
        if (!dav1d_dyn_handle) continue;
        if (dav1d_dyn_check_abi() != 0) {
            dav1d_dyn_free_lib(dav1d_dyn_handle);
            dav1d_dyn_handle = NULL;
            return -1;
        }
        fprintf(stderr, "dav1d_dyn: loaded %s\n", candidates[i]);
        dav1d_dyn_sync_globals();
        return 0;
    }
    fprintf(stderr, "dav1d_dyn: cannot load ABI %d library (%s)\n",
            DAV1D_API_VERSION_MAJOR, dav1d_dyn_lib_error());
    return -1;
}

int dav1d_dyn_libok(void) {
    if (dav1d_dyn_init_state == 0)
        dav1d_dyn_init_state = (dav1d_dyn_do_load(NULL) == 0) ? 1 : -1;
    return (dav1d_dyn_init_state == 1 && dav1d_dyn_handle != NULL) ? 1 : 0;
}

int dav1d_dyn_init(const char *library_path) {
    if (dav1d_dyn_do_load(library_path) == 0) {
        dav1d_dyn_init_state = 1;
        return 0;
    }
    if (dav1d_dyn_init_state == 0) dav1d_dyn_init_state = -1;
    return -1;
}

void dav1d_dyn_cleanup(void) {
    /* 不 dlclose：调用方可能仍持有 Dav1dContext / Dav1dData / Dav1dPicture。 */
    dav1d_dyn_init_state = 0;
}

int dav1d_dyn_has_symbol(const char *name) {
    if (!name || !*name) return 0;
    if (!dav1d_dyn_libok()) return 0;
    return dav1d_dyn_sym(name) != NULL;
}

/* ============================================================
 * WRAP 宏：首次调用 dlsym 并缓存；失败打印 stderr 并返回安全值
 * ============================================================ */
#define DAV1D_DYN_WRAP_RET(ret, name, params, args, fallback)                    \
ret name params {                                                         \
    static ret (*fn) params = NULL;                                       \
    if (!fn) {                                                            \
        if (!dav1d_dyn_libok()) return fallback;                            \
        *(void **)(&fn) = dav1d_dyn_sym(#name);                              \
        if (!fn) {                                                        \
            fprintf(stderr, "dav1d_dyn: dlsym failed: %s\n", #name);         \
            return fallback;                                              \
        }                                                                 \
    }                                                                     \
    return fn args;                                                       \
}

#define DAV1D_DYN_WRAP_VOID(name, params, args)                                  \
void name params {                                                        \
    static void (*fn) params = NULL;                                      \
    if (!fn) {                                                            \
        if (!dav1d_dyn_libok()) return;                                     \
        *(void **)(&fn) = dav1d_dyn_sym(#name);                              \
        if (!fn) {                                                        \
            fprintf(stderr, "dav1d_dyn: dlsym failed: %s\n", #name);         \
            return;                                                       \
        }                                                                 \
    }                                                                     \
    fn args;                                                              \
}

/* ---------- 全量函数封装（19 个） ---------- */

DAV1D_DYN_WRAP_VOID(dav1d_data_props_unref, (Dav1dDataProps * a0), (a0))
DAV1D_DYN_WRAP_VOID(dav1d_picture_unref, (Dav1dPicture * a0), (a0))
DAV1D_DYN_WRAP_RET(uint8_t *, dav1d_data_create,
                   (Dav1dData * a0, size_t a1), (a0, a1), NULL)
DAV1D_DYN_WRAP_RET(int, dav1d_data_wrap,
                   (Dav1dData * a0, const uint8_t * a1, size_t a2,
                    dav1d_dyn_free_cb a3, void * a4), (a0, a1, a2, a3, a4), 0)
DAV1D_DYN_WRAP_RET(int, dav1d_data_wrap_user_data,
                   (Dav1dData * a0, const uint8_t * a1,
                    dav1d_dyn_free_cb a2, void * a3), (a0, a1, a2, a3), 0)
DAV1D_DYN_WRAP_VOID(dav1d_data_unref, (Dav1dData * a0), (a0))
DAV1D_DYN_WRAP_RET(const char *, dav1d_version, (void), (), NULL)
DAV1D_DYN_WRAP_RET(unsigned int, dav1d_version_api, (void), (), 0)
DAV1D_DYN_WRAP_VOID(dav1d_default_settings, (Dav1dSettings * a0), (a0))
DAV1D_DYN_WRAP_RET(int, dav1d_open,
                   (Dav1dContext ** a0, const Dav1dSettings * a1), (a0, a1), 0)
DAV1D_DYN_WRAP_RET(int, dav1d_parse_sequence_header,
                   (Dav1dSequenceHeader * a0, const uint8_t * a1, const size_t a2),
                   (a0, a1, a2), 0)
DAV1D_DYN_WRAP_RET(int, dav1d_send_data, (Dav1dContext * a0, Dav1dData * a1), (a0, a1), 0)
DAV1D_DYN_WRAP_RET(int, dav1d_get_picture, (Dav1dContext * a0, Dav1dPicture * a1), (a0, a1), 0)
DAV1D_DYN_WRAP_RET(int, dav1d_apply_grain,
                   (Dav1dContext * a0, Dav1dPicture * a1, const Dav1dPicture * a2),
                   (a0, a1, a2), 0)
DAV1D_DYN_WRAP_VOID(dav1d_close, (Dav1dContext ** a0), (a0))
DAV1D_DYN_WRAP_VOID(dav1d_flush, (Dav1dContext * a0), (a0))
DAV1D_DYN_WRAP_RET(int, dav1d_get_event_flags,
                   (Dav1dContext * a0, enum Dav1dEventFlags * a1), (a0, a1), 0)
DAV1D_DYN_WRAP_RET(int, dav1d_get_decode_error_data_props,
                   (Dav1dContext * a0, Dav1dDataProps * a1), (a0, a1), 0)
DAV1D_DYN_WRAP_RET(int, dav1d_get_frame_delay, (const Dav1dSettings * a0), (a0), 0)

/* ============================================================================
 * dav1d_dyn.c end
 * ========================================================================== */
