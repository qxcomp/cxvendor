/* libetpan_dyn 测试：只链 -ldl，不链 libetpan
 * 覆盖：加载与版本、has_symbol 正反例、数据符号同步、MIME 内存解析、
 *       IMAP/SMTP 会话对象创建与释放；缺库时 TEST_SKIP 正常退出。
 * 只用不透明指针，不依赖 libetpan 头文件与结构体布局。
 */
#include "test_common.h"
#include <stddef.h>

typedef void progress_function(size_t current, size_t maximum);
typedef struct mailimap mailimap;
typedef struct mailsmtp mailsmtp;
struct mailmime;

/* ------------------------- 控制函数 ------------------------- */
extern int libetpan_dyn_init(const char *);
extern int libetpan_libok(void);
extern void libetpan_dyn_cleanup(void);
extern int libetpan_dyn_has_symbol(const char *);
extern void libetpan_dyn_sync_globals(void);

/* ------------------------- 被封装函数声明 ------------------------- */
extern int libetpan_get_version_major(void);
extern int libetpan_get_version_minor(void);
extern int libetpan_get_version_micro(void);
extern int mailmime_parse(const char *, size_t, size_t *, struct mailmime **);
extern void mailmime_free(struct mailmime *);
extern mailimap *mailimap_new(size_t, progress_function *);
extern void mailimap_free(mailimap *);
extern mailsmtp *mailsmtp_new(size_t, progress_function *);
extern void mailsmtp_free(mailsmtp *);

/* ------------------------- 数据符号 ------------------------- */
extern void *mailstream_socket_driver;
extern int mailstream_debug;

static const char *const k_syms[] = {
    "libetpan_get_version_major", "mailmime_parse", "mailmime_free",
    "mailimap_new", "mailimap_free", "mailsmtp_new", "mailsmtp_free",
    "libetpan_engine_new", "mailstream_new", "mailstream_low_new"
};

int main(int argc, char **argv) {
    int failures = 0;
    int major, minor, micro;
    size_t index = 0;
    struct mailmime *mime = NULL;
    mailimap *imap = NULL;
    mailsmtp *smtp = NULL;
    static const char msg[] =
        "From: sender@example.com\r\n"
        "To: receiver@example.com\r\n"
        "Subject: dyn wrapper test\r\n"
        "Content-Type: text/plain; charset=us-ascii\r\n"
        "\r\n"
        "hello from libetpan_dyn\r\n";

    if (libetpan_dyn_init(argc > 1 ? argv[1] : NULL) != 0)
        TEST_SKIP("libetpan 不可加载\n");
    failures += CHECK(libetpan_libok() != 0);

    /* 1. 版本入口（同时验证 RET 宏可解析真实符号） */
    major = libetpan_get_version_major();
    minor = libetpan_get_version_minor();
    micro = libetpan_get_version_micro();
    printf("libetpan %d.%d.%d\n", major, minor, micro);
    failures += CHECK(major >= 1);
    failures += CHECK(minor >= 0);
    failures += CHECK(micro >= 0);

    /* 2. 符号探测：正例 / 反例 */
    {
        size_t i;
        for (i = 0; i < sizeof(k_syms) / sizeof(k_syms[0]); i++) {
            if (!libetpan_dyn_has_symbol(k_syms[i])) {
                fprintf(stderr, "FAIL: missing symbol %s\n", k_syms[i]);
                failures++;
            }
        }
        failures += CHECK(libetpan_dyn_has_symbol("mailmime_parse"));
        failures += CHECK(!libetpan_dyn_has_symbol("libetpan_dyn_no_such_symbol"));
        failures += CHECK(!libetpan_dyn_has_symbol(NULL));
    }

    /* 3. 数据符号同步 */
    libetpan_dyn_sync_globals();
    failures += CHECK(mailstream_socket_driver != NULL);
    printf("mailstream_debug=%d\n", mailstream_debug);

    /* 4. MIME 解析：不访问网络 */
    failures += CHECK(mailmime_parse(msg, strlen(msg), &index, &mime) == 0);
    failures += CHECK(mime != NULL);
    failures += CHECK(index > 0);
    if (mime) mailmime_free(mime);

    /* 5. 会话对象创建：不执行 CONNECT */
    imap = mailimap_new(0, NULL);
    failures += CHECK(imap != NULL);
    if (imap) mailimap_free(imap);

    smtp = mailsmtp_new(0, NULL);
    failures += CHECK(smtp != NULL);
    if (smtp) mailsmtp_free(smtp);

    libetpan_dyn_cleanup();
    failures += CHECK(libetpan_libok() != 0);
    return failures ? 1 : 0;
}
