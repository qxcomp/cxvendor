/* ============================================================
 * libyaml_dyn.c - dlopen 模拟链接：libyaml 0.2.x (C99)
 * ------------------------------------------------------------
 * 纯手写封装，逐条对照 <yaml.h> 的 50 个公开函数。
 * 排除库内部导出：yaml_stack_extend / yaml_queue_extend /
 * yaml_string_extend / yaml_string_join / yaml_parser_update_buffer /
 * yaml_parser_fetch_more_tokens。
 *
 * 编译期需要 libyaml 头文件；链接期不需要 libyaml，仅需 -ldl。
 * 加载顺序：显式路径 > LIBYAML_DYN_LIB > LD_LIBRARY_PATH > soname >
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
#include <errno.h>
#include <unistd.h>

#define YAML_DECLARE_STATIC
#include <yaml.h>

/* ---------- 平台适配层 ---------- */
#ifdef _WIN32
 #include <windows.h>
 typedef HMODULE libyaml_lib_handle_t;
 static libyaml_lib_handle_t libyaml_load_lib(const char *path) { return LoadLibraryA(path); }
 static void *libyaml_get_sym(libyaml_lib_handle_t h, const char *name) { return (void *)GetProcAddress(h, name); }
 static void libyaml_free_lib(libyaml_lib_handle_t h) { if (h) FreeLibrary(h); }
 static const char *libyaml_lib_error(void) { return "LoadLibrary failed"; }
 #define LIBYAML_PATH_SEP ';'
#else
 #include <dlfcn.h>
 typedef void *libyaml_lib_handle_t;
 static libyaml_lib_handle_t libyaml_load_lib(const char *path) { return dlopen(path, RTLD_LAZY | RTLD_LOCAL); }
 static void *libyaml_get_sym(libyaml_lib_handle_t h, const char *name) { return dlsym(h, name); }
 static void libyaml_free_lib(libyaml_lib_handle_t h) { if (h) dlclose(h); }
 static const char *libyaml_lib_error(void) { return dlerror(); }
 #define LIBYAML_PATH_SEP ':'
#endif

/* ============================================================
 * 动态加载（多候选路径）
 * ============================================================ */
static libyaml_lib_handle_t libyaml_handle = NULL;
static int libyaml_init_state = 0;

static void *libyaml_sym(const char *name) {
    return libyaml_handle ? libyaml_get_sym(libyaml_handle, name) : NULL;
}

