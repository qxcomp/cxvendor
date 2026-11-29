/* libyaml_dyn 测试：只链 -ldl，不链 libyaml
 * 覆盖：动态加载、版本、50 个公开符号探测、document/event/scan 解析、
 *       emitter 输出、非法 YAML。库缺失时按 TEST_SKIP 正常退出。
 */
#include "test_common.h"
#include <stdio.h>
#include <string.h>
#include <yaml.h>

extern int  libyaml_dyn_init(const char *);
extern int  libyaml_libok(void);
extern void libyaml_dyn_cleanup(void);
extern int  libyaml_dyn_has_symbol(const char *);

static yaml_node_t *map_get(yaml_document_t *doc, yaml_node_t *map, const char *key) {
    yaml_node_pair_t *p;
    size_t klen;

    if (!doc || !map || map->type != YAML_MAPPING_NODE || !key) return NULL;
    klen = strlen(key);
    for (p = map->data.mapping.pairs.start; p < map->data.mapping.pairs.top; p++) {
        yaml_node_t *k = yaml_document_get_node(doc, p->key);
        if (k && k->type == YAML_SCALAR_NODE &&
            k->data.scalar.length == klen &&
            memcmp(k->data.scalar.value, key, klen) == 0)
            return yaml_document_get_node(doc, p->value);
    }
    return NULL;
}

static int scalar_eq(yaml_node_t *node, const char *s) {
    size_t len;
    if (!node || node->type != YAML_SCALAR_NODE || !s) return 0;
    len = strlen(s);
    return node->data.scalar.length == len &&
           memcmp(node->data.scalar.value, s, len) == 0;
}

