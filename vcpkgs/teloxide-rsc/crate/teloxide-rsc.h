/*
 * teloxide-rsc.h - C ABI for the teloxide Telegram bot framework.
 *
 * The API is source- and link-compatible with tgbot-goc: the same tg_* symbols
 * exist in both libraries, so an application can switch backends by relinking
 * (-lteloxide-rsc <-> -ltgbot-goc).
 *
 * Ownership:
 *   - every char* returned by a tg_* call is allocated by the library and must
 *     be released with tg_free_string() (unless the call returned NULL);
 *   - tg_last_error() returns a borrowed pointer owned by the bot; it stays
 *     valid until the next call on that bot and must NOT be freed;
 *   - tg_version() returns a static borrowed string.
 *
 * Error handling: calls return NULL on failure. tg_last_error(bot) then holds
 * the last error message (empty after a successful call).
 *
 * Threading: a bot handle may be used from multiple threads. Blocking calls
 * create/drive their own Tokio runtime, so do not call them from inside an
 * existing Tokio runtime.
 */
#ifndef TELOXIDE_RSC_H
#define TELOXIDE_RSC_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct tg_bot tg_bot;

tg_bot *tg_bot_new(const char *token);
void tg_bot_free(tg_bot *bot);

char *tg_get_me(tg_bot *bot);
char *tg_send_message(tg_bot *bot, long long chat_id, const char *text,
                      const char *parse_mode);
char *tg_get_updates(tg_bot *bot, long long offset, int limit, int timeout,
                     const char *allowed_updates_json);
char *tg_set_webhook(tg_bot *bot, const char *url, const char *secret_token,
                     int drop_pending_updates, int max_connections,
                     const char *allowed_updates_json);
char *tg_delete_webhook(tg_bot *bot, int drop_pending_updates);
char *tg_get_webhook_info(tg_bot *bot);
char *tg_delete_message(tg_bot *bot, long long chat_id, long long message_id);
char *tg_edit_message_text(tg_bot *bot, long long chat_id, long long message_id,
                           const char *text, const char *parse_mode);
char *tg_answer_callback_query(tg_bot *bot, const char *callback_query_id,
                               const char *text, int show_alert,
                               const char *url, int cache_time);
char *tg_get_file(tg_bot *bot, const char *file_id);

void tg_free_string(char *s);
const char *tg_last_error(const tg_bot *bot);
const char *tg_version(void);

#ifdef __cplusplus
}
#endif

#endif /* TELOXIDE_RSC_H */
