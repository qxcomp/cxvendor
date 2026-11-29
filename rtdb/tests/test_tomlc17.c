/* tomlc17_dyn 测试：只链 -ldl，不链 tomlc17
 * 覆盖：动态加载、12 个公开符号、parse/get/seek、数组/table、
 *       parse_named、parse_file、parse_file_ex、merge/equiv、非法 TOML。
 * 库缺失时 TEST_SKIP。
 */
#include "test_common.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <tomlc17.h>

extern int  tomlc17_dyn_init(const char *);
extern int  tomlc17_libok(void);
extern void tomlc17_dyn_cleanup(void);
extern int  tomlc17_dyn_has_symbol(const char *);

static const char *kSrc =
    "name = \"test\"\n"
    "\n"
    "[server]\n"
    "host = \"example.com\"\n"
    "port = [8080, 8181]\n";

int main(void) {
    int errs = 0;
    toml_result_t r;

    if (tomlc17_dyn_init(NULL) != 0)
        TEST_SKIP("tomlc17 shared library not available, skipping tomlc17_dyn test\n");

    errs += CHECK(tomlc17_libok());
    errs += CHECK(!tomlc17_dyn_has_symbol("toml_no_such_symbol_xyz"));

    {
        static const char *names[] = {
            "toml_parse", "toml_parse_named", "toml_parse_file",
            "toml_parse_file_named", "toml_parse_file_ex", "toml_free",
            "toml_get", "toml_seek", "toml_merge", "toml_equiv",
            "toml_default_option", "toml_set_option"
        };
        size_t i;
        for (i = 0; i < sizeof(names) / sizeof(names[0]); i++)
            errs += CHECK(tomlc17_dyn_has_symbol(names[i]));
    }

    r = toml_parse(kSrc, (int)strlen(kSrc));
    errs += CHECK(r.ok);
    if (r.ok) {
        toml_datum_t server = toml_get(r.toptab, "server");
        toml_datum_t host = toml_seek(r.toptab, "server.host");
        toml_datum_t port = toml_seek(r.toptab, "server.port");
        toml_datum_t name = toml_get(r.toptab, "name");

        errs += CHECK(server.type == TOML_TABLE);
        errs += CHECK(host.type == TOML_STRING && strcmp(host.u.s, "example.com") == 0);
        errs += CHECK(port.type == TOML_ARRAY && port.u.arr.size == 2);
        if (port.type == TOML_ARRAY && port.u.arr.size == 2) {
            errs += CHECK(port.u.arr.elem[0].type == TOML_INT64 &&
                          port.u.arr.elem[0].u.int64 == 8080);
            errs += CHECK(port.u.arr.elem[1].type == TOML_INT64 &&
                          port.u.arr.elem[1].u.int64 == 8181);
        }
        errs += CHECK(name.type == TOML_STRING && strcmp(name.u.s, "test") == 0);
        errs += CHECK(toml_seek(r.toptab, "server.missing").type == TOML_UNKNOWN);
    }
    toml_free(r);

    /* parse_named：source 字段 */
    {
        toml_result_t n = toml_parse_named(kSrc, (int)strlen(kSrc), "config.toml");
        errs += CHECK(n.ok);
        if (n.ok) {
            toml_datum_t host = toml_seek(n.toptab, "server.host");
            errs += CHECK(host.source != NULL && strcmp(host.source, "config.toml") == 0);
        }
        toml_free(n);
    }

    /* parse_file / parse_file_named */
    {
        FILE *fp = tmpfile();
        errs += CHECK(fp != NULL);
        if (fp) {
            toml_result_t f;
            fputs(kSrc, fp);
            rewind(fp);
            f = toml_parse_file(fp);
            errs += CHECK(f.ok);
            toml_free(f);

            rewind(fp);
            f = toml_parse_file_named(fp, "fp.toml");
            errs += CHECK(f.ok);
            if (f.ok) {
                toml_datum_t name = toml_get(f.toptab, "name");
                errs += CHECK(name.source != NULL && strcmp(name.source, "fp.toml") == 0);
            }
            toml_free(f);
            fclose(fp);
        }
    }

    /* parse_file_ex */
    {
        char path[] = "/tmp/tomlc17_dyn_test_XXXXXX";
        int fd = mkstemp(path);
        errs += CHECK(fd >= 0);
        if (fd >= 0) {
            FILE *fp = fdopen(fd, "w");
            toml_result_t f;
            errs += CHECK(fp != NULL);
            if (fp) {
                fputs(kSrc, fp);
                fclose(fp);
                f = toml_parse_file_ex(path);
                errs += CHECK(f.ok);
                toml_free(f);
            } else {
                close(fd);
            }
            unlink(path);
        }
    }

    /* merge / equiv */
    {
        const char *base = "a = 1\nb = 2\n";
        const char *over = "b = 3\nc = 4\n";
        toml_result_t r1 = toml_parse(base, (int)strlen(base));
        toml_result_t r2 = toml_parse(over, (int)strlen(over));
        errs += CHECK(r1.ok && r2.ok);
        if (r1.ok && r2.ok) {
            toml_result_t m = toml_merge(&r1, &r2);
            errs += CHECK(m.ok);
            if (m.ok) {
                errs += CHECK(toml_get(m.toptab, "a").u.int64 == 1);
                errs += CHECK(toml_get(m.toptab, "b").u.int64 == 3);
                errs += CHECK(toml_get(m.toptab, "c").u.int64 == 4);
            }
            toml_free(m);

            {
                toml_result_t same = toml_parse(base, (int)strlen(base));
                toml_result_t diff = toml_parse(over, (int)strlen(over));
                errs += CHECK(same.ok && diff.ok);
                if (same.ok && diff.ok) {
                    errs += CHECK(toml_equiv(&r1, &same));
                    errs += CHECK(!toml_equiv(&r1, &diff));
                }
                toml_free(same);
                toml_free(diff);
            }
        }
        toml_free(r1);
        toml_free(r2);
    }

    /* option */
    {
        toml_option_t opt = toml_default_option();
        errs += CHECK(opt.mem_realloc != NULL && opt.mem_free != NULL);
        toml_set_option(opt);
    }

    /* 非法 TOML */
    {
        const char *bad = "a = [1, 2\n";
        toml_result_t b = toml_parse(bad, (int)strlen(bad));
        errs += CHECK(!b.ok);
        errs += CHECK(b.errmsg[0] != '\0');
        toml_free(b);
    }

    tomlc17_dyn_cleanup();
    if (errs) {
        fprintf(stderr, "tomlc17: %d failure(s)\n", errs);
        return 1;
    }
    printf("tomlc17: 0 failure(s)\n");
    return 0;
}