static int buf_contains(const unsigned char *buf, size_t len, const char *needle) {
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
        "name: test\n"
        "list:\n"
        "  - 1\n"
        "  - 2\n"
        "nested:\n"
        "  key: value\n";
    yaml_parser_t parser;
    yaml_document_t doc;
    yaml_node_t *root, *node, *list;

    if (libyaml_dyn_init(NULL) != 0)
        TEST_SKIP("libyaml not installed, skipping libyaml_dyn test\n");

    errs += CHECK(libyaml_libok());
    errs += CHECK(!libyaml_dyn_has_symbol("yaml_no_such_symbol_xyz"));

    {
        int major = -1, minor = -1, patch = -1;
        const char *ver = yaml_get_version_string();
        errs += CHECK(ver != NULL && ver[0] != '\0');
        yaml_get_version(&major, &minor, &patch);
        errs += CHECK(major >= 0 && minor >= 0 && patch >= 0);
    }

    /* 48 个基础公开符号；0.2.7 的两个新符号单独探测。 */
    {
        static const char *names[] = {
            "yaml_get_version_string", "yaml_get_version",
            "yaml_token_delete",
            "yaml_stream_start_event_initialize", "yaml_stream_end_event_initialize",
            "yaml_document_start_event_initialize", "yaml_document_end_event_initialize",
            "yaml_alias_event_initialize", "yaml_scalar_event_initialize",
            "yaml_sequence_start_event_initialize", "yaml_sequence_end_event_initialize",
            "yaml_mapping_start_event_initialize", "yaml_mapping_end_event_initialize",
            "yaml_event_delete",
            "yaml_document_initialize", "yaml_document_delete",
            "yaml_document_get_node", "yaml_document_get_root_node",
            "yaml_document_add_scalar", "yaml_document_add_sequence",
            "yaml_document_add_mapping", "yaml_document_append_sequence_item",
            "yaml_document_append_mapping_pair",
            "yaml_parser_initialize", "yaml_parser_delete",
            "yaml_parser_set_input_string", "yaml_parser_set_input_file",
            "yaml_parser_set_input", "yaml_parser_set_encoding",
            "yaml_parser_scan", "yaml_parser_parse", "yaml_parser_load",
            "yaml_emitter_initialize", "yaml_emitter_delete",
            "yaml_emitter_set_output_string", "yaml_emitter_set_output_file",
            "yaml_emitter_set_output", "yaml_emitter_set_encoding",
            "yaml_emitter_set_canonical", "yaml_emitter_set_indent",
            "yaml_emitter_set_width", "yaml_emitter_set_unicode",
            "yaml_emitter_set_break", "yaml_emitter_emit",
            "yaml_emitter_open", "yaml_emitter_close",
            "yaml_emitter_dump", "yaml_emitter_flush"
        };
        size_t i;
        for (i = 0; i < sizeof(names) / sizeof(names[0]); i++)
            errs += CHECK(libyaml_dyn_has_symbol(names[i]));
    }
    /* 旧库可以没有这两个；有则至少能 dlsym 到。 */
    (void)libyaml_dyn_has_symbol("yaml_get_max_nest_level");
    (void)libyaml_dyn_has_symbol("yaml_set_max_nest_level");

    /* document API */
    memset(&parser, 0, sizeof(parser));
    memset(&doc, 0, sizeof(doc));
    errs += CHECK(yaml_parser_initialize(&parser) != 0);
    yaml_parser_set_input_string(&parser, (const unsigned char *)src, strlen(src));
    errs += CHECK(yaml_parser_load(&parser, &doc) != 0);

    root = yaml_document_get_root_node(&doc);
    errs += CHECK(root != NULL && root->type == YAML_MAPPING_NODE);
    node = map_get(&doc, root, "name");
    errs += CHECK(scalar_eq(node, "test"));
    list = map_get(&doc, root, "list");
    errs += CHECK(list != NULL && list->type == YAML_SEQUENCE_NODE);
    if (list && list->type == YAML_SEQUENCE_NODE) {
        errs += CHECK(list->data.sequence.items.top - list->data.sequence.items.start == 2);
        errs += CHECK(scalar_eq(yaml_document_get_node(&doc, list->data.sequence.items.start[0]), "1"));
        errs += CHECK(scalar_eq(yaml_document_get_node(&doc, list->data.sequence.items.start[1]), "2"));
    }
    node = map_get(&doc, root, "nested");
    errs += CHECK(node != NULL && node->type == YAML_MAPPING_NODE);
    errs += CHECK(scalar_eq(map_get(&doc, node, "key"), "value"));

    /* emitter 输出 */
    {
        yaml_emitter_t emitter;
        unsigned char out[4096];
        size_t written = 0;
        memset(&emitter, 0, sizeof(emitter));
        memset(out, 0, sizeof(out));
        errs += CHECK(yaml_emitter_initialize(&emitter) != 0);
        yaml_emitter_set_output_string(&emitter, out, sizeof(out), &written);
        yaml_emitter_set_unicode(&emitter, 1);
        errs += CHECK(yaml_emitter_open(&emitter) != 0);
        errs += CHECK(yaml_emitter_dump(&emitter, &doc) != 0);
        errs += CHECK(yaml_emitter_close(&emitter) != 0);
        errs += CHECK(yaml_emitter_flush(&emitter) != 0);
        errs += CHECK(written > 0);
        errs += CHECK(buf_contains(out, written, "name"));
        yaml_emitter_delete(&emitter);
    }

    yaml_document_delete(&doc);
    yaml_parser_delete(&parser);

    /* event API */
    {
        yaml_parser_t ep;
        yaml_event_t ev;
        int events = 0, ok = 1;
        memset(&ep, 0, sizeof(ep));
        errs += CHECK(yaml_parser_initialize(&ep) != 0);
        yaml_parser_set_input_string(&ep, (const unsigned char *)"a: 1\n", 5);
        for (;;) {
            if (!yaml_parser_parse(&ep, &ev)) { ok = 0; break; }
            events++;
            if (ev.type == YAML_STREAM_END_EVENT) { yaml_event_delete(&ev); break; }
            yaml_event_delete(&ev);
        }
        errs += CHECK(ok && events >= 4);
        yaml_parser_delete(&ep);
    }

    /* scan API */
    {
        yaml_parser_t sp;
        yaml_token_t tok;
        int tokens = 0, ok = 1;
        memset(&sp, 0, sizeof(sp));
        errs += CHECK(yaml_parser_initialize(&sp) != 0);
        yaml_parser_set_input_string(&sp, (const unsigned char *)"a: 1\n", 5);
        for (;;) {
            if (!yaml_parser_scan(&sp, &tok)) { ok = 0; break; }
            tokens++;
            if (tok.type == YAML_STREAM_END_TOKEN) { yaml_token_delete(&tok); break; }
            yaml_token_delete(&tok);
        }
        errs += CHECK(ok && tokens > 0);
        yaml_parser_delete(&sp);
    }

    /* 非法 YAML */
    {
        yaml_parser_t bad;
        yaml_document_t baddoc;
        int loaded;
        memset(&bad, 0, sizeof(bad));
        memset(&baddoc, 0, sizeof(baddoc));
        errs += CHECK(yaml_parser_initialize(&bad) != 0);
        yaml_parser_set_input_string(&bad, (const unsigned char *)"a: [1, 2\n", 9);
        loaded = yaml_parser_load(&bad, &baddoc);
        errs += CHECK(loaded == 0);
        errs += CHECK(bad.problem != NULL);
        yaml_parser_delete(&bad);
    }

    libyaml_dyn_cleanup();
    if (errs) {
        fprintf(stderr, "libyaml: %d failure(s)\n", errs);
        return 1;
    }
    printf("libyaml: 0 failure(s)\n");
    return 0;
}
