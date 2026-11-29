/* libfyaml_dyn 测试：只链 -ldl，不链 libfyaml
 * 覆盖：动态加载、version、核心符号探测、document/node 遍历、path、
 *       clone、emit、parser event、diag 错误。库缺失时 TEST_SKIP。
 */
#include "test_common.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <libfyaml.h>

extern int  libfyaml_dyn_init(const char *);
extern int  libfyaml_libok(void);
extern void libfyaml_dyn_cleanup(void);
extern int  libfyaml_dyn_has_symbol(const char *);

static int scalar_eq(struct fy_node *node, const char *s) {
    size_t len = 0;
    const char *p;
    size_t n;
    if (!node || !fy_node_is_scalar(node) || !s) return 0;
    p = fy_node_get_scalar(node, &len);
    n = strlen(s);
    return p != NULL && len == n && memcmp(p, s, n) == 0;
}

static int buf_contains(const char *buf, size_t len, const char *needle) {
    size_t nlen = strlen(needle), i;
    if (nlen == 0) return 1;
    if (len < nlen) return 0;
    for (i = 0; i + nlen <= len; i++)
        if (memcmp(buf + i, needle, nlen) == 0) return 1;
    return 0;
}

int main(void) {
    int errs = 0;
    const char *src =
        "server:\n"
        "  host: example.com\n"
        "  port:\n"
        "    - 8080\n"
        "    - 8181\n"
        "name: test\n";
    struct fy_document *doc, *clone, *doc2;
    struct fy_node *root, *server, *host, *port;

    if (libfyaml_dyn_init(NULL) != 0)
        TEST_SKIP("libfyaml not installed, skipping libfyaml_dyn test\n");

    errs += CHECK(libfyaml_libok());
    errs += CHECK(!libfyaml_dyn_has_symbol("fy_no_such_symbol_xyz"));

    {
        const struct fy_version *v = fy_version_default();
        errs += CHECK(v != NULL && v->major >= 0 && v->minor >= 0);
        errs += CHECK(fy_version_is_supported(NULL));
    }

    {
        static const char *names[] = {
            "fy_version_default", "fy_version_is_supported",
            "fy_parser_create", "fy_parser_destroy", "fy_parser_reset",
            "fy_parser_set_string", "fy_parser_set_input_file",
            "fy_parser_set_input_fp", "fy_parser_parse", "fy_parser_parse_peek",
            "fy_parser_event_free", "fy_parser_get_diag", "fy_parser_set_diag",
            "fy_parser_get_stream_error", "fy_parser_get_mode",
            "fy_document_create", "fy_document_destroy",
            "fy_document_build_from_string", "fy_document_build_from_file",
            "fy_document_build_from_fp", "fy_document_clone",
            "fy_document_root", "fy_document_resolve", "fy_document_set_root",
            "fy_document_lookup_anchor", "fy_document_has_directives",
            "fy_document_get_document_state", "fy_document_get_diag",
            "fy_document_set_diag",
            "fy_node_get_type", "fy_node_get_style", "fy_node_get_scalar",
            "fy_node_get_scalar_length", "fy_node_get_tag", "fy_node_get_anchor",
            "fy_node_get_parent", "fy_node_get_document_parent",
            "fy_node_document", "fy_node_get_path", "fy_node_get_short_path",
            "fy_node_by_path", "fy_node_compare", "fy_node_compare_string",
            "fy_node_sequence_item_count", "fy_node_sequence_get_by_index",
            "fy_node_sequence_is_empty", "fy_node_mapping_item_count",
            "fy_node_mapping_lookup_value_by_string",
            "fy_node_mapping_lookup_key_by_string", "fy_node_mapping_is_empty",
            "fy_emit_document_to_string", "fy_emit_document_to_buffer",
            "fy_emit_document_to_fp", "fy_emit_document_to_file",
            "fy_emit_node_to_string", "fy_emit_node_to_buffer",
            "fy_diag_create", "fy_diag_destroy", "fy_diag_ref", "fy_diag_unref",
            "fy_diag_set_collect_errors", "fy_diag_get_collect_errors",
            "fy_diag_got_error", "fy_diag_reset_error"
        };
        size_t i;
        for (i = 0; i < sizeof(names) / sizeof(names[0]); i++)
            errs += CHECK(libfyaml_dyn_has_symbol(names[i]));
    }

    doc = fy_document_build_from_string(NULL, src, strlen(src));
    errs += CHECK(doc != NULL);
    root = fy_document_root(doc);
    errs += CHECK(root != NULL && fy_node_get_type(root) == FYNT_MAPPING);
    errs += CHECK(fy_node_mapping_item_count(root) == 2);
    errs += CHECK(fy_document_get_document_state(doc) != NULL);

    server = fy_node_mapping_lookup_value_by_string(root, "server", strlen("server"));
    errs += CHECK(server != NULL && fy_node_get_type(server) == FYNT_MAPPING);
    host = fy_node_by_path(root, "server/host", strlen("server/host"), FYNWF_PTR_DEFAULT);
    errs += CHECK(host != NULL && scalar_eq(host, "example.com"));
    errs += CHECK(fy_node_compare_string(host, "example.com", strlen("example.com")));
    errs += CHECK(fy_node_get_parent(host) == server);
    errs += CHECK(fy_node_document(host) == doc);
    errs += CHECK(fy_node_get_style(host) == FYNS_PLAIN);

    port = fy_node_by_path(root, "server/port", strlen("server/port"), FYNWF_PTR_DEFAULT);
    errs += CHECK(port != NULL && fy_node_get_type(port) == FYNT_SEQUENCE);
    errs += CHECK(fy_node_sequence_item_count(port) == 2);
    errs += CHECK(!fy_node_sequence_is_empty(port));
    errs += CHECK(scalar_eq(fy_node_sequence_get_by_index(port, 0), "8080"));
    errs += CHECK(scalar_eq(fy_node_sequence_get_by_index(port, 1), "8181"));

    {
        char *path = fy_node_get_path(host);
        char *short_path = fy_node_get_short_path(host);
        errs += CHECK(path != NULL && strstr(path, "server/host") != NULL);
        errs += CHECK(short_path != NULL && short_path[0] != '\0');
        free(path);
        free(short_path);
    }

    clone = fy_document_clone(doc);
    errs += CHECK(clone != NULL && fy_document_root(clone) != NULL);
    fy_document_destroy(clone);

    {
        char *s = fy_emit_document_to_string(doc, FYECF_DEFAULT);
        char buf[4096];
        int n;
        memset(buf, 0, sizeof(buf));
        errs += CHECK(s != NULL && strstr(s, "server") != NULL);
        free(s);
        n = fy_emit_document_to_buffer(doc, FYECF_DEFAULT, buf, sizeof(buf));
        errs += CHECK(n > 0);
        errs += CHECK(buf_contains(buf, (size_t)n, "example.com"));

        s = fy_emit_node_to_string(host, FYECF_DEFAULT);
        errs += CHECK(s != NULL && strstr(s, "example.com") != NULL);
        free(s);
        n = fy_emit_node_to_buffer(host, FYECF_DEFAULT, buf, sizeof(buf));
        errs += CHECK(n > 0);
        errs += CHECK(buf_contains(buf, (size_t)n, "example.com"));
    }

    /* document_build_from_fp */
    {
        FILE *fp = tmpfile();
        errs += CHECK(fp != NULL);
        if (fp) {
            fputs(src, fp);
            rewind(fp);
            doc2 = fy_document_build_from_fp(NULL, fp);
            errs += CHECK(doc2 != NULL && fy_document_root(doc2) != NULL);
            if (doc2) fy_document_destroy(doc2);
            fclose(fp);
        }
    }

    fy_document_destroy(doc);

    /* parser event API */
    {
        struct fy_parser *fyp = fy_parser_create(NULL);
        struct fy_event *ev;
        int events = 0;
        errs += CHECK(fyp != NULL);
        if (fyp) {
            errs += CHECK(fy_parser_set_string(fyp, src, strlen(src)) == 0);
            errs += CHECK(fy_parser_parse_peek(fyp) != NULL);
            while ((ev = fy_parser_parse(fyp)) != NULL) {
                events++;
                fy_parser_event_free(fyp, ev);
            }
            errs += CHECK(events > 0);
            errs += CHECK(!fy_parser_get_stream_error(fyp));
            errs += CHECK(fy_parser_get_mode(fyp) != fypm_invalid);
            fy_parser_destroy(fyp);
        }
    }

    /* diag + 非法 YAML */
    {
        struct fy_diag *diag = fy_diag_create(NULL);
        struct fy_parser *fyp = fy_parser_create(NULL);
        struct fy_event *ev;
        errs += CHECK(diag != NULL && fyp != NULL);
        if (diag && fyp) {
            fy_diag_set_collect_errors(diag, true);
            errs += CHECK(fy_diag_get_collect_errors(diag));
            errs += CHECK(fy_parser_set_diag(fyp, diag) == 0);
            errs += CHECK(fy_parser_set_string(fyp, "a: [1, 2\n", 9) == 0);
            while ((ev = fy_parser_parse(fyp)) != NULL)
                fy_parser_event_free(fyp, ev);
            errs += CHECK(fy_parser_get_stream_error(fyp));
            errs += CHECK(fy_diag_got_error(diag));
            fy_diag_reset_error(diag);
            errs += CHECK(!fy_diag_got_error(diag));
        }
        if (fyp) fy_parser_destroy(fyp);
        if (diag) fy_diag_destroy(diag);
    }

    libfyaml_dyn_cleanup();
    if (errs) {
        fprintf(stderr, "libfyaml: %d failure(s)\n", errs);
        return 1;
    }
    printf("libfyaml: 0 failure(s)\n");
    return 0;
}
