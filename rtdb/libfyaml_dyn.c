/* ============================================================
 * libfyaml_dyn.c - dlopen 模拟链接：libfyaml 0.9.x / 1.0 core
 * ------------------------------------------------------------
 * 核心 API 封装，覆盖 version/parser/document/node/emit/diag。
 * 不封装 atomics、blake3、*_alloca、generics/reflection 和全量 token。
 *
 * 编译期需要 libfyaml 头文件；链接期不需要 libfyaml，仅需 -ldl。
 * 加载顺序：显式路径 > LIBFYAML_DYN_LIB > LD_LIBRARY_PATH > soname >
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

#include <libfyaml.h>

/* ---------- 平台适配层 ---------- */
#ifdef _WIN32
 #include <windows.h>
 typedef HMODULE libfyaml_lib_handle_t;
 static libfyaml_lib_handle_t libfyaml_load_lib(const char *path) { return LoadLibraryA(path); }
 static void *libfyaml_get_sym(libfyaml_lib_handle_t h, const char *name) { return (void *)GetProcAddress(h, name); }
 static void libfyaml_free_lib(libfyaml_lib_handle_t h) { if (h) FreeLibrary(h); }
 static const char *libfyaml_lib_error(void) { return "LoadLibrary failed"; }
 #define LIBFYAML_PATH_SEP ';'
#else
 #include <dlfcn.h>
 typedef void *libfyaml_lib_handle_t;
 static libfyaml_lib_handle_t libfyaml_load_lib(const char *path) { return dlopen(path, RTLD_LAZY | RTLD_LOCAL); }
 static void *libfyaml_get_sym(libfyaml_lib_handle_t h, const char *name) { return dlsym(h, name); }
 static void libfyaml_free_lib(libfyaml_lib_handle_t h) { if (h) dlclose(h); }
 static const char *libfyaml_lib_error(void) { return dlerror(); }
 #define LIBFYAML_PATH_SEP ':'
#endif

/* ============================================================
 * 动态加载（多候选路径）
 * ============================================================ */
static libfyaml_lib_handle_t libfyaml_handle = NULL;
static int libfyaml_init_state = 0;

static void *libfyaml_sym(const char *name) {
    return libfyaml_handle ? libfyaml_get_sym(libfyaml_handle, name) : NULL;
}