static int libyaml_do_load(const char *library_path) {
    static char bufs[96][1024];
    const char *candidates[96];
#ifdef __APPLE__
    const char *so_soname = "libyaml-0.2.dylib";
    const char *so_alt = "libyaml-0.dylib";
    const char *so_plain = "libyaml.dylib";
#elif defined(_WIN32)
    const char *so_soname = "libyaml-0-2.dll";
    const char *so_alt = "libyaml.dll";
    const char *so_plain = "yaml.dll";
#else
    const char *so_soname = "libyaml-0.so.2";
    const char *so_alt = "libyaml-0.so";
    const char *so_plain = "libyaml.so";
#endif
    int n = 0, i;
    int res = -1;

    if (libyaml_handle) return 0;

    if (library_path && *library_path) {
        snprintf(bufs[n], sizeof bufs[0], "%s", library_path);
        candidates[n] = bufs[n]; n++;
    }
    {
        const char *e = getenv("LIBYAML_DYN_LIB");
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
                    char *sep = strchr(q, LIBYAML_PATH_SEP);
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
    candidates[n++] = "/opt/homebrew/lib/libyaml-0.2.dylib";
    candidates[n++] = "/opt/homebrew/lib/libyaml.dylib";
    candidates[n++] = "/usr/local/lib/libyaml-0.2.dylib";
    candidates[n++] = "/usr/local/lib/libyaml.dylib";
#elif defined(_WIN32)
    candidates[n++] = "libyaml-0-2.dll";
    candidates[n++] = "yaml.dll";
    candidates[n++] = "libyaml.dll";
#else
    snprintf(bufs[n], sizeof bufs[0], "/usr/local/lib/%s", so_soname);
    candidates[n] = bufs[n]; n++;
    snprintf(bufs[n], sizeof bufs[0], "/usr/lib/%s", so_soname);
    candidates[n] = bufs[n]; n++;
#endif

    for (i = 0; i < n; i++) {
        libyaml_handle = libyaml_load_lib(candidates[i]);
        if (libyaml_handle) { res = i; break; }
    }
    if (!libyaml_handle || !libyaml_sym("yaml_parser_initialize")) {
        fprintf(stderr, "libyaml_dyn: cannot load libyaml (%s)\n", libyaml_lib_error());
        if (libyaml_handle) { libyaml_free_lib(libyaml_handle); libyaml_handle = NULL; }
        return -1;
    }
    fprintf(stderr, "libyaml_dyn: loaded %d %s\n", res, candidates[res]);
    return 0;
}

int libyaml_libok(void) {
    if (libyaml_init_state == 0)
        libyaml_init_state = (libyaml_do_load(NULL) == 0) ? 1 : -1;
    return (libyaml_init_state == 1 && libyaml_handle != NULL) ? 1 : 0;
}

int libyaml_dyn_init(const char *library_path) {
    if (libyaml_do_load(library_path) == 0) {
        libyaml_init_state = 1;
        return 0;
    }
    if (libyaml_init_state == 0) libyaml_init_state = -1;
    return -1;
}

void libyaml_dyn_cleanup(void) {
    if (libyaml_handle) { libyaml_free_lib(libyaml_handle); libyaml_handle = NULL; }
    libyaml_init_state = 0;
}

int libyaml_dyn_has_symbol(const char *name) {
    if (!libyaml_libok()) return 0;
    return libyaml_sym(name) != NULL;
}

/* ============================================================
 * WRAP 宏
 * ============================================================ */
#define LIBYAML_WRAP_RET(ret, name, params, args, fallback)                            \
ret name params {                                                              \
    static ret (*fn) params = NULL;                                            \
    if (!fn) {                                                                 \
        if (!libyaml_libok()) return fallback;                                 \
        *(void **)(&fn) = libyaml_sym(#name);                                  \
        if (!fn) {                                                             \
            fprintf(stderr, "libyaml_dyn: dlsym failed: %s\n", #name);         \
            return fallback;                                                   \
        }                                                                      \
    }                                                                          \
    return fn args;                                                            \
}
#define LIBYAML_WRAP_VOID(name, params, args)                                          \
void name params {                                                             \
    static void (*fn) params = NULL;                                           \
    if (!fn) {                                                                 \
        if (!libyaml_libok()) return;                                          \
        *(void **)(&fn) = libyaml_sym(#name);                                  \
        if (!fn) {                                                             \
            fprintf(stderr, "libyaml_dyn: dlsym failed: %s\n", #name);         \
            return;                                                            \
        }                                                                      \
    }                                                                          \
    fn args;                                                                   \
}

/* ============================================================
 * 公开 API 封装（函数名保持 libyaml 原生名称）
 * ============================================================ */
LIBYAML_WRAP_RET(const char *, yaml_get_version_string, (void), (), "")
LIBYAML_WRAP_VOID(yaml_get_version, (int *major, int *minor, int *patch), (major, minor, patch))

LIBYAML_WRAP_VOID(yaml_token_delete, (yaml_token_t *token), (token))

LIBYAML_WRAP_RET(int, yaml_stream_start_event_initialize,
    (yaml_event_t *event, yaml_encoding_t encoding), (event, encoding), 0)
LIBYAML_WRAP_RET(int, yaml_stream_end_event_initialize,
    (yaml_event_t *event), (event), 0)
LIBYAML_WRAP_RET(int, yaml_document_start_event_initialize,
    (yaml_event_t *event, yaml_version_directive_t *version_directive,
     yaml_tag_directive_t *tag_directives_start, yaml_tag_directive_t *tag_directives_end,
     int implicit),
    (event, version_directive, tag_directives_start, tag_directives_end, implicit), 0)
LIBYAML_WRAP_RET(int, yaml_document_end_event_initialize,
    (yaml_event_t *event, int implicit), (event, implicit), 0)
LIBYAML_WRAP_RET(int, yaml_alias_event_initialize,
    (yaml_event_t *event, const yaml_char_t *anchor), (event, anchor), 0)
LIBYAML_WRAP_RET(int, yaml_scalar_event_initialize,
    (yaml_event_t *event, const yaml_char_t *anchor, const yaml_char_t *tag,
     const yaml_char_t *value, int length, int plain_implicit, int quoted_implicit,
     yaml_scalar_style_t style),
    (event, anchor, tag, value, length, plain_implicit, quoted_implicit, style), 0)
LIBYAML_WRAP_RET(int, yaml_sequence_start_event_initialize,
    (yaml_event_t *event, const yaml_char_t *anchor, const yaml_char_t *tag,
     int implicit, yaml_sequence_style_t style),
    (event, anchor, tag, implicit, style), 0)
LIBYAML_WRAP_RET(int, yaml_sequence_end_event_initialize,
    (yaml_event_t *event), (event), 0)
LIBYAML_WRAP_RET(int, yaml_mapping_start_event_initialize,
    (yaml_event_t *event, const yaml_char_t *anchor, const yaml_char_t *tag,
     int implicit, yaml_mapping_style_t style),
    (event, anchor, tag, implicit, style), 0)
LIBYAML_WRAP_RET(int, yaml_mapping_end_event_initialize,
    (yaml_event_t *event), (event), 0)
LIBYAML_WRAP_VOID(yaml_event_delete, (yaml_event_t *event), (event))

LIBYAML_WRAP_RET(int, yaml_document_initialize,
    (yaml_document_t *document, yaml_version_directive_t *version_directive,
     yaml_tag_directive_t *tag_directives_start, yaml_tag_directive_t *tag_directives_end,
     int start_implicit, int end_implicit),
    (document, version_directive, tag_directives_start, tag_directives_end,
     start_implicit, end_implicit), 0)
LIBYAML_WRAP_VOID(yaml_document_delete, (yaml_document_t *document), (document))
LIBYAML_WRAP_RET(yaml_node_t *, yaml_document_get_node,
    (yaml_document_t *document, int index), (document, index), NULL)
LIBYAML_WRAP_RET(yaml_node_t *, yaml_document_get_root_node,
    (yaml_document_t *document), (document), NULL)
LIBYAML_WRAP_RET(int, yaml_document_add_scalar,
    (yaml_document_t *document, const yaml_char_t *tag, const yaml_char_t *value,
     int length, yaml_scalar_style_t style),
    (document, tag, value, length, style), 0)
LIBYAML_WRAP_RET(int, yaml_document_add_sequence,
    (yaml_document_t *document, const yaml_char_t *tag, yaml_sequence_style_t style),
    (document, tag, style), 0)
LIBYAML_WRAP_RET(int, yaml_document_add_mapping,
    (yaml_document_t *document, const yaml_char_t *tag, yaml_mapping_style_t style),
    (document, tag, style), 0)
LIBYAML_WRAP_RET(int, yaml_document_append_sequence_item,
    (yaml_document_t *document, int sequence, int item), (document, sequence, item), 0)
LIBYAML_WRAP_RET(int, yaml_document_append_mapping_pair,
    (yaml_document_t *document, int mapping, int key, int value),
    (document, mapping, key, value), 0)

LIBYAML_WRAP_RET(int, yaml_parser_initialize, (yaml_parser_t *parser), (parser), 0)
LIBYAML_WRAP_VOID(yaml_parser_delete, (yaml_parser_t *parser), (parser))
LIBYAML_WRAP_VOID(yaml_parser_set_input_string,
    (yaml_parser_t *parser, const unsigned char *input, size_t size),
    (parser, input, size))
LIBYAML_WRAP_VOID(yaml_parser_set_input_file,
    (yaml_parser_t *parser, FILE *file), (parser, file))
LIBYAML_WRAP_VOID(yaml_parser_set_input,
    (yaml_parser_t *parser, yaml_read_handler_t *handler, void *data),
    (parser, handler, data))
LIBYAML_WRAP_VOID(yaml_parser_set_encoding,
    (yaml_parser_t *parser, yaml_encoding_t encoding), (parser, encoding))
LIBYAML_WRAP_RET(int, yaml_parser_scan,
    (yaml_parser_t *parser, yaml_token_t *token), (parser, token), 0)
LIBYAML_WRAP_RET(int, yaml_parser_parse,
    (yaml_parser_t *parser, yaml_event_t *event), (parser, event), 0)
LIBYAML_WRAP_RET(int, yaml_parser_load,
    (yaml_parser_t *parser, yaml_document_t *document), (parser, document), 0)

LIBYAML_WRAP_RET(int, yaml_emitter_initialize, (yaml_emitter_t *emitter), (emitter), 0)
LIBYAML_WRAP_VOID(yaml_emitter_delete, (yaml_emitter_t *emitter), (emitter))
LIBYAML_WRAP_VOID(yaml_emitter_set_output_string,
    (yaml_emitter_t *emitter, unsigned char *output, size_t size, size_t *size_written),
    (emitter, output, size, size_written))
LIBYAML_WRAP_VOID(yaml_emitter_set_output_file,
    (yaml_emitter_t *emitter, FILE *file), (emitter, file))
LIBYAML_WRAP_VOID(yaml_emitter_set_output,
    (yaml_emitter_t *emitter, yaml_write_handler_t *handler, void *data),
    (emitter, handler, data))
LIBYAML_WRAP_VOID(yaml_emitter_set_encoding,
    (yaml_emitter_t *emitter, yaml_encoding_t encoding), (emitter, encoding))
LIBYAML_WRAP_VOID(yaml_emitter_set_canonical,
    (yaml_emitter_t *emitter, int canonical), (emitter, canonical))
LIBYAML_WRAP_VOID(yaml_emitter_set_indent,
    (yaml_emitter_t *emitter, int indent), (emitter, indent))
LIBYAML_WRAP_VOID(yaml_emitter_set_width,
    (yaml_emitter_t *emitter, int width), (emitter, width))
LIBYAML_WRAP_VOID(yaml_emitter_set_unicode,
    (yaml_emitter_t *emitter, int unicode), (emitter, unicode))
LIBYAML_WRAP_VOID(yaml_emitter_set_break,
    (yaml_emitter_t *emitter, yaml_break_t line_break), (emitter, line_break))
LIBYAML_WRAP_RET(int, yaml_emitter_emit,
    (yaml_emitter_t *emitter, yaml_event_t *event), (emitter, event), 0)
LIBYAML_WRAP_RET(int, yaml_emitter_open, (yaml_emitter_t *emitter), (emitter), 0)
LIBYAML_WRAP_RET(int, yaml_emitter_close, (yaml_emitter_t *emitter), (emitter), 0)
LIBYAML_WRAP_RET(int, yaml_emitter_dump,
    (yaml_emitter_t *emitter, yaml_document_t *document), (emitter, document), 0)
LIBYAML_WRAP_RET(int, yaml_emitter_flush, (yaml_emitter_t *emitter), (emitter), 0)

/* 0.2.7 新增；旧库缺少符号时按安全值返回。 */
LIBYAML_WRAP_RET(int, yaml_get_max_nest_level, (void), (), 0)
LIBYAML_WRAP_VOID(yaml_set_max_nest_level, (int max), (max))
