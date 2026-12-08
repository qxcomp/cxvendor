/*
 * wechat-protocol-rsc.h - comprehensive C ABI over agent-wechat wechat-protocol.
 *
 * Ownership:
 *   - every `char *` returned by this library is heap-allocated and must be
 *     released with wp_free_string() (unless the call returned NULL);
 *   - wp_last_error() returns a borrowed pointer owned by the client; it stays
 *     valid until the next call on that client and must NOT be freed;
 *   - wp_last_init_error() returns an owned string (free with wp_free_string).
 *
 * Results are JSON text. Binary inputs are base64 strings; binary outputs are
 * {"bytes_b64":"..."}. On failure a function returns NULL and
 * wp_last_error(client) holds the message.
 *
 * Threading: a client may be used from multiple threads. Do not call from
 * inside the client's Tokio runtime (there is none exposed to C).
 */
#ifndef WECHAT_PROTOCOL_RSC_H
#define WECHAT_PROTOCOL_RSC_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct wp_client wp_client;

/* ---- helpers ---------------------------------------------------------- */
char *wp_version(void);
char *wp_engine_name(void);
size_t wp_max_message_bytes(void);
uint32_t wp_client_message_id(const char *task_id, size_t len);
void wp_free_string(char *s);
char *wp_last_init_error(void);
const char *wp_last_error(const wp_client *client);

/* ---- lifecycle / account ---------------------------------------------- *
 * options_json may be NULL; fields: long_host, short_host, timeout_secs,
 * receive_budget. state_json is an AccountState JSON document.
 */
wp_client *wp_client_new(const char *options_json);
wp_client *wp_client_from_account(const char *state_json, const char *options_json);
void wp_client_free(wp_client *client);

char *wp_client_export_account(wp_client *client);
char *wp_client_account_status(wp_client *client);
char *wp_client_account_identity(wp_client *client);
char *wp_client_logout(wp_client *client);
char *wp_client_renew_session(wp_client *client, const char *computer_name);
char *wp_client_shutdown(wp_client *client);
char *wp_client_stop(wp_client *client);

/* ---- push connection --------------------------------------------------- *
 * One long-link push connection per client. poll returns null JSON when no
 * notification arrives before the timeout.
 */
char *wp_push_open(wp_client *client);
char *wp_push_poll(wp_client *client, uint64_t timeout_ms);
char *wp_push_heartbeat(wp_client *client, const char *cursor_b64);
char *wp_push_sync(wp_client *client, const char *cursor_b64, uint32_t scene);
char *wp_push_close(wp_client *client);

/* ---- QR login ---------------------------------------------------------- *
 * wp_login_start generates a DeviceProfile for `device_type`.
 * wp_login_start_json takes a DeviceProfile JSON document.
 * wp_login_poll / wp_login_complete return updated attempt JSON.
 */
char *wp_login_start(wp_client *client, const char *device_type,
                     const char *computer_name);
char *wp_login_start_json(wp_client *client, const char *device_json,
                          const char *computer_name);
char *wp_login_poll(wp_client *client, const char *attempt_json);
char *wp_login_complete(wp_client *client, const char *attempt_json);
char *wp_login_refresh(wp_client *client, const char *attempt_json);
char *wp_login_qr_svg(wp_client *client, const char *attempt_json);

/* ---- generic account-operation dispatcher ----------------------------- *
 * wp_call(client, method, args_json) -> JSON.
 *
 * Supported methods (args are a JSON object; `b64` means base64 string):
 *   version, max_message_bytes, client_message_id {task_id}
 *   sync {cursor}, sync_scene {cursor, scene}, heartbeat {cursor}
 *   lookup_contacts {usernames}, lookup_contacts_raw {usernames}
 *   lookup_room {room_id, version}, lookup_room_raw {room_id, version}
 *   init_contacts {contact_sequence, room_sequence}
 *   group_inventory {cursor}, group_detail_raw {group_id}
 *   group_mutation_raw {request}
 *   download_avatars {usernames}
 *   download_voice_chunk {server_message_id, total_length, offset}
 *   download_app_attach_chunk {request}
 *   cdn_config, large_cdn_config {route: upload|download|video_download}
 *   recall_message {request}, notify_read_session {notification}
 *   contact_sync {cursor, message_cursor, continuation}
 *   send_text {destination, content, created_at, client_message_id[, source]}
 *   send_share {destination, client_id, created_at, content}
 *   send_quote {destination, client_id, created_at, content[, source]}
 *   send_contact_card {destination, content, msg_type, created_at, client_message_id}
 *   send_location {destination, content_xml, created_at, client_message_id}
 *   send_app_msg {params}
 *   reserve_file_upload {destination, progress_client_id, file_name, plaintext_bytes, md5}
 *   send_file {destination, client_id, created_at, upload[, reservation]}
 *   send_image {destination, client_id, upload}
 *   send_video {destination, client_id, upload, play_seconds}
 *   send_voice {destination, client_id, created_at, duration_ms, encoded}
 *   search_contact {query}
 *   send_contact_request {input}, accept_contact_request {input}
 *   remove_contact {username}
 *   lookup_openim_contact {username[, room, ticket]}
 *   lookup_openim_contact_raw {username[, room, ticket]}
 *   custom_sticker_page {index, data}
 *   custom_sticker_metadata {ids}
 *   mutate_custom_sticker {id, action}
 *   custom_stickers_raw {request}
 *   upload_sticker_chunk {source, offset}
 *   upload_sticker_chunk_raw {source, offset}
 *   send_sticker_chunk_raw {id, recipient, client_id, source, offset[, probe]}
 *   sticker_pack_page {feed: catalog|added, cursor}
 *   sticker_pack_detail {id}, sticker_pack_captions {id}
 *   sticker_pack_acquisition_raw {id}
 *   set_sticker_pack_membership_raw {id, added}
 *
 * Struct-valued args/results (request, notification, upload, params, input,
 * action) use the upstream serde JSON shape directly. The calls module
 * (voice/video call transport) is not wrapped.
 */
char *wp_call(wp_client *client, const char *method, const char *args_json);

#ifdef __cplusplus
}
#endif

#endif /* WECHAT_PROTOCOL_RSC_H */
