/* dav1d_dyn 测试：只链 -ldl，不链 libdav1d
 * 覆盖：加载 + ABI 校验、version/version_api、has_symbol 正反例、默认 settings、
 *       frame delay、open/close、data create/wrap/wrap_user_data/unref、
 *       parse_sequence_header 无效输入、flush/事件标志/错误属性、picture_unref。
 * 不需要真实 AV1 码流；缺库时正常 SKIP。
 */
#include "test_common.h"
#include <dav1d/dav1d.h>
#include <string.h>

/* ------------------------- 控制函数 ------------------------- */
extern int dav1d_dyn_init(const char *);
extern int dav1d_dyn_libok(void);
extern void dav1d_dyn_cleanup(void);
extern int dav1d_dyn_has_symbol(const char *);
extern void dav1d_dyn_sync_globals(void);

static void test_free_cb(const uint8_t *buf, void *cookie) {
    (void)buf; (void)cookie;
}
static void test_user_free_cb(const uint8_t *ptr, void *cookie) {
    (void)ptr; (void)cookie;
}

static unsigned int compiled_api(void) {
    return ((unsigned int)DAV1D_API_VERSION_MAJOR << 16) |
           ((unsigned int)DAV1D_API_VERSION_MINOR << 8) |
           (unsigned int)DAV1D_API_VERSION_PATCH;
}

int main(int argc, char **argv) {
    int failures = 0;
    int r;
    unsigned int api;
    Dav1dSettings settings;
    Dav1dContext *ctx = NULL;
    Dav1dData data, wrapped, user_wrapped;
    Dav1dPicture picture;
    Dav1dSequenceHeader seq;
    Dav1dDataProps props;
    enum Dav1dEventFlags flags = 0;
    uint8_t junk[64];
    int user_token = 1;

    static const char *const k_syms[] = {
        "dav1d_version", "dav1d_version_api", "dav1d_open", "dav1d_close",
        "dav1d_send_data", "dav1d_get_picture", "dav1d_parse_sequence_header",
        "dav1d_data_create", "dav1d_data_wrap", "dav1d_data_unref"
    };

    if (dav1d_dyn_init(argc > 1 ? argv[1] : NULL) != 0)
        TEST_SKIP("dav1d ABI 7 库不可加载或 ABI 不匹配\n");
    failures += CHECK(dav1d_dyn_libok() != 0);

    /* 1. 版本与 ABI（同时验证 RET 宏可解析真实符号） */
    printf("dav1d %s\n", dav1d_version() ? dav1d_version() : "(null)");
    api = dav1d_version_api();
    printf("api=0x%08x compiled=0x%08x\n", api, compiled_api());
    failures += CHECK(DAV1D_API_MAJOR(api) == DAV1D_API_VERSION_MAJOR);
    failures += CHECK(api >= compiled_api());

    /* 2. 符号探测：正例 / 反例 */
    {
        size_t i;
        for (i = 0; i < sizeof(k_syms) / sizeof(k_syms[0]); i++) {
            if (!dav1d_dyn_has_symbol(k_syms[i])) {
                fprintf(stderr, "FAIL: missing symbol %s\n", k_syms[i]);
                failures++;
            }
        }
        failures += CHECK(!dav1d_dyn_has_symbol("dav1d_dyn_no_such_symbol"));
        failures += CHECK(!dav1d_dyn_has_symbol(NULL));
    }

    /* 3. 数据符号同步（dav1d 实际为 0 个，空实现可安全调用） */
    dav1d_dyn_sync_globals();

    /* 4. 默认 settings 与 frame delay */
    memset(&settings, 0, sizeof(settings));
    dav1d_default_settings(&settings);
    failures += CHECK(settings.n_threads == 0);
    failures += CHECK(settings.apply_grain == 1);
    failures += CHECK(settings.all_layers == 1);
    failures += CHECK(settings.strict_std_compliance == 0);
    failures += CHECK(settings.inloop_filters == DAV1D_INLOOPFILTER_ALL);
    failures += CHECK(settings.decode_frame_type == DAV1D_DECODEFRAMETYPE_ALL);
    failures += CHECK(dav1d_get_frame_delay(&settings) >= 1);

    /* 5. 解码器上下文：创建 / flush / 事件 / 关闭 */
    failures += CHECK(dav1d_open(&ctx, &settings) == 0);
    failures += CHECK(ctx != NULL);
    if (ctx) {
        dav1d_flush(ctx);
        failures += CHECK(dav1d_get_event_flags(ctx, &flags) == 0);
        memset(&props, 0, sizeof(props));
        r = dav1d_get_decode_error_data_props(ctx, &props);
        printf("get_decode_error_data_props=%d\n", r);
        if (r == 0) dav1d_data_props_unref(&props);
        dav1d_close(&ctx);
        failures += CHECK(ctx == NULL);
    }

    /* 6. 无效码流解析：应返回负 DAV1D_ERR，不依赖测试码流 */
    memset(junk, 0, sizeof(junk));
    memset(&seq, 0, sizeof(seq));
    r = dav1d_parse_sequence_header(&seq, junk, sizeof(junk));
    printf("parse_sequence_header(invalid)=%d\n", r);
    failures += CHECK(r < 0);

    /* 7. data 辅助 API */
    memset(&data, 0, sizeof(data));
    {
        uint8_t *p = dav1d_data_create(&data, 32);
        failures += CHECK(p != NULL);
        if (p) memset(p, 0, 32);
        dav1d_data_unref(&data);
        failures += CHECK(data.sz == 0);
    }
    memset(&wrapped, 0, sizeof(wrapped));
    failures += CHECK(dav1d_data_wrap(&wrapped, junk, sizeof(junk),
                                      test_free_cb, NULL) == 0);
    dav1d_data_unref(&wrapped);

    memset(&user_wrapped, 0, sizeof(user_wrapped));
    failures += CHECK(dav1d_data_wrap_user_data(&user_wrapped,
                                                (const uint8_t *)&user_token,
                                                test_user_free_cb, NULL) == 0);
    dav1d_data_unref(&user_wrapped);

    /* 8. picture_unref 零初始化安全 */
    memset(&picture, 0, sizeof(picture));
    dav1d_picture_unref(&picture);

    /* 9. cleanup 不 dlclose，句柄仍可用 */
    dav1d_dyn_cleanup();
    failures += CHECK(dav1d_dyn_libok() != 0);

    return failures ? 1 : 0;
}