static int libfyaml_do_load(const char *library_path) {
    static char bufs[96][1024];
    const char *candidates[96];
#ifdef __APPLE__
    const char *so_soname = "libfyaml.0.dylib";
    const char *so_alt = "libfyaml.dylib";
    const char *so_plain = "libfyaml.dylib";
#elif defined(_WIN32)
    const char *so_soname = "libfyaml.dll";
    const char *so_alt = "fyaml.dll";
    const char *so_plain = "libfyaml.dll";
#else
    const char *so_soname = "libfyaml.so.0";
    const char *so_alt = "libfyaml.so";
    const char *so_plain = "libfyaml.so";
#endif
    int n = 0, i;
    int res = -1;

    if (libfyaml_handle) return 0;

    if (library_path && *library_path) {
        snprintf(bufs[n], sizeof bufs[0], "%s", library_path);
        candidates[n] = bufs[n]; n++;
    }
    {
        const char *e = getenv("LIBFYAML_DYN_LIB");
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
                    char *sep = strchr(q, LIBFYAML_PATH_SEP);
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
    candidates[n++] = "/opt/homebrew/lib/libfyaml.0.dylib";
    candidates[n++] = "/opt/homebrew/lib/libfyaml.dylib";
    candidates[n++] = "/usr/local/lib/libfyaml.0.dylib";
    candidates[n++] = "/usr/local/lib/libfyaml.dylib";
#elif defined(_WIN32)
    candidates[n++] = "libfyaml.dll";
    candidates[n++] = "fyaml.dll";
#else
    snprintf(bufs[n], sizeof bufs[0], "/usr/local/lib/%s", so_soname);
    candidates[n] = bufs[n]; n++;
    snprintf(bufs[n], sizeof bufs[0], "/usr/lib/%s", so_soname);
    candidates[n] = bufs[n]; n++;
#endif

    for (i = 0; i < n; i++) {
        libfyaml_handle = libfyaml_load_lib(candidates[i]);
        if (libfyaml_handle) { res = i; break; }
    }
    if (!libfyaml_handle || !libfyaml_sym("fy_parser_create")) {
        fprintf(stderr, "libfyaml_dyn: cannot load libfyaml (%s)\n", libfyaml_lib_error());
        if (libfyaml_handle) { libfyaml_free_lib(libfyaml_handle); libfyaml_handle = NULL; }
        return -1;
    }
    fprintf(stderr, "libfyaml_dyn: loaded %d %s\n", res, candidates[res]);
    return 0;
}

int libfyaml_libok(void) {
    if (libfyaml_init_state == 0)
        libfyaml_init_state = (libfyaml_do_load(NULL) == 0) ? 1 : -1;
    return (libfyaml_init_state == 1 && libfyaml_handle != NULL) ? 1 : 0;
}

int libfyaml_dyn_init(const char *library_path) {
    if (libfyaml_do_load(library_path) == 0) {
        libfyaml_init_state = 1;
        return 0;
    }
    if (libfyaml_init_state == 0) libfyaml_init_state = -1;
    return -1;
}

void libfyaml_dyn_cleanup(void) {
    if (libfyaml_handle) { libfyaml_free_lib(libfyaml_handle); libfyaml_handle = NULL; }
    libfyaml_init_state = 0;
}

int libfyaml_dyn_has_symbol(const char *name) {
    if (!libfyaml_libok()) return 0;
    return libfyaml_sym(name) != NULL;
}

/* ============================================================
 * WRAP 宏
 * ============================================================ */
#define LIBFYAML_WRAP_RET(ret, name, params, args, fallback)                           \
ret name params {                                                              \
    static ret (*fn) params = NULL;                                            \
    if (!fn) {                                                                 \
        if (!libfyaml_libok()) return fallback;                                \
        *(void **)(&fn) = libfyaml_sym(#name);                                 \
        if (!fn) {                                                             \
            fprintf(stderr, "libfyaml_dyn: dlsym failed: %s\n", #name);        \
            return fallback;                                                   \
        }                                                                      \
    }                                                                          \
    return fn args;                                                            \
}
#define LIBFYAML_WRAP_VOID(name, params, args)                                         \
void name params {                                                             \
    static void (*fn) params = NULL;                                           \
    if (!fn) {                                                                 \
        if (!libfyaml_libok()) return;                                         \
        *(void **)(&fn) = libfyaml_sym(#name);                                 \
        if (!fn) {                                                             \
            fprintf(stderr, "libfyaml_dyn: dlsym failed: %s\n", #name);        \
            return;                                                            \
        }                                                                      \
    }                                                                          \
    fn args;                                                                   \
}

/* ============================================================
 * version
 * ============================================================ */
LIBFYAML_WRAP_RET(const struct fy_version *, fy_version_default, (void), (), NULL)
LIBFYAML_WRAP_RET(bool, fy_version_is_supported,
    (const struct fy_version *vers), (vers), false)

/* ============================================================
 * parser
 * ============================================================ */
LIBFYAML_WRAP_RET(struct fy_parser *, fy_parser_create,
    (const struct fy_parse_cfg *cfg), (cfg), NULL)
LIBFYAML_WRAP_VOID(fy_parser_destroy, (struct fy_parser *fyp), (fyp))
LIBFYAML_WRAP_RET(int, fy_parser_reset, (struct fy_parser *fyp), (fyp), -1)
LIBFYAML_WRAP_RET(int, fy_parser_set_string,
    (struct fy_parser *fyp, const char *str, size_t len), (fyp, str, len), -1)
LIBFYAML_WRAP_RET(int, fy_parser_set_input_file,
    (struct fy_parser *fyp, const char *file), (fyp, file), -1)
LIBFYAML_WRAP_RET(int, fy_parser_set_input_fp,
    (struct fy_parser *fyp, const char *name, FILE *fp), (fyp, name, fp), -1)
LIBFYAML_WRAP_RET(struct fy_event *, fy_parser_parse,
    (struct fy_parser *fyp), (fyp), NULL)
LIBFYAML_WRAP_RET(const struct fy_event *, fy_parser_parse_peek,
    (struct fy_parser *fyp), (fyp), NULL)
LIBFYAML_WRAP_VOID(fy_parser_event_free,
    (struct fy_parser *fyp, struct fy_event *fye), (fyp, fye))
LIBFYAML_WRAP_RET(struct fy_diag *, fy_parser_get_diag,
    (struct fy_parser *fyp), (fyp), NULL)
LIBFYAML_WRAP_RET(int, fy_parser_set_diag,
    (struct fy_parser *fyp, struct fy_diag *diag), (fyp, diag), -1)
LIBFYAML_WRAP_RET(bool, fy_parser_get_stream_error,
    (struct fy_parser *fyp), (fyp), false)
LIBFYAML_WRAP_RET(enum fy_parser_mode, fy_parser_get_mode,
    (struct fy_parser *fyp), (fyp), fypm_invalid)

/* ============================================================
 * document
 * ============================================================ */
LIBFYAML_WRAP_RET(struct fy_document *, fy_document_create,
    (const struct fy_parse_cfg *cfg), (cfg), NULL)
LIBFYAML_WRAP_VOID(fy_document_destroy, (struct fy_document *fyd), (fyd))
LIBFYAML_WRAP_RET(struct fy_document *, fy_document_build_from_string,
    (const struct fy_parse_cfg *cfg, const char *str, size_t len),
    (cfg, str, len), NULL)
LIBFYAML_WRAP_RET(struct fy_document *, fy_document_build_from_file,
    (const struct fy_parse_cfg *cfg, const char *file), (cfg, file), NULL)
LIBFYAML_WRAP_RET(struct fy_document *, fy_document_build_from_fp,
    (const struct fy_parse_cfg *cfg, FILE *fp), (cfg, fp), NULL)
LIBFYAML_WRAP_RET(struct fy_document *, fy_document_clone,
    (struct fy_document *fydsrc), (fydsrc), NULL)
LIBFYAML_WRAP_RET(struct fy_node *, fy_document_root,
    (struct fy_document *fyd), (fyd), NULL)
LIBFYAML_WRAP_RET(int, fy_document_resolve,
    (struct fy_document *fyd), (fyd), -1)
LIBFYAML_WRAP_RET(int, fy_document_set_root,
    (struct fy_document *fyd, struct fy_node *fyn), (fyd, fyn), -1)
LIBFYAML_WRAP_RET(struct fy_anchor *, fy_document_lookup_anchor,
    (struct fy_document *fyd, const char *anchor, size_t len),
    (fyd, anchor, len), NULL)
LIBFYAML_WRAP_RET(bool, fy_document_has_directives,
    (const struct fy_document *fyd), (fyd), false)
LIBFYAML_WRAP_RET(struct fy_document_state *, fy_document_get_document_state,
    (struct fy_document *fyd), (fyd), NULL)
LIBFYAML_WRAP_RET(struct fy_diag *, fy_document_get_diag,
    (struct fy_document *fyd), (fyd), NULL)
LIBFYAML_WRAP_RET(int, fy_document_set_diag,
    (struct fy_document *fyd, struct fy_diag *diag), (fyd, diag), -1)

/* ============================================================
 * node
 * ============================================================ */
LIBFYAML_WRAP_RET(enum fy_node_type, fy_node_get_type,
    (struct fy_node *fyn), (fyn), FYNT_SCALAR)
LIBFYAML_WRAP_RET(enum fy_node_style, fy_node_get_style,
    (struct fy_node *fyn), (fyn), FYNS_ANY)
LIBFYAML_WRAP_RET(const char *, fy_node_get_scalar,
    (struct fy_node *fyn, size_t *lenp), (fyn, lenp), NULL)
LIBFYAML_WRAP_RET(size_t, fy_node_get_scalar_length,
    (struct fy_node *fyn), (fyn), 0)
LIBFYAML_WRAP_RET(const char *, fy_node_get_tag,
    (struct fy_node *fyn, size_t *lenp), (fyn, lenp), NULL)
LIBFYAML_WRAP_RET(struct fy_anchor *, fy_node_get_anchor,
    (struct fy_node *fyn), (fyn), NULL)
LIBFYAML_WRAP_RET(struct fy_node *, fy_node_get_parent,
    (struct fy_node *fyn), (fyn), NULL)
LIBFYAML_WRAP_RET(struct fy_node *, fy_node_get_document_parent,
    (struct fy_node *fyn), (fyn), NULL)
LIBFYAML_WRAP_RET(struct fy_document *, fy_node_document,
    (struct fy_node *fyn), (fyn), NULL)
LIBFYAML_WRAP_RET(char *, fy_node_get_path,
    (struct fy_node *fyn), (fyn), NULL)
LIBFYAML_WRAP_RET(char *, fy_node_get_short_path,
    (struct fy_node *fyn), (fyn), NULL)
LIBFYAML_WRAP_RET(struct fy_node *, fy_node_by_path,
    (struct fy_node *fyn, const char *path, size_t len, enum fy_node_walk_flags flags),
    (fyn, path, len, flags), NULL)
LIBFYAML_WRAP_RET(bool, fy_node_compare,
    (struct fy_node *fyn1, struct fy_node *fyn2), (fyn1, fyn2), false)
LIBFYAML_WRAP_RET(bool, fy_node_compare_string,
    (struct fy_node *fyn, const char *str, size_t len), (fyn, str, len), false)
LIBFYAML_WRAP_RET(int, fy_node_sequence_item_count,
    (struct fy_node *fyn), (fyn), -1)
LIBFYAML_WRAP_RET(struct fy_node *, fy_node_sequence_get_by_index,
    (struct fy_node *fyn, int index), (fyn, index), NULL)
LIBFYAML_WRAP_RET(bool, fy_node_sequence_is_empty,
    (struct fy_node *fyn), (fyn), true)
LIBFYAML_WRAP_RET(int, fy_node_mapping_item_count,
    (struct fy_node *fyn), (fyn), -1)
LIBFYAML_WRAP_RET(struct fy_node *, fy_node_mapping_lookup_value_by_string,
    (struct fy_node *fyn, const char *key, size_t len), (fyn, key, len), NULL)
LIBFYAML_WRAP_RET(struct fy_node *, fy_node_mapping_lookup_key_by_string,
    (struct fy_node *fyn, const char *key, size_t len), (fyn, key, len), NULL)
LIBFYAML_WRAP_RET(bool, fy_node_mapping_is_empty,
    (struct fy_node *fyn), (fyn), true)

/* ============================================================
 * emit
 * ============================================================ */
LIBFYAML_WRAP_RET(char *, fy_emit_document_to_string,
    (struct fy_document *fyd, enum fy_emitter_cfg_flags flags), (fyd, flags), NULL)
LIBFYAML_WRAP_RET(int, fy_emit_document_to_buffer,
    (struct fy_document *fyd, enum fy_emitter_cfg_flags flags, char *buf, size_t size),
    (fyd, flags, buf, size), -1)
LIBFYAML_WRAP_RET(int, fy_emit_document_to_fp,
    (struct fy_document *fyd, enum fy_emitter_cfg_flags flags, FILE *fp),
    (fyd, flags, fp), -1)
LIBFYAML_WRAP_RET(int, fy_emit_document_to_file,
    (struct fy_document *fyd, enum fy_emitter_cfg_flags flags, const char *filename),
    (fyd, flags, filename), -1)
LIBFYAML_WRAP_RET(char *, fy_emit_node_to_string,
    (struct fy_node *fyn, enum fy_emitter_cfg_flags flags), (fyn, flags), NULL)
LIBFYAML_WRAP_RET(int, fy_emit_node_to_buffer,
    (struct fy_node *fyn, enum fy_emitter_cfg_flags flags, char *buf, size_t size),
    (fyn, flags, buf, size), -1)

/* ============================================================
 * diag
 * ============================================================ */
LIBFYAML_WRAP_RET(struct fy_diag *, fy_diag_create,
    (const struct fy_diag_cfg *cfg), (cfg), NULL)
LIBFYAML_WRAP_VOID(fy_diag_destroy, (struct fy_diag *diag), (diag))
LIBFYAML_WRAP_RET(struct fy_diag *, fy_diag_ref,
    (struct fy_diag *diag), (diag), NULL)
LIBFYAML_WRAP_VOID(fy_diag_unref, (struct fy_diag *diag), (diag))
LIBFYAML_WRAP_VOID(fy_diag_set_collect_errors,
    (struct fy_diag *diag, bool collect_errors), (diag, collect_errors))
LIBFYAML_WRAP_RET(bool, fy_diag_get_collect_errors,
    (struct fy_diag *diag), (diag), false)
LIBFYAML_WRAP_RET(bool, fy_diag_got_error,
    (struct fy_diag *diag), (diag), false)
LIBFYAML_WRAP_VOID(fy_diag_reset_error, (struct fy_diag *diag), (diag))
