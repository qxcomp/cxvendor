/* ============================================================================
 * libetpan_dyn.c — libetpan 动态加载封装层（公开头文件 API 全量封装）
 *
 * 统计：导出函数 1730 / 封装 1395 / 跳过内部导出 335 / 数据符号 55 /
 *       宏与 static inline 14
 * 设计要点（与 rtdb/gnutls_dyn.c、rtdb/libxml2_dyn.c 一致）：
 *   1. 单文件、无自定义 .h、无 wrapper 层；链接期不链接目标库（只 -ldl）。
 *   2. 每个封装函数首次调用时才 dlsym 并缓存；未调用的 API 不解析。
 *   3. 编译期引入官方头文件 <libetpan/libetpan.h> 校验强类型签名；
 *      无最小 ABI 回退，缺头文件时直接 #error。
 *   4. 加载顺序：显式路径 > LIBETPAN_DYN_LIB > 系统 search path > soname
 *      > Nix > 平台默认路径。
 *   5. 55 个数据符号定义为同名真实变量，加载成功后从目标库同步值。
 *   6. libetpan_dyn_cleanup() 只复位状态，不 dlclose；返回对象可能仍存活。
 *   7. 多线程首次并发调用前需先显式调用 libetpan_dyn_init(NULL)。
 *   8. 未封装符号为公开头未声明的内部导出函数，清单见下。
 *
 * 未封装的内部导出符号（共 335 个）：
 *   auth_map_errors
 *   decode_base64
 *   encode_base64
 *   generic_cache_create_dir
 *   generic_cache_delete
 *   generic_cache_fields_read
 *   generic_cache_fields_write
 *   generic_cache_flags_read
 *   generic_cache_flags_write
 *   generic_cache_read
 *   generic_cache_store
 *   imap_add_envelope_fetch_att
 *   imap_address_to_address
 *   imap_address_to_mailbox
 *   imap_body_to_body
 *   imapdriver_get_cached_envelope
 *   imapdriver_write_cached_envelope
 *   imap_env_to_fields
 *   imap_error_to_mail_error
 *   imap_fetch_flags
 *   imap_fetch_result_to_envelop_list
 *   imap_flags_to_flags
 *   imap_flags_to_imap_flags
 *   imap_get_messages_list
 *   imap_get_msg_att_info
 *   imap_list_to_list
 *   imap_mailbox_list_to_address_list
 *   imap_mailbox_list_to_mailbox_list
 *   imap_msg_list_to_imap_set
 *   imap_section_to_imap_section
 *   imap_store_flags
 *   is_etoken_char
 *   lep_hmac_md5
 *   lep_hmac_md5_final
 *   lep_hmac_md5_import
 *   lep_hmac_md5_init
 *   lep_hmac_md5_precalc
 *   lep_MD5Final
 *   lep_MD5Init
 *   lep_MD5Update
 *   mail_cache_db_clean_up
 *   mail_cache_db_close
 *   mail_cache_db_close_unlock
 *   mail_cache_db_del
 *   mail_cache_db_get
 *   mail_cache_db_get_keys
 *   mail_cache_db_get_size
 *   mail_cache_db_open
 *   mail_cache_db_open_lock
 *   mail_cache_db_put
 *   maildirdriver_flags_to_maildir_flags
 *   maildirdriver_maildir_error_to_mail_error
 *   maildirdriver_maildir_flags_to_flags
 *   maildir_get_messages_list
 *   maildriver_cache_clean_up
 *   maildriver_env_list_to_msg_list
 *   maildriver_env_list_to_msg_list_no_flags
 *   maildriver_generic_get_envelopes_list
 *   maildriver_imf_error_to_mail_error
 *   maildriver_message_cache_clean_up
 *   maildriver_quote_mailbox
 *   mailesmtp_parse_ehlo
 *   mail_flags_compare
 *   mail_flags_store_clear
 *   mail_flags_store_free
 *   mail_flags_store_get
 *   mail_flags_store_new
 *   mail_flags_store_set
 *   mail_flags_store_sort
 *   mail_get_service_port
 *   mailimap_acl_acl_data_parse
 *   mailimap_acl_deleteacl_send
 *   mailimap_acl_getacl_send
 *   mailimap_acl_identifier_parse
 *   mailimap_acl_identifier_rights_parse
 *   mailimap_acl_listrights_data_parse
 *   mailimap_acl_listrights_send
 *   mailimap_acl_myrights_data_parse
 *   mailimap_acl_myrights_send
 *   mailimap_acl_parse
 *   mailimap_acl_rights_parse
 *   mailimap_acl_setacl_send
 *   mailimap_annotatemore_annotate_data_parse
 *   mailimap_annotatemore_attrib_parse
 *   mailimap_annotatemore_att_value_parse
 *   mailimap_annotatemore_entry_att_parse
 *   mailimap_annotatemore_entry_list_parse
 *   mailimap_annotatemore_entry_parse
 *   mailimap_annotatemore_getannotation_send
 *   mailimap_annotatemore_parse
 *   mailimap_annotatemore_setannotation_send
 *   mailimap_annotatemore_text_code_annotatemore_parse
 *   mailimap_annotatemore_value_parse
 *   mailimap_append_send
 *   mailimap_astring_parse
 *   mailimap_astring_send
 *   mailimap_atom_parse
 *   mailimap_authenticate_resp_send
 *   mailimap_authenticate_send
 *   mailimap_capability_data_parse
 *   mailimap_capability_list_parse
 *   mailimap_capability_send
 *   mailimap_char_parse
 *   mailimap_char_send
 *   mailimap_check_send
 *   mailimap_clientid
 *   mailimap_clientid_send
 *   mailimap_close_send
 *   mailimap_colon_parse
 *   mailimap_continue_req_parse
 *   mailimap_cont_req_or_resp_data_parse
 *   mailimap_copy_send
 *   mailimap_cparenth_parse
 *   mailimap_cparenth_send
 *   mailimap_create_send
 *   mailimap_crlf_send
 *   mailimap_delete_send
 *   mailimap_dquote_parse
 *   mailimap_encoding_get_token_value
 *   mailimap_examine_condstore_optional
 *   mailimap_examine_send
 *   mailimap_expunge_send
 *   mailimap_fetch_qresync_vanished
 *   mailimap_fetch_send
 *   mailimap_flag_get_token_str
 *   mailimap_flag_get_token_value
 *   mailimap_greeting_parse
 *   mailimap_hack_date_time_parse
 *   mailimap_has_clientid
 *   mailimap_id_parse
 *   mailimap_id_send
 *   mailimap_list_mailbox_send
 *   mailimap_list_send
 *   mailimap_literal_count_send
 *   mailimap_literal_data_send
 *   mailimap_literal_data_send_with_context
 *   mailimap_literal_send
 *   mailimap_login_send
 *   mailimap_logout_send
 *   mailimap_lsub_send
 *   mailimap_mailbox_list_parse
 *   mailimap_mailbox_parse
 *   mailimap_mailbox_send
 *   mailimap_mbx_list_sflag_get_token_value
 *   mailimap_media_basic_get_token_value
 *   mailimap_mod_sequence_value_parse
 *   mailimap_mod_sequence_value_send
 *   mailimap_month_get_token_str
 *   mailimap_month_get_token_value
 *   mailimap_move_send
 *   mailimap_namespace_extension_parse
 *   mailimap_namespace_send
 *   mailimap_nil_parse
 *   mailimap_noop_send
 *   mailimap_nstring_parse
 *   mailimap_number_parse
 *   mailimap_number_send
 *   mailimap_nz_number_alloc_parse
 *   mailimap_nz_number_parse
 *   mailimap_oparenth_parse
 *   mailimap_oparenth_send
 *   mailimap_quota_getquotaroot_send
 *   mailimap_quota_getquota_send
 *   mailimap_quota_parse
 *   mailimap_quota_quota_resource_parse
 *   mailimap_quoted_char_parse
 *   mailimap_quoted_send
 *   mailimap_rename_send
 *   mailimap_resp_cond_state_get_token_value
 *   mailimap_response_data_parse
 *   mailimap_response_parse
 *   mailimap_response_parse_with_context
 *   mailimap_resp_text_code_1_get_token_value
 *   mailimap_resp_text_code_2_get_token_value
 *   mailimap_search_key_literalplus_send
 *   mailimap_search_key_new_modseq
 *   mailimap_search_key_send
 *   mailimap_search_literalplus_send
 *   mailimap_search_send
 *   mailimap_section_msgtext_get_token_value
 *   mailimap_select_condstore_optional
 *   mailimap_select_qresync_send
 *   mailimap_select_send
 *   mailimap_send_custom_command
 *   mailimap_set_parse
 *   mailimap_set_send
 *   mailimap_sort_key_send
 *   mailimap_sort_send
 *   mailimap_space_parse
 *   mailimap_space_send
 *   mailimap_starttls_send
 *   mailimap_status_att_get_token_str
 *   mailimap_status_att_get_token_value
 *   mailimap_status_att_parse
 *   mailimap_status_send
 *   mailimap_store_send
 *   mailimap_store_unchangedsince_optional
 *   mailimap_string_parse
 *   mailimap_struct_list_parse
 *   mailimap_struct_list_parse_progress
 *   mailimap_struct_multiple_parse
 *   mailimap_struct_spaced_list_parse
 *   mailimap_struct_spaced_list_send
 *   mailimap_subscribe_send
 *   mailimap_tag_send
 *   mailimap_token_case_insensitive_parse
 *   mailimap_token_send
 *   mailimap_uid_copy_send
 *   mailimap_uid_expunge_send
 *   mailimap_uid_fetch_qresync_vanished
 *   mailimap_uid_fetch_send
 *   mailimap_uid_move_send
 *   mailimap_uidplus_parse
 *   mailimap_uid_search_literalplus_send
 *   mailimap_uid_search_send
 *   mailimap_uid_sort_send
 *   mailimap_uid_store_send
 *   mailimap_uid_store_unchangedsince_optional
 *   mailimap_uint64_parse
 *   mailimap_uint64_send
 *   mailimap_uniqueid_parse
 *   mailimap_unsubscribe_send
 *   mailimf_cache_fields_read
 *   mailimf_cache_fields_write
 *   mailimf_cache_int_read
 *   mailimf_cache_int_write
 *   mailimf_cache_string_read
 *   mailimf_cache_string_write
 *   mailimf_date_time_to_imap_date
 *   mailmbox_parse
 *   mailmbox_parse_additionnal
 *   mailmbox_timestamp
 *   mailmessage_generic_fetch
 *   mailmessage_generic_fetch_body
 *   mailmessage_generic_fetch_envelope
 *   mailmessage_generic_fetch_header
 *   mailmessage_generic_fetch_result_free
 *   mailmessage_generic_fetch_section
 *   mailmessage_generic_fetch_section_body
 *   mailmessage_generic_fetch_section_header
 *   mailmessage_generic_fetch_section_mime
 *   mailmessage_generic_flush
 *   mailmessage_generic_get_bodystructure
 *   mailmessage_generic_initialize
 *   mailmessage_generic_uninitialize
 *   mailmime_multipart_next_parse
 *   mail_mkgmtime
 *   mailpop3_capa_free
 *   mailpop3_capa_new
 *   mailpop3_stat_response_new
 *   mailprivacy_spawn_and_wait
 *   mail_private_smime_clear_private_keys
 *   mailsasl_external_ref
 *   mailsasl_init_lock
 *   mailsasl_ref
 *   mailsasl_uninit_lock
 *   mailsasl_unref
 *   mailsem_internal_wait
 *   mail_serialize_clear
 *   mail_serialize_read
 *   mail_serialize_write
 *   mailsmtp_read_response
 *   mailsmtp_send_command
 *   mailsmtp_send_command_private
 *   mailsmtp_status
 *   mailstorage_generic_auth
 *   mailstorage_generic_auth_sasl
 *   mailstorage_generic_connect
 *   mailstorage_generic_connect_with_local_address
 *   mailstream_cancel_ack
 *   mailstream_cancel_cancelled
 *   mailstream_cancel_free
 *   mailstream_cancel_get_fd
 *   mailstream_cancel_new
 *   mailstream_cancel_notify
 *   mailstream_low_compress_open
 *   mailstream_low_compress_wait_idle
 *   mailstream_ssl_init_lock
 *   mailstream_ssl_uninit_lock
 *   mail_tcp_connect
 *   mail_tcp_connect_timeout
 *   mail_tcp_connect_with_local_address
 *   mail_tcp_connect_with_local_address_timeout
 *   mail_unix_connect_socket
 *   mboxdriver_fetch_header
 *   mboxdriver_fetch_msg
 *   mboxdriver_fetch_size
 *   mboxdriver_get_cached_flags
 *   mboxdriver_mbox_error_to_mail_error
 *   mboxdriver_write_cached_flags
 *   mbox_get_locked_messages_list
 *   mbox_get_messages_list
 *   mbox_get_uid_messages_list
 *   mhdriver_fetch_header
 *   mhdriver_fetch_message
 *   mhdriver_fetch_size
 *   mhdriver_get_cached_flags
 *   mhdriver_mh_error_to_mail_error
 *   mhdriver_write_cached_flags
 *   mh_get_messages_list
 *   mmapstring_init_lock
 *   mmapstring_uninit_lock
 *   newsfeed_iso8601_date_parse
 *   newsfeed_parser_atom03_end
 *   newsfeed_parser_atom03_start
 *   newsfeed_parser_atom10_end
 *   newsfeed_parser_atom10_start
 *   newsfeed_parser_get_attribute_value
 *   newsfeed_parser_rdf_end
 *   newsfeed_parser_rdf_start
 *   newsfeed_parser_rss20_end
 *   newsfeed_parser_rss20_start
 *   newsfeed_parser_set_expat_handlers
 *   newsfeed_rfc822_date_parse
 *   newsfeed_writefunc
 *   nntpdriver_article
 *   nntpdriver_authenticate_password
 *   nntpdriver_authenticate_user
 *   nntpdriver_get_cached_flags
 *   nntpdriver_head
 *   nntpdriver_mode_reader
 *   nntpdriver_nntp_error_to_mail_error
 *   nntpdriver_select_folder
 *   nntpdriver_size
 *   nntpdriver_write_cached_flags
 *   nntp_get_messages_list
 *   pgp_is_clearsigned
 *   pgp_is_crypted_armor
 *   pop3driver_get_cached_flags
 *   pop3driver_header
 *   pop3driver_pop3_error_to_mail_error
 *   pop3driver_retr
 *   pop3driver_size
 *   pop3driver_write_cached_flags
 *   pop3_get_messages_list
 * ========================================================================== */

#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stddef.h>
#include <errno.h>
#include <time.h>
#include <sys/types.h>

#if defined(__has_include)
#  if __has_include(<libetpan/libetpan.h>)
#    include <libetpan/libetpan.h>
#    define LIBETPAN_DYN_HAVE_HEADER 1
#  endif
#endif
#ifndef LIBETPAN_DYN_HAVE_HEADER
#  error "libetpan_dyn.c requires <libetpan/libetpan.h> at compile time"
#endif

/* ============================================================
 * 平台适配层：统一动态库 API 与默认库名
 * ============================================================ */
#ifdef _WIN32
#  include <windows.h>
typedef HMODULE libetpan_lib_handle_t;
static libetpan_lib_handle_t libetpan_load_lib(const char *path) { return LoadLibraryA(path); }
static void *libetpan_get_sym(libetpan_lib_handle_t h, const char *name) {
    return (void *)GetProcAddress(h, name);
}
static void libetpan_free_lib(libetpan_lib_handle_t h) { if (h) FreeLibrary(h); }
static const char *libetpan_lib_error(void) { return "LoadLibrary failed"; }
#  define LIBETPAN_PATH_SEP ';'
#else
#  include <dlfcn.h>
typedef void *libetpan_lib_handle_t;
static libetpan_lib_handle_t libetpan_load_lib(const char *path) {
    return dlopen(path, RTLD_LAZY | RTLD_LOCAL);
}
static void *libetpan_get_sym(libetpan_lib_handle_t h, const char *name) { return dlsym(h, name); }
static void libetpan_free_lib(libetpan_lib_handle_t h) { if (h) dlclose(h); }
static const char *libetpan_lib_error(void) { return dlerror(); }
#  define LIBETPAN_PATH_SEP ':'
#endif

/* ============================================================
 * 全局状态
 * ============================================================ */
static libetpan_lib_handle_t libetpan_handle = NULL;
static int libetpan_init_state = 0;

#define LIBETPAN_MAX_CANDIDATES 64
#define LIBETPAN_PATH_BUF_LEN   1024

static const char *libetpan_defaults[] = {
    "libetpan.so.26", "libetpan.so.20", "libetpan.so",
    "libetpan.26.dylib", "libetpan.dylib",
    "libetpan-26.dll", "libetpan.dll"
};

static void *libetpan_sym(const char *name) {
    return libetpan_handle ? libetpan_get_sym(libetpan_handle, name) : NULL;
}

/* ---------- 数据符号副本（与公开头 extern 声明类型一致） ---------- */
mailmessage_driver * data_message_driver = NULL;
mailmessage_driver * db_message_driver = NULL;
mailsession_driver * db_session_driver = NULL;
int (*extended_charconv)(const char *, const char *, const char *, size_t, char *, size_t *) = NULL;
mailmessage_driver * feed_message_driver = NULL;
mailsession_driver * feed_session_driver = NULL;
mailmessage_driver * imap_cached_message_driver = NULL;
mailsession_driver * imap_cached_session_driver = NULL;
mailmessage_driver * imap_message_driver = NULL;
mailsession_driver * imap_session_driver = NULL;
mailmessage_driver * maildir_cached_message_driver = NULL;
mailsession_driver * maildir_cached_session_driver = NULL;
mailmessage_driver * maildir_message_driver = NULL;
mailsession_driver * maildir_session_driver = NULL;
struct mailimap_extension_api mailimap_extension_acl = {0};
struct mailimap_extension_api mailimap_extension_annotatemore = {0};
struct mailimap_extension_api mailimap_extension_condstore = {0};
struct mailimap_extension_api mailimap_extension_enable = {0};
struct mailimap_extension_api mailimap_extension_id = {0};
struct mailimap_extension_api mailimap_extension_namespace = {0};
struct mailimap_extension_api mailimap_extension_qresync = {0};
struct mailimap_extension_api mailimap_extension_quota = {0};
struct mailimap_extension_api mailimap_extension_sort = {0};
struct mailimap_extension_api mailimap_extension_uidplus = {0};
struct mailimap_extension_api mailimap_extension_xgmlabels = {0};
struct mailimap_extension_api mailimap_extension_xgmmsgid = {0};
struct mailimap_extension_api mailimap_extension_xgmthrid = {0};
struct mailimap_extension_api mailimap_extension_xlist = {0};
mailstream_low_driver * mailstream_cfstream_driver = NULL;
int mailstream_cfstream_enabled = 0;
int mailstream_cfstream_voip_enabled = 0;
mailstream_low_driver * mailstream_compress_driver = NULL;
int mailstream_debug = 0;
void (*mailstream_logger)(int, const char *, size_t) = NULL;
void (*mailstream_logger_id)(mailstream_low *, int, int, const char *, size_t) = NULL;
struct timeval mailstream_network_delay = {0};
mailstream_low_driver * mailstream_socket_driver = NULL;
mailstream_low_driver * mailstream_ssl_driver = NULL;
mailmessage_driver * mbox_cached_message_driver = NULL;
mailsession_driver * mbox_cached_session_driver = NULL;
mailmessage_driver * mbox_message_driver = NULL;
mailsession_driver * mbox_session_driver = NULL;
mailmessage_driver * mh_cached_message_driver = NULL;
mailsession_driver * mh_cached_session_driver = NULL;
mailmessage_driver * mh_message_driver = NULL;
mailsession_driver * mh_session_driver = NULL;
mailmessage_driver * mime_message_driver = NULL;
mailmessage_driver * nntp_cached_message_driver = NULL;
mailsession_driver * nntp_cached_session_driver = NULL;
mailmessage_driver * nntp_message_driver = NULL;
mailsession_driver * nntp_session_driver = NULL;
mailmessage_driver * pop3_cached_message_driver = NULL;
mailsession_driver * pop3_cached_session_driver = NULL;
mailmessage_driver * pop3_message_driver = NULL;
mailsession_driver * pop3_session_driver = NULL;

/* ============================================================
 * 数据符号同步
 * ============================================================ */
void libetpan_dyn_sync_globals(void) {
    void *p;
    (void)p;
    if ((p = libetpan_sym("data_message_driver")) != NULL) memcpy(&data_message_driver, p, sizeof(data_message_driver));
    if ((p = libetpan_sym("db_message_driver")) != NULL) memcpy(&db_message_driver, p, sizeof(db_message_driver));
    if ((p = libetpan_sym("db_session_driver")) != NULL) memcpy(&db_session_driver, p, sizeof(db_session_driver));
    if ((p = libetpan_sym("extended_charconv")) != NULL) memcpy(&extended_charconv, p, sizeof(extended_charconv));
    if ((p = libetpan_sym("feed_message_driver")) != NULL) memcpy(&feed_message_driver, p, sizeof(feed_message_driver));
    if ((p = libetpan_sym("feed_session_driver")) != NULL) memcpy(&feed_session_driver, p, sizeof(feed_session_driver));
    if ((p = libetpan_sym("imap_cached_message_driver")) != NULL) memcpy(&imap_cached_message_driver, p, sizeof(imap_cached_message_driver));
    if ((p = libetpan_sym("imap_cached_session_driver")) != NULL) memcpy(&imap_cached_session_driver, p, sizeof(imap_cached_session_driver));
    if ((p = libetpan_sym("imap_message_driver")) != NULL) memcpy(&imap_message_driver, p, sizeof(imap_message_driver));
    if ((p = libetpan_sym("imap_session_driver")) != NULL) memcpy(&imap_session_driver, p, sizeof(imap_session_driver));
    if ((p = libetpan_sym("maildir_cached_message_driver")) != NULL) memcpy(&maildir_cached_message_driver, p, sizeof(maildir_cached_message_driver));
    if ((p = libetpan_sym("maildir_cached_session_driver")) != NULL) memcpy(&maildir_cached_session_driver, p, sizeof(maildir_cached_session_driver));
    if ((p = libetpan_sym("maildir_message_driver")) != NULL) memcpy(&maildir_message_driver, p, sizeof(maildir_message_driver));
    if ((p = libetpan_sym("maildir_session_driver")) != NULL) memcpy(&maildir_session_driver, p, sizeof(maildir_session_driver));
    if ((p = libetpan_sym("mailimap_extension_acl")) != NULL) memcpy(&mailimap_extension_acl, p, sizeof(mailimap_extension_acl));
    if ((p = libetpan_sym("mailimap_extension_annotatemore")) != NULL) memcpy(&mailimap_extension_annotatemore, p, sizeof(mailimap_extension_annotatemore));
    if ((p = libetpan_sym("mailimap_extension_condstore")) != NULL) memcpy(&mailimap_extension_condstore, p, sizeof(mailimap_extension_condstore));
    if ((p = libetpan_sym("mailimap_extension_enable")) != NULL) memcpy(&mailimap_extension_enable, p, sizeof(mailimap_extension_enable));
    if ((p = libetpan_sym("mailimap_extension_id")) != NULL) memcpy(&mailimap_extension_id, p, sizeof(mailimap_extension_id));
    if ((p = libetpan_sym("mailimap_extension_namespace")) != NULL) memcpy(&mailimap_extension_namespace, p, sizeof(mailimap_extension_namespace));
    if ((p = libetpan_sym("mailimap_extension_qresync")) != NULL) memcpy(&mailimap_extension_qresync, p, sizeof(mailimap_extension_qresync));
    if ((p = libetpan_sym("mailimap_extension_quota")) != NULL) memcpy(&mailimap_extension_quota, p, sizeof(mailimap_extension_quota));
    if ((p = libetpan_sym("mailimap_extension_sort")) != NULL) memcpy(&mailimap_extension_sort, p, sizeof(mailimap_extension_sort));
    if ((p = libetpan_sym("mailimap_extension_uidplus")) != NULL) memcpy(&mailimap_extension_uidplus, p, sizeof(mailimap_extension_uidplus));
    if ((p = libetpan_sym("mailimap_extension_xgmlabels")) != NULL) memcpy(&mailimap_extension_xgmlabels, p, sizeof(mailimap_extension_xgmlabels));
    if ((p = libetpan_sym("mailimap_extension_xgmmsgid")) != NULL) memcpy(&mailimap_extension_xgmmsgid, p, sizeof(mailimap_extension_xgmmsgid));
    if ((p = libetpan_sym("mailimap_extension_xgmthrid")) != NULL) memcpy(&mailimap_extension_xgmthrid, p, sizeof(mailimap_extension_xgmthrid));
    if ((p = libetpan_sym("mailimap_extension_xlist")) != NULL) memcpy(&mailimap_extension_xlist, p, sizeof(mailimap_extension_xlist));
    if ((p = libetpan_sym("mailstream_cfstream_driver")) != NULL) memcpy(&mailstream_cfstream_driver, p, sizeof(mailstream_cfstream_driver));
    if ((p = libetpan_sym("mailstream_cfstream_enabled")) != NULL) memcpy(&mailstream_cfstream_enabled, p, sizeof(mailstream_cfstream_enabled));
    if ((p = libetpan_sym("mailstream_cfstream_voip_enabled")) != NULL) memcpy(&mailstream_cfstream_voip_enabled, p, sizeof(mailstream_cfstream_voip_enabled));
    if ((p = libetpan_sym("mailstream_compress_driver")) != NULL) memcpy(&mailstream_compress_driver, p, sizeof(mailstream_compress_driver));
    if ((p = libetpan_sym("mailstream_debug")) != NULL) memcpy(&mailstream_debug, p, sizeof(mailstream_debug));
    if ((p = libetpan_sym("mailstream_logger")) != NULL) memcpy(&mailstream_logger, p, sizeof(mailstream_logger));
    if ((p = libetpan_sym("mailstream_logger_id")) != NULL) memcpy(&mailstream_logger_id, p, sizeof(mailstream_logger_id));
    if ((p = libetpan_sym("mailstream_network_delay")) != NULL) memcpy(&mailstream_network_delay, p, sizeof(mailstream_network_delay));
    if ((p = libetpan_sym("mailstream_socket_driver")) != NULL) memcpy(&mailstream_socket_driver, p, sizeof(mailstream_socket_driver));
    if ((p = libetpan_sym("mailstream_ssl_driver")) != NULL) memcpy(&mailstream_ssl_driver, p, sizeof(mailstream_ssl_driver));
    if ((p = libetpan_sym("mbox_cached_message_driver")) != NULL) memcpy(&mbox_cached_message_driver, p, sizeof(mbox_cached_message_driver));
    if ((p = libetpan_sym("mbox_cached_session_driver")) != NULL) memcpy(&mbox_cached_session_driver, p, sizeof(mbox_cached_session_driver));
    if ((p = libetpan_sym("mbox_message_driver")) != NULL) memcpy(&mbox_message_driver, p, sizeof(mbox_message_driver));
    if ((p = libetpan_sym("mbox_session_driver")) != NULL) memcpy(&mbox_session_driver, p, sizeof(mbox_session_driver));
    if ((p = libetpan_sym("mh_cached_message_driver")) != NULL) memcpy(&mh_cached_message_driver, p, sizeof(mh_cached_message_driver));
    if ((p = libetpan_sym("mh_cached_session_driver")) != NULL) memcpy(&mh_cached_session_driver, p, sizeof(mh_cached_session_driver));
    if ((p = libetpan_sym("mh_message_driver")) != NULL) memcpy(&mh_message_driver, p, sizeof(mh_message_driver));
    if ((p = libetpan_sym("mh_session_driver")) != NULL) memcpy(&mh_session_driver, p, sizeof(mh_session_driver));
    if ((p = libetpan_sym("mime_message_driver")) != NULL) memcpy(&mime_message_driver, p, sizeof(mime_message_driver));
    if ((p = libetpan_sym("nntp_cached_message_driver")) != NULL) memcpy(&nntp_cached_message_driver, p, sizeof(nntp_cached_message_driver));
    if ((p = libetpan_sym("nntp_cached_session_driver")) != NULL) memcpy(&nntp_cached_session_driver, p, sizeof(nntp_cached_session_driver));
    if ((p = libetpan_sym("nntp_message_driver")) != NULL) memcpy(&nntp_message_driver, p, sizeof(nntp_message_driver));
    if ((p = libetpan_sym("nntp_session_driver")) != NULL) memcpy(&nntp_session_driver, p, sizeof(nntp_session_driver));
    if ((p = libetpan_sym("pop3_cached_message_driver")) != NULL) memcpy(&pop3_cached_message_driver, p, sizeof(pop3_cached_message_driver));
    if ((p = libetpan_sym("pop3_cached_session_driver")) != NULL) memcpy(&pop3_cached_session_driver, p, sizeof(pop3_cached_session_driver));
    if ((p = libetpan_sym("pop3_message_driver")) != NULL) memcpy(&pop3_message_driver, p, sizeof(pop3_message_driver));
    if ((p = libetpan_sym("pop3_session_driver")) != NULL) memcpy(&pop3_session_driver, p, sizeof(pop3_session_driver));
}

/* ============================================================
 * 库加载
 * ============================================================ */
static int libetpan_do_load(const char *library_path) {
    if (libetpan_handle) return 0;

    static char bufs[LIBETPAN_MAX_CANDIDATES][LIBETPAN_PATH_BUF_LEN];
    const char *candidates[LIBETPAN_MAX_CANDIDATES];
    int n = 0, i;

    if (library_path && *library_path && n < LIBETPAN_MAX_CANDIDATES - 1) {
        snprintf(bufs[n], LIBETPAN_PATH_BUF_LEN, "%s", library_path);
        candidates[n] = bufs[n]; n++;
    }
    const char *explicit_lib = getenv("LIBETPAN_DYN_LIB");
    if (explicit_lib && *explicit_lib && n < LIBETPAN_MAX_CANDIDATES - 1) {
        snprintf(bufs[n], LIBETPAN_PATH_BUF_LEN, "%s", explicit_lib);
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
            while (p && *p && n < LIBETPAN_MAX_CANDIDATES - 2) {
                char *sep = strchr(p, LIBETPAN_PATH_SEP);
                if (sep) *sep = '\0';
                if (*p) {
                    for (i = 0; i < (int)(sizeof(libetpan_defaults)/sizeof(libetpan_defaults[0])); i++) {
                        if (n >= LIBETPAN_MAX_CANDIDATES - 2) break;
                        snprintf(bufs[n], LIBETPAN_PATH_BUF_LEN, "%s/%s", p, libetpan_defaults[i]);
                        candidates[n] = bufs[n]; n++;
                    }
                }
                p = sep ? sep + 1 : NULL;
            }
            free(copy);
        }
    }

    for (i = 0; i < (int)(sizeof(libetpan_defaults)/sizeof(libetpan_defaults[0])) &&
              n < LIBETPAN_MAX_CANDIDATES - 1; i++) {
        candidates[n++] = libetpan_defaults[i];
    }
    const char *home = getenv("HOME");
    if (home && *home && n < LIBETPAN_MAX_CANDIDATES - 1) {
        snprintf(bufs[n], LIBETPAN_PATH_BUF_LEN, "%s/.nix-profile/lib/%s", home, libetpan_defaults[0]);
        candidates[n] = bufs[n]; n++;
    }
    if (n < LIBETPAN_MAX_CANDIDATES - 1) {
        snprintf(bufs[n], LIBETPAN_PATH_BUF_LEN, "/nix/var/nix/profiles/default/lib/%s", libetpan_defaults[0]);
        candidates[n] = bufs[n]; n++;
    }
    candidates[n] = NULL;

    for (i = 0; i < n; i++) {
        libetpan_handle = libetpan_load_lib(candidates[i]);
        if (libetpan_handle) break;
    }
    if (!libetpan_handle) {
        fprintf(stderr, "libetpan_dyn: cannot load library (%s)\n", libetpan_lib_error());
        return -1;
    }
    if (!libetpan_get_sym(libetpan_handle, "libetpan_get_version_major")) {
        fprintf(stderr, "libetpan_dyn: loaded library does not export %s\n", "libetpan_get_version_major");
        libetpan_free_lib(libetpan_handle);
        libetpan_handle = NULL;
        return -1;
    }
    fprintf(stderr, "libetpan_dyn: loaded %s\n", candidates[i]);
    libetpan_dyn_sync_globals();
    return 0;
}

int libetpan_libok(void) {
    if (libetpan_init_state == 0)
        libetpan_init_state = (libetpan_do_load(NULL) == 0) ? 1 : -1;
    return (libetpan_init_state == 1 && libetpan_handle != NULL) ? 1 : 0;
}

int libetpan_dyn_init(const char *library_path) {
    if (libetpan_do_load(library_path) == 0) {
        libetpan_init_state = 1;
        return 0;
    }
    if (libetpan_init_state == 0) libetpan_init_state = -1;
    return -1;
}

void libetpan_dyn_cleanup(void) {
    /* 不 dlclose：调用方可能仍持有 driver/session/mime 等返回对象。 */
    libetpan_init_state = 0;
}

int libetpan_dyn_has_symbol(const char *name) {
    if (!name || !*name) return 0;
    if (!libetpan_libok()) return 0;
    return libetpan_sym(name) != NULL;
}

/* ============================================================
 * WRAP 宏：首次调用 dlsym 并缓存；失败打印 stderr 并返回安全值
 * ============================================================ */
#define LIBETPAN_WRAP_RET(ret, name, params, args, fallback)                       \
ret name params {                                                          \
    static ret (*fn) params = NULL;                                        \
    if (!fn) {                                                             \
        if (!libetpan_libok()) return fallback;                              \
        *(void **)(&fn) = libetpan_sym(#name);                                \
        if (!fn) {                                                         \
            fprintf(stderr, "libetpan_dyn: dlsym failed: %s\n", #name);       \
            return fallback;                                               \
        }                                                                  \
    }                                                                      \
    return fn args;                                                        \
}

#define LIBETPAN_WRAP_VOID(name, params, args)                                     \
void name params {                                                         \
    static void (*fn) params = NULL;                                       \
    if (!fn) {                                                             \
        if (!libetpan_libok()) return;                                       \
        *(void **)(&fn) = libetpan_sym(#name);                                \
        if (!fn) {                                                         \
            fprintf(stderr, "libetpan_dyn: dlsym failed: %s\n", #name);       \
            return;                                                        \
        }                                                                  \
    }                                                                      \
    fn args;                                                               \
}

/* ---------- 全量函数封装（1395 个） ---------- */
LIBETPAN_WRAP_RET(int, libetpan_get_version_major, (), (), 0)
LIBETPAN_WRAP_RET(int, libetpan_get_version_minor, (), (), 0)
LIBETPAN_WRAP_RET(int, libetpan_get_version_micro, (), (), 0)
LIBETPAN_WRAP_RET(carray *, carray_new, (unsigned int a0), (a0), NULL)
LIBETPAN_WRAP_RET(int, carray_add, (carray * a0, void * a1, unsigned int * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, carray_set_size, (carray * a0, unsigned int a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, carray_delete, (carray * a0, unsigned int a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, carray_delete_slow, (carray * a0, unsigned int a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, carray_delete_fast, (carray * a0, unsigned int a1), (a0, a1), 0)
LIBETPAN_WRAP_VOID(carray_free, (carray * a0), (a0))
LIBETPAN_WRAP_RET(mailstream_low *, mailstream_low_new, (void * a0, mailstream_low_driver * a1), (a0, a1), NULL)
LIBETPAN_WRAP_RET(ssize_t, mailstream_low_write, (mailstream_low * a0, const void * a1, size_t a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(ssize_t, mailstream_low_read, (mailstream_low * a0, void * a1, size_t a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailstream_low_close, (mailstream_low * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailstream_low_get_fd, (mailstream_low * a0), (a0), 0)
LIBETPAN_WRAP_RET(struct mailstream_cancel *, mailstream_low_get_cancel, (mailstream_low * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailstream_low_free, (mailstream_low * a0), (a0))
LIBETPAN_WRAP_VOID(mailstream_low_cancel, (mailstream_low * a0), (a0))
LIBETPAN_WRAP_VOID(mailstream_low_log_error, (mailstream_low * a0, const void * a1, size_t a2), (a0, a1, a2))
LIBETPAN_WRAP_VOID(mailstream_low_set_privacy, (mailstream_low * a0, int a1), (a0, a1))
LIBETPAN_WRAP_RET(int, mailstream_low_set_identifier, (mailstream_low * a0, char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(const char *, mailstream_low_get_identifier, (mailstream_low * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailstream_low_set_timeout, (mailstream_low * a0, time_t a1), (a0, a1))
LIBETPAN_WRAP_RET(time_t, mailstream_low_get_timeout, (mailstream_low * a0), (a0), 0)
LIBETPAN_WRAP_VOID(mailstream_low_set_logger, (mailstream_low * a0, void (*a1) (mailstream_low *, int, const char *, size_t, void *), void * a2), (a0, a1, a2))
LIBETPAN_WRAP_RET(carray *, mailstream_low_get_certificate_chain, (mailstream_low * a0), (a0), NULL)
LIBETPAN_WRAP_RET(int, mailstream_low_wait_idle, (mailstream_low * a0, struct mailstream_cancel * a1, int a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailstream_low_setup_idle, (mailstream_low * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailstream_low_unsetup_idle, (mailstream_low * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailstream_low_interrupt_idle, (mailstream_low * a0), (a0), 0)
LIBETPAN_WRAP_VOID(mmap_string_set_tmpdir, (const char * a0), (a0))
LIBETPAN_WRAP_RET(MMAPString *, mmap_string_new, (const char * a0), (a0), NULL)
LIBETPAN_WRAP_RET(MMAPString *, mmap_string_new_len, (const char * a0, size_t a1), (a0, a1), NULL)
LIBETPAN_WRAP_RET(MMAPString *, mmap_string_sized_new, (size_t a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mmap_string_free, (MMAPString * a0), (a0))
LIBETPAN_WRAP_RET(MMAPString *, mmap_string_assign, (MMAPString * a0, const char * a1), (a0, a1), NULL)
LIBETPAN_WRAP_RET(MMAPString *, mmap_string_truncate, (MMAPString * a0, size_t a1), (a0, a1), NULL)
LIBETPAN_WRAP_RET(MMAPString *, mmap_string_set_size, (MMAPString * a0, size_t a1), (a0, a1), NULL)
LIBETPAN_WRAP_RET(MMAPString *, mmap_string_insert_len, (MMAPString * a0, size_t a1, const char * a2, size_t a3), (a0, a1, a2, a3), NULL)
LIBETPAN_WRAP_RET(MMAPString *, mmap_string_append, (MMAPString * a0, const char * a1), (a0, a1), NULL)
LIBETPAN_WRAP_RET(MMAPString *, mmap_string_append_len, (MMAPString * a0, const char * a1, size_t a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_RET(MMAPString *, mmap_string_append_c, (MMAPString * a0, char a1), (a0, a1), NULL)
LIBETPAN_WRAP_RET(MMAPString *, mmap_string_prepend, (MMAPString * a0, const char * a1), (a0, a1), NULL)
LIBETPAN_WRAP_RET(MMAPString *, mmap_string_prepend_c, (MMAPString * a0, char a1), (a0, a1), NULL)
LIBETPAN_WRAP_RET(MMAPString *, mmap_string_prepend_len, (MMAPString * a0, const char * a1, size_t a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_RET(MMAPString *, mmap_string_insert, (MMAPString * a0, size_t a1, const char * a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_RET(MMAPString *, mmap_string_insert_c, (MMAPString * a0, size_t a1, char a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_RET(MMAPString *, mmap_string_erase, (MMAPString * a0, size_t a1, size_t a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_VOID(mmap_string_set_ceil, (size_t a0), (a0))
LIBETPAN_WRAP_RET(int, mmap_string_ref, (MMAPString * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mmap_string_unref, (char * a0), (a0), 0)
LIBETPAN_WRAP_RET(char *, mailstream_read_line, (mailstream * a0, MMAPString * a1), (a0, a1), NULL)
LIBETPAN_WRAP_RET(char *, mailstream_read_line_append, (mailstream * a0, MMAPString * a1), (a0, a1), NULL)
LIBETPAN_WRAP_RET(char *, mailstream_read_line_remove_eol, (mailstream * a0, MMAPString * a1), (a0, a1), NULL)
LIBETPAN_WRAP_RET(char *, mailstream_read_multiline, (mailstream * a0, size_t a1, MMAPString * a2, MMAPString * a3, size_t a4, progress_function (*a5), mailprogress_function (*a6), void * a7), (a0, a1, a2, a3, a4, a5, a6, a7), NULL)
LIBETPAN_WRAP_RET(int, mailstream_is_end_multiline, (const char * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailstream_send_data_crlf, (mailstream * a0, const char * a1, size_t a2, size_t a3, progress_function (*a4)), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(int, mailstream_send_data_crlf_with_context, (mailstream * a0, const char * a1, size_t a2, mailprogress_function (*a3), void * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(int, mailstream_send_data, (mailstream * a0, const char * a1, size_t a2, size_t a3, progress_function (*a4)), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(int, mailstream_send_data_with_context, (mailstream * a0, const char * a1, size_t a2, mailprogress_function (*a3), void * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(size_t, mailstream_get_data_crlf_size, (const char * a0, size_t a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(mailstream_low *, mailstream_low_socket_open, (int a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailstream_socket_set_use_read, (mailstream * a0, int a1), (a0, a1))
LIBETPAN_WRAP_RET(mailstream *, mailstream_socket_open, (int a0), (a0), NULL)
LIBETPAN_WRAP_RET(mailstream *, mailstream_socket_open_timeout, (int a0, time_t a1), (a0, a1), NULL)
LIBETPAN_WRAP_RET(mailstream_low *, mailstream_low_ssl_open, (int a0), (a0), NULL)
LIBETPAN_WRAP_RET(mailstream_low *, mailstream_low_ssl_open_timeout, (int a0, time_t a1), (a0, a1), NULL)
LIBETPAN_WRAP_RET(mailstream_low *, mailstream_low_tls_open, (int a0), (a0), NULL)
LIBETPAN_WRAP_RET(mailstream_low *, mailstream_low_tls_open_timeout, (int a0, time_t a1), (a0, a1), NULL)
LIBETPAN_WRAP_RET(mailstream *, mailstream_ssl_open, (int a0), (a0), NULL)
LIBETPAN_WRAP_RET(mailstream *, mailstream_ssl_open_timeout, (int a0, time_t a1), (a0, a1), NULL)
LIBETPAN_WRAP_RET(mailstream *, mailstream_ssl_open_with_callback, (int a0, void (*a1) (struct mailstream_ssl_context *, void *), void * a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_RET(mailstream *, mailstream_ssl_open_with_callback_timeout, (int a0, time_t a1, void (*a2) (struct mailstream_ssl_context *, void *), void * a3), (a0, a1, a2, a3), NULL)
LIBETPAN_WRAP_VOID(mailstream_gnutls_init_not_required, (), ())
LIBETPAN_WRAP_VOID(mailstream_openssl_init_not_required, (), ())
LIBETPAN_WRAP_VOID(mailstream_ssl_init_not_required, (), ())
LIBETPAN_WRAP_RET(ssize_t, mailstream_ssl_get_certificate, (mailstream * a0, unsigned char ** a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(mailstream_low *, mailstream_low_ssl_open_with_callback, (int a0, void (*a1) (struct mailstream_ssl_context *, void *), void * a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_RET(mailstream_low *, mailstream_low_ssl_open_with_callback_timeout, (int a0, time_t a1, void (*a2) (struct mailstream_ssl_context *, void *), void * a3), (a0, a1, a2, a3), NULL)
LIBETPAN_WRAP_RET(mailstream_low *, mailstream_low_tls_open_with_callback, (int a0, void (*a1) (struct mailstream_ssl_context *, void *), void * a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_RET(mailstream_low *, mailstream_low_tls_open_with_callback_timeout, (int a0, time_t a1, void (*a2) (struct mailstream_ssl_context *, void *), void * a3), (a0, a1, a2, a3), NULL)
LIBETPAN_WRAP_RET(int, mailstream_ssl_set_client_certicate, (struct mailstream_ssl_context * a0, char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailstream_ssl_set_client_certificate_data, (struct mailstream_ssl_context * a0, unsigned char * a1, size_t a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailstream_ssl_set_client_private_key_data, (struct mailstream_ssl_context * a0, unsigned char * a1, size_t a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailstream_ssl_set_server_certicate, (struct mailstream_ssl_context * a0, char * a1, char * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailstream_ssl_set_server_name, (struct mailstream_ssl_context * a0, char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(void *, mailstream_ssl_get_openssl_ssl_ctx, (struct mailstream_ssl_context * a0), (a0), NULL)
LIBETPAN_WRAP_RET(int, mailstream_ssl_get_fd, (struct mailstream_ssl_context * a0), (a0), 0)
LIBETPAN_WRAP_RET(mailstream *, mailstream_cfstream_open, (const char * a0, int16_t a1), (a0, a1), NULL)
LIBETPAN_WRAP_RET(mailstream *, mailstream_cfstream_open_timeout, (const char * a0, int16_t a1, time_t a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_RET(mailstream *, mailstream_cfstream_open_voip, (const char * a0, int16_t a1, int a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_RET(mailstream *, mailstream_cfstream_open_voip_timeout, (const char * a0, int16_t a1, int a2, time_t a3), (a0, a1, a2, a3), NULL)
LIBETPAN_WRAP_RET(mailstream_low *, mailstream_low_cfstream_open, (const char * a0, int16_t a1), (a0, a1), NULL)
LIBETPAN_WRAP_RET(mailstream_low *, mailstream_low_cfstream_open_timeout, (const char * a0, int16_t a1, time_t a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_RET(mailstream_low *, mailstream_low_cfstream_open_voip, (const char * a0, int16_t a1, int a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_RET(mailstream_low *, mailstream_low_cfstream_open_voip_timeout, (const char * a0, int16_t a1, int a2, time_t a3), (a0, a1, a2, a3), NULL)
LIBETPAN_WRAP_VOID(mailstream_cfstream_set_ssl_verification_mask, (mailstream * a0, int a1), (a0, a1))
LIBETPAN_WRAP_VOID(mailstream_cfstream_set_ssl_peer_name, (mailstream * a0, const char * a1), (a0, a1))
LIBETPAN_WRAP_VOID(mailstream_cfstream_set_ssl_is_server, (mailstream * a0, int a1), (a0, a1))
LIBETPAN_WRAP_VOID(mailstream_cfstream_set_ssl_level, (mailstream * a0, int a1), (a0, a1))
LIBETPAN_WRAP_RET(int, mailstream_cfstream_set_ssl_enabled, (mailstream * a0, int a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailstream_cfstream_is_ssl_enabled, (mailstream * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailstream_cfstream_wait_idle, (mailstream * a0, int a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailstream_low_cfstream_wait_idle, (mailstream_low * a0, int a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(mailstream *, mailstream_new, (mailstream_low * a0, size_t a1), (a0, a1), NULL)
LIBETPAN_WRAP_RET(ssize_t, mailstream_write, (mailstream * a0, const void * a1, size_t a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(ssize_t, mailstream_read, (mailstream * a0, void * a1, size_t a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailstream_close, (mailstream * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailstream_flush, (mailstream * a0), (a0), 0)
LIBETPAN_WRAP_RET(ssize_t, mailstream_feed_read_buffer, (mailstream * a0), (a0), 0)
LIBETPAN_WRAP_VOID(mailstream_log_error, (mailstream * a0, char * a1, size_t a2), (a0, a1, a2))
LIBETPAN_WRAP_RET(mailstream_low *, mailstream_get_low, (mailstream * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailstream_set_low, (mailstream * a0, mailstream_low * a1), (a0, a1))
LIBETPAN_WRAP_VOID(mailstream_cancel, (mailstream * a0), (a0))
LIBETPAN_WRAP_VOID(mailstream_set_privacy, (mailstream * a0, int a1), (a0, a1))
LIBETPAN_WRAP_VOID(mailstream_set_logger, (mailstream * a0, void (*a1) (mailstream *, int, const char *, size_t, void *), void * a2), (a0, a1, a2))
LIBETPAN_WRAP_RET(int, mailstream_wait_idle, (mailstream * a0, int a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailstream_setup_idle, (mailstream * a0), (a0), 0)
LIBETPAN_WRAP_VOID(mailstream_unsetup_idle, (mailstream * a0), (a0))
LIBETPAN_WRAP_VOID(mailstream_interrupt_idle, (mailstream * a0), (a0))
LIBETPAN_WRAP_RET(carray *, mailstream_get_certificate_chain, (mailstream * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailstream_certificate_chain_free, (carray * a0), (a0))
LIBETPAN_WRAP_RET(clist *, clist_new, (), (), NULL)
LIBETPAN_WRAP_VOID(clist_free, (clist * a0), (a0))
LIBETPAN_WRAP_RET(int, clist_insert_before, (clist * a0, clistiter * a1, void * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, clist_insert_after, (clist * a0, clistiter * a1, void * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(clistiter *, clist_delete, (clist * a0, clistiter * a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(clist_foreach, (clist * a0, clist_func a1, void * a2), (a0, a1, a2))
LIBETPAN_WRAP_VOID(clist_concat, (clist * a0, clist * a1), (a0, a1))
LIBETPAN_WRAP_RET(void *, clist_nth_data, (clist * a0, int a1), (a0, a1), NULL)
LIBETPAN_WRAP_RET(clistiter *, clist_nth, (clist * a0, int a1), (a0, a1), NULL)
LIBETPAN_WRAP_RET(struct mailimf_date_time *, mailimf_date_time_new, (int a0, int a1, int a2, int a3, int a4, int a5, int a6), (a0, a1, a2, a3, a4, a5, a6), NULL)
LIBETPAN_WRAP_VOID(mailimf_date_time_free, (struct mailimf_date_time * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimf_address *, mailimf_address_new, (int a0, struct mailimf_mailbox * a1, struct mailimf_group * a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_VOID(mailimf_address_free, (struct mailimf_address * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimf_mailbox *, mailimf_mailbox_new, (char * a0, char * a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailimf_mailbox_free, (struct mailimf_mailbox * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimf_group *, mailimf_group_new, (char * a0, struct mailimf_mailbox_list * a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailimf_group_free, (struct mailimf_group * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimf_mailbox_list *, mailimf_mailbox_list_new, (clist * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailimf_mailbox_list_free, (struct mailimf_mailbox_list * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimf_address_list *, mailimf_address_list_new, (clist * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailimf_address_list_free, (struct mailimf_address_list * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimf_body *, mailimf_body_new, (const char * a0, size_t a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailimf_body_free, (struct mailimf_body * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimf_message *, mailimf_message_new, (struct mailimf_fields * a0, struct mailimf_body * a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailimf_message_free, (struct mailimf_message * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimf_fields *, mailimf_fields_new, (clist * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailimf_fields_free, (struct mailimf_fields * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimf_field *, mailimf_field_new, (int a0, struct mailimf_return * a1, struct mailimf_orig_date * a2, struct mailimf_from * a3, struct mailimf_sender * a4, struct mailimf_to * a5, struct mailimf_cc * a6, struct mailimf_bcc * a7, struct mailimf_message_id * a8, struct mailimf_orig_date * a9, struct mailimf_from * a10, struct mailimf_sender * a11, struct mailimf_reply_to * a12, struct mailimf_to * a13, struct mailimf_cc * a14, struct mailimf_bcc * a15, struct mailimf_message_id * a16, struct mailimf_in_reply_to * a17, struct mailimf_references * a18, struct mailimf_subject * a19, struct mailimf_comments * a20, struct mailimf_keywords * a21, struct mailimf_optional_field * a22), (a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15, a16, a17, a18, a19, a20, a21, a22), NULL)
LIBETPAN_WRAP_VOID(mailimf_field_free, (struct mailimf_field * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimf_orig_date *, mailimf_orig_date_new, (struct mailimf_date_time * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailimf_orig_date_free, (struct mailimf_orig_date * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimf_from *, mailimf_from_new, (struct mailimf_mailbox_list * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailimf_from_free, (struct mailimf_from * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimf_sender *, mailimf_sender_new, (struct mailimf_mailbox * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailimf_sender_free, (struct mailimf_sender * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimf_reply_to *, mailimf_reply_to_new, (struct mailimf_address_list * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailimf_reply_to_free, (struct mailimf_reply_to * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimf_to *, mailimf_to_new, (struct mailimf_address_list * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailimf_to_free, (struct mailimf_to * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimf_cc *, mailimf_cc_new, (struct mailimf_address_list * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailimf_cc_free, (struct mailimf_cc * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimf_bcc *, mailimf_bcc_new, (struct mailimf_address_list * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailimf_bcc_free, (struct mailimf_bcc * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimf_message_id *, mailimf_message_id_new, (char * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailimf_message_id_free, (struct mailimf_message_id * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimf_in_reply_to *, mailimf_in_reply_to_new, (clist * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailimf_in_reply_to_free, (struct mailimf_in_reply_to * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimf_references *, mailimf_references_new, (clist * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailimf_references_free, (struct mailimf_references * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimf_subject *, mailimf_subject_new, (char * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailimf_subject_free, (struct mailimf_subject * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimf_comments *, mailimf_comments_new, (char * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailimf_comments_free, (struct mailimf_comments * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimf_keywords *, mailimf_keywords_new, (clist * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailimf_keywords_free, (struct mailimf_keywords * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimf_return *, mailimf_return_new, (struct mailimf_path * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailimf_return_free, (struct mailimf_return * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimf_path *, mailimf_path_new, (char * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailimf_path_free, (struct mailimf_path * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimf_optional_field *, mailimf_optional_field_new, (char * a0, char * a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailimf_optional_field_free, (struct mailimf_optional_field * a0), (a0))
LIBETPAN_WRAP_VOID(mailimf_atom_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailimf_dot_atom_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailimf_dot_atom_text_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailimf_quoted_string_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailimf_word_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailimf_phrase_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailimf_unstructured_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailimf_angle_addr_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailimf_display_name_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailimf_addr_spec_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailimf_local_part_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailimf_domain_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailimf_domain_literal_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailimf_msg_id_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailimf_id_left_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailimf_id_right_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailimf_no_fold_quote_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailimf_no_fold_literal_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailimf_field_name_free, (char * a0), (a0))
LIBETPAN_WRAP_RET(int, mailimf_string_write_driver, (int (*a0) (void *, const char *, size_t), void * a1, int * a2, const char * a3, size_t a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(int, mailimf_fields_write_driver, (int (*a0) (void *, const char *, size_t), void * a1, int * a2, struct mailimf_fields * a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailimf_envelope_fields_write_driver, (int (*a0) (void *, const char *, size_t), void * a1, int * a2, struct mailimf_fields * a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailimf_field_write_driver, (int (*a0) (void *, const char *, size_t), void * a1, int * a2, struct mailimf_field * a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailimf_quoted_string_write_driver, (int (*a0) (void *, const char *, size_t), void * a1, int * a2, const char * a3, size_t a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(int, mailimf_address_list_write_driver, (int (*a0) (void *, const char *, size_t), void * a1, int * a2, struct mailimf_address_list * a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailimf_mailbox_list_write_driver, (int (*a0) (void *, const char *, size_t), void * a1, int * a2, struct mailimf_mailbox_list * a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailimf_header_string_write_driver, (int (*a0) (void *, const char *, size_t), void * a1, int * a2, const char * a3, size_t a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(int, mailimf_string_write_file, (FILE * a0, int * a1, const char * a2, size_t a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailimf_fields_write_file, (FILE * a0, int * a1, struct mailimf_fields * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailimf_envelope_fields_write_file, (FILE * a0, int * a1, struct mailimf_fields * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailimf_field_write_file, (FILE * a0, int * a1, struct mailimf_field * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailimf_quoted_string_write_file, (FILE * a0, int * a1, const char * a2, size_t a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailimf_address_list_write_file, (FILE * a0, int * a1, struct mailimf_address_list * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailimf_mailbox_list_write_file, (FILE * a0, int * a1, struct mailimf_mailbox_list * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailimf_header_string_write_file, (FILE * a0, int * a1, const char * a2, size_t a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailimf_string_write, (FILE * a0, int * a1, const char * a2, size_t a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailimf_fields_write, (FILE * a0, int * a1, struct mailimf_fields * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailimf_envelope_fields_write, (FILE * a0, int * a1, struct mailimf_fields * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailimf_field_write, (FILE * a0, int * a1, struct mailimf_field * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailimf_quoted_string_write, (FILE * a0, int * a1, const char * a2, size_t a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailimf_address_list_write, (FILE * a0, int * a1, struct mailimf_address_list * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailimf_mailbox_list_write, (FILE * a0, int * a1, struct mailimf_mailbox_list * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailimf_header_string_write, (FILE * a0, int * a1, const char * a2, size_t a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailimf_string_write_mem, (MMAPString * a0, int * a1, const char * a2, size_t a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailimf_fields_write_mem, (MMAPString * a0, int * a1, struct mailimf_fields * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailimf_envelope_fields_write_mem, (MMAPString * a0, int * a1, struct mailimf_fields * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailimf_field_write_mem, (MMAPString * a0, int * a1, struct mailimf_field * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailimf_quoted_string_write_mem, (MMAPString * a0, int * a1, const char * a2, size_t a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailimf_address_list_write_mem, (MMAPString * a0, int * a1, struct mailimf_address_list * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailimf_mailbox_list_write_mem, (MMAPString * a0, int * a1, struct mailimf_mailbox_list * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailimf_header_string_write_mem, (MMAPString * a0, int * a1, const char * a2, size_t a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(struct mailimf_mailbox_list *, mailimf_mailbox_list_new_empty, (), (), NULL)
LIBETPAN_WRAP_RET(int, mailimf_mailbox_list_add, (struct mailimf_mailbox_list * a0, struct mailimf_mailbox * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailimf_mailbox_list_add_parse, (struct mailimf_mailbox_list * a0, char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailimf_mailbox_list_add_mb, (struct mailimf_mailbox_list * a0, char * a1, char * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(struct mailimf_address_list *, mailimf_address_list_new_empty, (), (), NULL)
LIBETPAN_WRAP_RET(int, mailimf_address_list_add, (struct mailimf_address_list * a0, struct mailimf_address * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailimf_address_list_add_parse, (struct mailimf_address_list * a0, char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailimf_address_list_add_mb, (struct mailimf_address_list * a0, char * a1, char * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailimf_resent_fields_add_data, (struct mailimf_fields * a0, struct mailimf_date_time * a1, struct mailimf_mailbox_list * a2, struct mailimf_mailbox * a3, struct mailimf_address_list * a4, struct mailimf_address_list * a5, struct mailimf_address_list * a6, char * a7), (a0, a1, a2, a3, a4, a5, a6, a7), 0)
LIBETPAN_WRAP_RET(struct mailimf_fields *, mailimf_resent_fields_new_with_data_all, (struct mailimf_date_time * a0, struct mailimf_mailbox_list * a1, struct mailimf_mailbox * a2, struct mailimf_address_list * a3, struct mailimf_address_list * a4, struct mailimf_address_list * a5, char * a6), (a0, a1, a2, a3, a4, a5, a6), NULL)
LIBETPAN_WRAP_RET(struct mailimf_fields *, mailimf_resent_fields_new_with_data, (struct mailimf_mailbox_list * a0, struct mailimf_mailbox * a1, struct mailimf_address_list * a2, struct mailimf_address_list * a3, struct mailimf_address_list * a4), (a0, a1, a2, a3, a4), NULL)
LIBETPAN_WRAP_RET(struct mailimf_fields *, mailimf_fields_new_empty, (), (), NULL)
LIBETPAN_WRAP_RET(int, mailimf_fields_add, (struct mailimf_fields * a0, struct mailimf_field * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailimf_fields_add_data, (struct mailimf_fields * a0, struct mailimf_date_time * a1, struct mailimf_mailbox_list * a2, struct mailimf_mailbox * a3, struct mailimf_address_list * a4, struct mailimf_address_list * a5, struct mailimf_address_list * a6, struct mailimf_address_list * a7, char * a8, clist * a9, clist * a10, char * a11), (a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11), 0)
LIBETPAN_WRAP_RET(struct mailimf_fields *, mailimf_fields_new_with_data_all, (struct mailimf_date_time * a0, struct mailimf_mailbox_list * a1, struct mailimf_mailbox * a2, struct mailimf_address_list * a3, struct mailimf_address_list * a4, struct mailimf_address_list * a5, struct mailimf_address_list * a6, char * a7, clist * a8, clist * a9, char * a10), (a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10), NULL)
LIBETPAN_WRAP_RET(struct mailimf_fields *, mailimf_fields_new_with_data, (struct mailimf_mailbox_list * a0, struct mailimf_mailbox * a1, struct mailimf_address_list * a2, struct mailimf_address_list * a3, struct mailimf_address_list * a4, struct mailimf_address_list * a5, clist * a6, clist * a7, char * a8), (a0, a1, a2, a3, a4, a5, a6, a7, a8), NULL)
LIBETPAN_WRAP_RET(char *, mailimf_get_message_id, (), (), NULL)
LIBETPAN_WRAP_RET(struct mailimf_date_time *, mailimf_get_current_date, (), (), NULL)
LIBETPAN_WRAP_RET(struct mailimf_date_time *, mailimf_get_date, (time_t a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailimf_single_fields_init, (struct mailimf_single_fields * a0, struct mailimf_fields * a1), (a0, a1))
LIBETPAN_WRAP_RET(struct mailimf_single_fields *, mailimf_single_fields_new, (struct mailimf_fields * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailimf_single_fields_free, (struct mailimf_single_fields * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimf_field *, mailimf_field_new_custom, (char * a0, char * a1), (a0, a1), NULL)
LIBETPAN_WRAP_RET(int, mailimf_message_parse, (const char * a0, size_t a1, size_t * a2, struct mailimf_message ** a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailimf_body_parse, (const char * a0, size_t a1, size_t * a2, struct mailimf_body ** a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailimf_fields_parse, (const char * a0, size_t a1, size_t * a2, struct mailimf_fields ** a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailimf_mailbox_list_parse, (const char * a0, size_t a1, size_t * a2, struct mailimf_mailbox_list ** a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailimf_address_list_parse, (const char * a0, size_t a1, size_t * a2, struct mailimf_address_list ** a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailimf_address_parse, (const char * a0, size_t a1, size_t * a2, struct mailimf_address ** a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailimf_mailbox_parse, (const char * a0, size_t a1, size_t * a2, struct mailimf_mailbox ** a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailimf_date_time_parse, (const char * a0, size_t a1, size_t * a2, struct mailimf_date_time ** a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailimf_envelope_fields_parse, (const char * a0, size_t a1, size_t * a2, struct mailimf_fields ** a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailimf_ignore_field_parse, (const char * a0, size_t a1, size_t * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailimf_envelope_and_optional_fields_parse, (const char * a0, size_t a1, size_t * a2, struct mailimf_fields ** a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailimf_optional_fields_parse, (const char * a0, size_t a1, size_t * a2, struct mailimf_fields ** a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailimf_fws_parse, (const char * a0, size_t a1, size_t * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailimf_cfws_parse, (const char * a0, size_t a1, size_t * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailimf_char_parse, (const char * a0, size_t a1, size_t * a2, char a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailimf_unstrict_char_parse, (const char * a0, size_t a1, size_t * a2, char a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailimf_crlf_parse, (const char * a0, size_t a1, size_t * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailimf_custom_string_parse, (const char * a0, size_t a1, size_t * a2, char ** a3, int (*a4) (char)), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(int, mailimf_token_case_insensitive_len_parse, (const char * a0, size_t a1, size_t * a2, char * a3, size_t a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(int, mailimf_quoted_string_parse, (const char * a0, size_t a1, size_t * a2, char ** a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailimf_number_parse, (const char * a0, size_t a1, size_t * a2, uint32_t * a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailimf_msg_id_parse, (const char * a0, size_t a1, size_t * a2, char ** a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailimf_msg_id_list_parse, (const char * a0, size_t a1, size_t * a2, clist ** a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailimf_word_parse, (const char * a0, size_t a1, size_t * a2, char ** a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailimf_atom_parse, (const char * a0, size_t a1, size_t * a2, char ** a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailimf_fws_atom_parse, (const char * a0, size_t a1, size_t * a2, char ** a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailimf_fws_word_parse, (const char * a0, size_t a1, size_t * a2, char ** a3, int * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(int, mailimf_fws_quoted_string_parse, (const char * a0, size_t a1, size_t * a2, char ** a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailimf_references_parse, (const char * a0, size_t a1, size_t * a2, struct mailimf_references ** a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_VOID(mailmime_attribute_free, (char * a0), (a0))
LIBETPAN_WRAP_RET(struct mailmime_composite_type *, mailmime_composite_type_new, (int a0, char * a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailmime_composite_type_free, (struct mailmime_composite_type * a0), (a0))
LIBETPAN_WRAP_RET(struct mailmime_content *, mailmime_content_new, (struct mailmime_type * a0, char * a1, clist * a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_VOID(mailmime_content_free, (struct mailmime_content * a0), (a0))
LIBETPAN_WRAP_VOID(mailmime_description_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailmime_location_free, (char * a0), (a0))
LIBETPAN_WRAP_RET(struct mailmime_discrete_type *, mailmime_discrete_type_new, (int a0, char * a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailmime_discrete_type_free, (struct mailmime_discrete_type * a0), (a0))
LIBETPAN_WRAP_VOID(mailmime_encoding_free, (struct mailmime_mechanism * a0), (a0))
LIBETPAN_WRAP_VOID(mailmime_extension_token_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailmime_id_free, (char * a0), (a0))
LIBETPAN_WRAP_RET(struct mailmime_mechanism *, mailmime_mechanism_new, (int a0, char * a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailmime_mechanism_free, (struct mailmime_mechanism * a0), (a0))
LIBETPAN_WRAP_RET(struct mailmime_parameter *, mailmime_parameter_new, (char * a0, char * a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailmime_parameter_free, (struct mailmime_parameter * a0), (a0))
LIBETPAN_WRAP_VOID(mailmime_subtype_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailmime_token_free, (char * a0), (a0))
LIBETPAN_WRAP_RET(struct mailmime_type *, mailmime_type_new, (int a0, struct mailmime_discrete_type * a1, struct mailmime_composite_type * a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_VOID(mailmime_type_free, (struct mailmime_type * a0), (a0))
LIBETPAN_WRAP_VOID(mailmime_value_free, (char * a0), (a0))
LIBETPAN_WRAP_RET(struct mailmime_language *, mailmime_language_new, (clist * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailmime_language_free, (struct mailmime_language * a0), (a0))
LIBETPAN_WRAP_RET(struct mailmime_field *, mailmime_field_new, (int a0, struct mailmime_content * a1, struct mailmime_mechanism * a2, char * a3, char * a4, uint32_t a5, struct mailmime_disposition * a6, struct mailmime_language * a7, char * a8), (a0, a1, a2, a3, a4, a5, a6, a7, a8), NULL)
LIBETPAN_WRAP_VOID(mailmime_field_free, (struct mailmime_field * a0), (a0))
LIBETPAN_WRAP_RET(struct mailmime_fields *, mailmime_fields_new, (clist * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailmime_fields_free, (struct mailmime_fields * a0), (a0))
LIBETPAN_WRAP_RET(struct mailmime_multipart_body *, mailmime_multipart_body_new, (clist * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailmime_multipart_body_free, (struct mailmime_multipart_body * a0), (a0))
LIBETPAN_WRAP_RET(struct mailmime_data *, mailmime_data_new, (int a0, int a1, int a2, const char * a3, size_t a4, char * a5), (a0, a1, a2, a3, a4, a5), NULL)
LIBETPAN_WRAP_VOID(mailmime_data_free, (struct mailmime_data * a0), (a0))
LIBETPAN_WRAP_RET(struct mailmime *, mailmime_new, (int a0, const char * a1, size_t a2, struct mailmime_fields * a3, struct mailmime_content * a4, struct mailmime_data * a5, struct mailmime_data * a6, struct mailmime_data * a7, clist * a8, struct mailimf_fields * a9, struct mailmime * a10), (a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10), NULL)
LIBETPAN_WRAP_VOID(mailmime_free, (struct mailmime * a0), (a0))
LIBETPAN_WRAP_RET(struct mailmime_encoded_word *, mailmime_encoded_word_new, (char * a0, char * a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailmime_encoded_word_free, (struct mailmime_encoded_word * a0), (a0))
LIBETPAN_WRAP_VOID(mailmime_charset_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailmime_encoded_text_free, (char * a0), (a0))
LIBETPAN_WRAP_RET(struct mailmime_disposition *, mailmime_disposition_new, (struct mailmime_disposition_type * a0, clist * a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailmime_disposition_free, (struct mailmime_disposition * a0), (a0))
LIBETPAN_WRAP_RET(struct mailmime_disposition_type *, mailmime_disposition_type_new, (int a0, char * a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailmime_disposition_type_free, (struct mailmime_disposition_type * a0), (a0))
LIBETPAN_WRAP_RET(struct mailmime_disposition_parm *, mailmime_disposition_parm_new, (int a0, char * a1, char * a2, char * a3, char * a4, size_t a5, struct mailmime_parameter * a6), (a0, a1, a2, a3, a4, a5, a6), NULL)
LIBETPAN_WRAP_VOID(mailmime_disposition_parm_free, (struct mailmime_disposition_parm * a0), (a0))
LIBETPAN_WRAP_VOID(mailmime_filename_parm_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailmime_creation_date_parm_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailmime_modification_date_parm_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailmime_read_date_parm_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailmime_quoted_date_time_free, (char * a0), (a0))
LIBETPAN_WRAP_RET(struct mailmime_section *, mailmime_section_new, (clist * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailmime_section_free, (struct mailmime_section * a0), (a0))
LIBETPAN_WRAP_VOID(mailmime_decoded_part_free, (char * a0), (a0))
LIBETPAN_WRAP_RET(int, mailmime_transfer_encoding_get, (struct mailmime_fields * a0), (a0), 0)
LIBETPAN_WRAP_RET(struct mailmime_disposition *, mailmime_disposition_new_filename, (int a0, char * a1), (a0, a1), NULL)
LIBETPAN_WRAP_RET(struct mailmime_fields *, mailmime_fields_new_empty, (), (), NULL)
LIBETPAN_WRAP_RET(int, mailmime_fields_add, (struct mailmime_fields * a0, struct mailmime_field * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(struct mailmime_fields *, mailmime_fields_new_with_data, (struct mailmime_mechanism * a0, char * a1, char * a2, struct mailmime_disposition * a3, struct mailmime_language * a4), (a0, a1, a2, a3, a4), NULL)
LIBETPAN_WRAP_RET(struct mailmime_fields *, mailmime_fields_new_with_version, (struct mailmime_mechanism * a0, char * a1, char * a2, struct mailmime_disposition * a3, struct mailmime_language * a4), (a0, a1, a2, a3, a4), NULL)
LIBETPAN_WRAP_RET(struct mailmime_content *, mailmime_get_content_message, (), (), NULL)
LIBETPAN_WRAP_RET(struct mailmime_content *, mailmime_get_content_text, (), (), NULL)
LIBETPAN_WRAP_RET(struct mailmime_data *, mailmime_data_new_data, (int a0, int a1, const char * a2, size_t a3), (a0, a1, a2, a3), NULL)
LIBETPAN_WRAP_RET(struct mailmime_data *, mailmime_data_new_file, (int a0, int a1, char * a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_RET(struct mailmime *, mailmime_new_message_data, (struct mailmime * a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailmime *, mailmime_new_empty, (struct mailmime_content * a0, struct mailmime_fields * a1), (a0, a1), NULL)
LIBETPAN_WRAP_RET(int, mailmime_new_with_content, (const char * a0, struct mailmime_fields * a1, struct mailmime ** a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailmime_set_preamble_file, (struct mailmime * a0, char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailmime_set_epilogue_file, (struct mailmime * a0, char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailmime_set_preamble_text, (struct mailmime * a0, char * a1, size_t a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailmime_set_epilogue_text, (struct mailmime * a0, char * a1, size_t a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailmime_set_body_file, (struct mailmime * a0, char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailmime_set_body_text, (struct mailmime * a0, char * a1, size_t a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailmime_add_part, (struct mailmime * a0, struct mailmime * a1), (a0, a1), 0)
LIBETPAN_WRAP_VOID(mailmime_remove_part, (struct mailmime * a0), (a0))
LIBETPAN_WRAP_VOID(mailmime_set_imf_fields, (struct mailmime * a0, struct mailimf_fields * a1), (a0, a1))
LIBETPAN_WRAP_RET(struct mailmime_disposition *, mailmime_disposition_new_with_data, (int a0, char * a1, char * a2, char * a3, char * a4, size_t a5), (a0, a1, a2, a3, a4, a5), NULL)
LIBETPAN_WRAP_VOID(mailmime_single_fields_init, (struct mailmime_single_fields * a0, struct mailmime_fields * a1, struct mailmime_content * a2), (a0, a1, a2))
LIBETPAN_WRAP_RET(struct mailmime_single_fields *, mailmime_single_fields_new, (struct mailmime_fields * a0, struct mailmime_content * a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailmime_single_fields_free, (struct mailmime_single_fields * a0), (a0))
LIBETPAN_WRAP_RET(int, mailmime_smart_add_part, (struct mailmime * a0, struct mailmime * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailmime_smart_remove_part, (struct mailmime * a0), (a0), 0)
LIBETPAN_WRAP_RET(struct mailmime_content *, mailmime_content_new_with_str, (const char * a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailmime_fields *, mailmime_fields_new_encoding, (int a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailmime *, mailmime_multiple_new, (const char * a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailmime_fields *, mailmime_fields_new_filename, (int a0, char * a1, int a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_RET(struct mailmime_parameter *, mailmime_param_new_with_data, (char * a0, char * a1), (a0, a1), NULL)
LIBETPAN_WRAP_RET(char *, mailmime_generate_boundary, (), (), NULL)
LIBETPAN_WRAP_RET(char *, mailmime_content_charset_get, (struct mailmime_content * a0), (a0), NULL)
LIBETPAN_WRAP_RET(char *, mailmime_content_param_get, (struct mailmime_content * a0, char * a1), (a0, a1), NULL)
LIBETPAN_WRAP_RET(int, mailmime_parse, (const char * a0, size_t a1, size_t * a2, struct mailmime ** a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailmime_get_section, (struct mailmime * a0, struct mailmime_section * a1, struct mailmime ** a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(char *, mailmime_extract_boundary, (struct mailmime_content * a0), (a0), NULL)
LIBETPAN_WRAP_RET(int, mailmime_base64_body_parse, (const char * a0, size_t a1, size_t * a2, char ** a3, size_t * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(int, mailmime_quoted_printable_body_parse, (const char * a0, size_t a1, size_t * a2, char ** a3, size_t * a4, int a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN_WRAP_RET(int, mailmime_binary_body_parse, (const char * a0, size_t a1, size_t * a2, char ** a3, size_t * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(int, mailmime_part_parse, (const char * a0, size_t a1, size_t * a2, int a3, char ** a4, size_t * a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN_WRAP_RET(int, mailmime_part_parse_partial, (const char * a0, size_t a1, size_t * a2, int a3, char ** a4, size_t * a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN_WRAP_RET(int, mailmime_get_section_id, (struct mailmime * a0, struct mailmime_section ** a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailmime_encoded_phrase_parse, (const char * a0, const char * a1, size_t a2, size_t * a3, const char * a4, char ** a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN_WRAP_RET(int, mailmime_encoded_word_parse, (const char * a0, size_t a1, size_t * a2, struct mailmime_encoded_word ** a3, int * a4, int * a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN_WRAP_RET(int, mailmime_disposition_parse, (const char * a0, size_t a1, size_t * a2, struct mailmime_disposition ** a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailmime_disposition_type_parse, (const char * a0, size_t a1, size_t * a2, struct mailmime_disposition_type ** a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailmime_disposition_guess_type, (const char * a0, size_t a1, size_t a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailmime_fields_write_file, (FILE * a0, int * a1, struct mailmime_fields * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailmime_content_write_file, (FILE * a0, int * a1, struct mailmime_content * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailmime_content_type_write_file, (FILE * a0, int * a1, struct mailmime_content * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailmime_write_file, (FILE * a0, int * a1, struct mailmime * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailmime_quoted_printable_write_file, (FILE * a0, int * a1, int a2, const char * a3, size_t a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(int, mailmime_base64_write_file, (FILE * a0, int * a1, const char * a2, size_t a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailmime_data_write_file, (FILE * a0, int * a1, struct mailmime_data * a2, int a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailmime_fields_write, (FILE * a0, int * a1, struct mailmime_fields * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailmime_content_write, (FILE * a0, int * a1, struct mailmime_content * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailmime_content_type_write, (FILE * a0, int * a1, struct mailmime_content * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailmime_write, (FILE * a0, int * a1, struct mailmime * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailmime_quoted_printable_write, (FILE * a0, int * a1, int a2, const char * a3, size_t a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(int, mailmime_base64_write, (FILE * a0, int * a1, const char * a2, size_t a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailmime_data_write, (FILE * a0, int * a1, struct mailmime_data * a2, int a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailmime_fields_write_mem, (MMAPString * a0, int * a1, struct mailmime_fields * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailmime_content_write_mem, (MMAPString * a0, int * a1, struct mailmime_content * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailmime_content_type_write_mem, (MMAPString * a0, int * a1, struct mailmime_content * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailmime_write_mem, (MMAPString * a0, int * a1, struct mailmime * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailmime_quoted_printable_write_mem, (MMAPString * a0, int * a1, int a2, const char * a3, size_t a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(int, mailmime_base64_write_mem, (MMAPString * a0, int * a1, const char * a2, size_t a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailmime_data_write_mem, (MMAPString * a0, int * a1, struct mailmime_data * a2, int a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailmime_fields_write_driver, (int (*a0) (void *, const char *, size_t), void * a1, int * a2, struct mailmime_fields * a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailmime_content_write_driver, (int (*a0) (void *, const char *, size_t), void * a1, int * a2, struct mailmime_content * a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailmime_content_type_write_driver, (int (*a0) (void *, const char *, size_t), void * a1, int * a2, struct mailmime_content * a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailmime_write_driver, (int (*a0) (void *, const char *, size_t), void * a1, int * a2, struct mailmime * a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailmime_quoted_printable_write_driver, (int (*a0) (void *, const char *, size_t), void * a1, int * a2, int a3, const char * a4, size_t a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN_WRAP_RET(int, mailmime_base64_write_driver, (int (*a0) (void *, const char *, size_t), void * a1, int * a2, const char * a3, size_t a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(int, mailmime_data_write_driver, (int (*a0) (void *, const char *, size_t), void * a1, int * a2, struct mailmime_data * a3, int a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(int, mailmime_content_parse, (const char * a0, size_t a1, size_t * a2, struct mailmime_content ** a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailmime_description_parse, (const char * a0, size_t a1, size_t * a2, char ** a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailmime_location_parse, (const char * a0, size_t a1, size_t * a2, char ** a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailmime_encoding_parse, (const char * a0, size_t a1, size_t * a2, struct mailmime_mechanism ** a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailmime_field_parse, (struct mailimf_optional_field * a0, struct mailmime_field ** a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailmime_id_parse, (const char * a0, size_t a1, size_t * a2, char ** a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailmime_fields_parse, (struct mailimf_fields * a0, struct mailmime_fields ** a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailmime_version_parse, (const char * a0, size_t a1, size_t * a2, uint32_t * a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailmime_extension_token_parse, (const char * a0, size_t a1, size_t * a2, char ** a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailmime_parameter_parse, (const char * a0, size_t a1, size_t * a2, struct mailmime_parameter ** a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailmime_value_parse, (const char * a0, size_t a1, size_t * a2, char ** a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailmime_language_parse, (const char * a0, size_t a1, size_t * a2, struct mailmime_language ** a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(struct mailmessage_list *, mailmessage_list_new, (carray * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailmessage_list_free, (struct mailmessage_list * a0), (a0))
LIBETPAN_WRAP_RET(struct mail_list *, mail_list_new, (clist * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mail_list_free, (struct mail_list * a0), (a0))
LIBETPAN_WRAP_RET(struct mail_flags *, mail_flags_new, (uint32_t a0, clist * a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mail_flags_free, (struct mail_flags * a0), (a0))
LIBETPAN_WRAP_RET(struct mail_flags *, mail_flags_new_empty, (), (), NULL)
LIBETPAN_WRAP_RET(int32_t, mailimf_date_time_comp, (struct mailimf_date_time * a0, struct mailimf_date_time * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(struct mailmessage_tree *, mailmessage_tree_new, (char * a0, time_t a1, mailmessage * a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_VOID(mailmessage_tree_free, (struct mailmessage_tree * a0), (a0))
LIBETPAN_WRAP_VOID(mailmessage_tree_free_recursive, (struct mailmessage_tree * a0), (a0))
LIBETPAN_WRAP_RET(const char *, maildriver_strerror, (int a0), (a0), NULL)
LIBETPAN_WRAP_RET(void *, libetpan_malloc, (size_t a0), (a0), NULL)
LIBETPAN_WRAP_VOID(libetpan_free, (void * a0), (a0))
LIBETPAN_WRAP_RET(int, mail_flags_add_extension, (struct mail_flags * a0, char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mail_flags_remove_extension, (struct mail_flags * a0, char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mail_flags_has_extension, (struct mail_flags * a0, char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(mailsession *, mailsession_new, (mailsession_driver * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailsession_free, (mailsession * a0), (a0))
LIBETPAN_WRAP_RET(int, mailsession_parameters, (mailsession * a0, int a1, void * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailsession_connect_stream, (mailsession * a0, mailstream * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailsession_connect_path, (mailsession * a0, const char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailsession_starttls, (mailsession * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailsession_login, (mailsession * a0, const char * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailsession_logout, (mailsession * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailsession_noop, (mailsession * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailsession_build_folder_name, (mailsession * a0, const char * a1, const char * a2, char ** a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailsession_create_folder, (mailsession * a0, const char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailsession_delete_folder, (mailsession * a0, const char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailsession_rename_folder, (mailsession * a0, const char * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailsession_check_folder, (mailsession * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailsession_examine_folder, (mailsession * a0, const char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailsession_select_folder, (mailsession * a0, const char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailsession_expunge_folder, (mailsession * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailsession_status_folder, (mailsession * a0, const char * a1, uint32_t * a2, uint32_t * a3, uint32_t * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(int, mailsession_messages_number, (mailsession * a0, const char * a1, uint32_t * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailsession_recent_number, (mailsession * a0, const char * a1, uint32_t * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailsession_unseen_number, (mailsession * a0, const char * a1, uint32_t * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailsession_list_folders, (mailsession * a0, const char * a1, struct mail_list ** a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailsession_lsub_folders, (mailsession * a0, const char * a1, struct mail_list ** a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailsession_subscribe_folder, (mailsession * a0, const char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailsession_unsubscribe_folder, (mailsession * a0, const char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailsession_append_message, (mailsession * a0, const char * a1, size_t a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailsession_append_message_flags, (mailsession * a0, const char * a1, size_t a2, struct mail_flags * a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailsession_copy_message, (mailsession * a0, uint32_t a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailsession_move_message, (mailsession * a0, uint32_t a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailsession_get_messages_list, (mailsession * a0, struct mailmessage_list ** a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailsession_get_envelopes_list, (mailsession * a0, struct mailmessage_list * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailsession_remove_message, (mailsession * a0, uint32_t a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailsession_get_message, (mailsession * a0, uint32_t a1, mailmessage ** a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailsession_get_message_by_uid, (mailsession * a0, const char * a1, mailmessage ** a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailsession_login_sasl, (mailsession * a0, const char * a1, const char * a2, const char * a3, const char * a4, const char * a5, const char * a6, const char * a7, const char * a8), (a0, a1, a2, a3, a4, a5, a6, a7, a8), 0)
LIBETPAN_WRAP_RET(mailmessage *, mailmessage_new, (), (), NULL)
LIBETPAN_WRAP_VOID(mailmessage_free, (mailmessage * a0), (a0))
LIBETPAN_WRAP_RET(int, mailmessage_init, (mailmessage * a0, mailsession * a1, mailmessage_driver * a2, uint32_t a3, size_t a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(int, mailmessage_flush, (mailmessage * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailmessage_check, (mailmessage * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailmessage_fetch_result_free, (mailmessage * a0, char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailmessage_fetch, (mailmessage * a0, char ** a1, size_t * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailmessage_fetch_header, (mailmessage * a0, char ** a1, size_t * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailmessage_fetch_body, (mailmessage * a0, char ** a1, size_t * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailmessage_fetch_size, (mailmessage * a0, size_t * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailmessage_get_bodystructure, (mailmessage * a0, struct mailmime ** a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailmessage_fetch_section, (mailmessage * a0, struct mailmime * a1, char ** a2, size_t * a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailmessage_fetch_section_header, (mailmessage * a0, struct mailmime * a1, char ** a2, size_t * a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailmessage_fetch_section_mime, (mailmessage * a0, struct mailmime * a1, char ** a2, size_t * a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailmessage_fetch_section_body, (mailmessage * a0, struct mailmime * a1, char ** a2, size_t * a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailmessage_fetch_envelope, (mailmessage * a0, struct mailimf_fields ** a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailmessage_get_flags, (mailmessage * a0, struct mail_flags ** a1), (a0, a1), 0)
LIBETPAN_WRAP_VOID(mailmessage_resolve_single_fields, (mailmessage * a0), (a0))
LIBETPAN_WRAP_RET(int, mailfolder_noop, (struct mailfolder * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailfolder_check, (struct mailfolder * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailfolder_expunge, (struct mailfolder * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailfolder_status, (struct mailfolder * a0, uint32_t * a1, uint32_t * a2, uint32_t * a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailfolder_append_message, (struct mailfolder * a0, char * a1, size_t a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailfolder_append_message_flags, (struct mailfolder * a0, char * a1, size_t a2, struct mail_flags * a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailfolder_get_messages_list, (struct mailfolder * a0, struct mailmessage_list ** a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailfolder_get_envelopes_list, (struct mailfolder * a0, struct mailmessage_list * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailfolder_get_message, (struct mailfolder * a0, uint32_t a1, mailmessage ** a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailfolder_get_message_by_uid, (struct mailfolder * a0, const char * a1, mailmessage ** a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(struct mailstorage *, mailstorage_new, (const char * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailstorage_free, (struct mailstorage * a0), (a0))
LIBETPAN_WRAP_RET(int, mailstorage_connect, (struct mailstorage * a0), (a0), 0)
LIBETPAN_WRAP_VOID(mailstorage_disconnect, (struct mailstorage * a0), (a0))
LIBETPAN_WRAP_RET(int, mailstorage_noop, (struct mailstorage * a0), (a0), 0)
LIBETPAN_WRAP_RET(struct mailfolder *, mailfolder_new, (struct mailstorage * a0, const char * a1, const char * a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_VOID(mailfolder_free, (struct mailfolder * a0), (a0))
LIBETPAN_WRAP_RET(int, mailfolder_add_child, (struct mailfolder * a0, struct mailfolder * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailfolder_detach_parent, (struct mailfolder * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailfolder_connect, (struct mailfolder * a0), (a0), 0)
LIBETPAN_WRAP_VOID(mailfolder_disconnect, (struct mailfolder * a0), (a0))
LIBETPAN_WRAP_RET(int, mail_build_thread, (int a0, char * a1, struct mailmessage_list * a2, struct mailmessage_tree ** a3, int (*a4) (struct mailmessage_tree **, struct mailmessage_tree **)), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(int, mail_thread_sort, (struct mailmessage_tree * a0, int (*a1) (struct mailmessage_tree **, struct mailmessage_tree **), int a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailthread_tree_timecomp, (struct mailmessage_tree ** a0, struct mailmessage_tree ** a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailsmtp_init, (mailsmtp * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailsmtp_init_with_ip, (mailsmtp * a0, int a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailesmtp_send, (mailsmtp * a0, const char * a1, int a2, const char * a3, clist * a4, const char * a5, size_t a6), (a0, a1, a2, a3, a4, a5, a6), 0)
LIBETPAN_WRAP_RET(int, mailesmtp_send_quit, (mailsmtp * a0, const char * a1, int a2, const char * a3, clist * a4, const char * a5, size_t a6), (a0, a1, a2, a3, a4, a5, a6), 0)
LIBETPAN_WRAP_RET(int, mailesmtp_send_quit_no_disconnect, (mailsmtp * a0, const char * a1, int a2, const char * a3, clist * a4, const char * a5, size_t a6), (a0, a1, a2, a3, a4, a5, a6), 0)
LIBETPAN_WRAP_RET(int, mailsmtp_send, (mailsmtp * a0, const char * a1, clist * a2, const char * a3, size_t a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(clist *, esmtp_address_list_new, (), (), NULL)
LIBETPAN_WRAP_RET(int, esmtp_address_list_add, (clist * a0, char * a1, int a2, char * a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_VOID(esmtp_address_list_free, (clist * a0), (a0))
LIBETPAN_WRAP_RET(clist *, smtp_address_list_new, (), (), NULL)
LIBETPAN_WRAP_RET(int, smtp_address_list_add, (clist * a0, char * a1), (a0, a1), 0)
LIBETPAN_WRAP_VOID(smtp_address_list_free, (clist * a0), (a0))
LIBETPAN_WRAP_RET(int, mailsmtp_socket_connect, (mailsmtp * a0, const char * a1, uint16_t a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailsmtp_socket_starttls, (mailsmtp * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailsmtp_socket_starttls_with_callback, (mailsmtp * a0, void (*a1) (struct mailstream_ssl_context *, void *), void * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailsmtp_ssl_connect, (mailsmtp * a0, const char * a1, uint16_t a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailsmtp_ssl_connect_with_callback, (mailsmtp * a0, const char * a1, uint16_t a2, void (*a3) (struct mailstream_ssl_context *, void *), void * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(int, mailsmtp_oauth2_authenticate, (mailsmtp * a0, const char * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailsmtp_oauth2_outlook_authenticate, (mailsmtp * a0, const char * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(mailsmtp *, mailsmtp_new, (size_t a0, progress_function (*a1)), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailsmtp_free, (mailsmtp * a0), (a0))
LIBETPAN_WRAP_VOID(mailsmtp_set_timeout, (mailsmtp * a0, time_t a1), (a0, a1))
LIBETPAN_WRAP_RET(time_t, mailsmtp_get_timeout, (mailsmtp * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailsmtp_connect, (mailsmtp * a0, mailstream * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailsmtp_quit, (mailsmtp * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailsmtp_auth, (mailsmtp * a0, const char * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailsmtp_auth_type, (mailsmtp * a0, const char * a1, const char * a2, int a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailsmtp_helo, (mailsmtp * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailsmtp_helo_with_ip, (mailsmtp * a0, int a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailsmtp_mail, (mailsmtp * a0, const char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailsmtp_rcpt, (mailsmtp * a0, const char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailsmtp_data, (mailsmtp * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailsmtp_data_message, (mailsmtp * a0, const char * a1, size_t a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, maillmtp_data_message, (mailsmtp * a0, const char * a1, size_t a2, clist * a3, int * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(int, mailsmtp_data_message_quit, (mailsmtp * a0, const char * a1, size_t a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailsmtp_data_message_quit_no_disconnect, (mailsmtp * a0, const char * a1, size_t a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailesmtp_lhlo, (mailsmtp * a0, const char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailesmtp_ehlo, (mailsmtp * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailesmtp_ehlo_with_ip, (mailsmtp * a0, int a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailesmtp_mail, (mailsmtp * a0, const char * a1, int a2, const char * a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailesmtp_mail_size, (mailsmtp * a0, const char * a1, int a2, const char * a3, size_t a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(int, mailesmtp_rcpt, (mailsmtp * a0, const char * a1, int a2, const char * a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailesmtp_clientid, (mailsmtp * a0, const char * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailesmtp_starttls, (mailsmtp * a0), (a0), 0)
LIBETPAN_WRAP_RET(const char *, mailsmtp_strerror, (int a0), (a0), NULL)
LIBETPAN_WRAP_RET(int, mailesmtp_auth_sasl, (mailsmtp * a0, const char * a1, const char * a2, const char * a3, const char * a4, const char * a5, const char * a6, const char * a7, const char * a8), (a0, a1, a2, a3, a4, a5, a6, a7, a8), 0)
LIBETPAN_WRAP_RET(int, mailsmtp_noop, (mailsmtp * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailsmtp_reset, (mailsmtp * a0), (a0), 0)
LIBETPAN_WRAP_VOID(mailsmtp_set_progress_callback, (mailsmtp * a0, mailprogress_function (*a1), void * a2), (a0, a1, a2))
LIBETPAN_WRAP_VOID(mailsmtp_set_logger, (mailsmtp * a0, void (*a1) (mailsmtp *, int, const char *, size_t, void *), void * a2), (a0, a1, a2))
LIBETPAN_WRAP_RET(int, charconv, (const char * a0, const char * a1, const char * a2, size_t a3, char ** a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(int, charconv_buffer, (const char * a0, const char * a1, const char * a2, size_t a3, char ** a4, size_t * a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN_WRAP_VOID(charconv_buffer_free, (char * a0), (a0))
LIBETPAN_WRAP_RET(char *, charconv_decode_mutf7, (const char * a0), (a0), NULL)
LIBETPAN_WRAP_RET(char *, charconv_encode_mutf7, (const char * a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailsem *, mailsem_new, (), (), NULL)
LIBETPAN_WRAP_VOID(mailsem_free, (struct mailsem * a0), (a0))
LIBETPAN_WRAP_RET(int, mailsem_up, (struct mailsem * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailsem_down, (struct mailsem * a0), (a0), 0)
LIBETPAN_WRAP_RET(chash *, chash_new, (unsigned int a0, int a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(chash_free, (chash * a0), (a0))
LIBETPAN_WRAP_VOID(chash_clear, (chash * a0), (a0))
LIBETPAN_WRAP_RET(int, chash_set, (chash * a0, chashdatum * a1, chashdatum * a2, chashdatum * a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, chash_get, (chash * a0, chashdatum * a1, chashdatum * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, chash_delete, (chash * a0, chashdatum * a1, chashdatum * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, chash_resize, (chash * a0, unsigned int a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(chashiter *, chash_begin, (chash * a0), (a0), NULL)
LIBETPAN_WRAP_RET(chashiter *, chash_next, (chash * a0, chashiter * a1), (a0, a1), NULL)
LIBETPAN_WRAP_RET(int, maillock_read_lock, (const char * a0, int a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, maillock_read_unlock, (const char * a0, int a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, maillock_write_lock, (const char * a0, int a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, maillock_write_unlock, (const char * a0, int a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(struct mailmbox_folder *, mailmbox_folder_new, (const char * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailmbox_folder_free, (struct mailmbox_folder * a0), (a0))
LIBETPAN_WRAP_RET(int, mailmbox_msg_info_update, (struct mailmbox_folder * a0, size_t a1, size_t a2, size_t a3, size_t a4, size_t a5, size_t a6, size_t a7, size_t a8, uint32_t a9), (a0, a1, a2, a3, a4, a5, a6, a7, a8, a9), 0)
LIBETPAN_WRAP_RET(struct mailmbox_msg_info *, mailmbox_msg_info_new, (size_t a0, size_t a1, size_t a2, size_t a3, size_t a4, size_t a5, size_t a6, size_t a7, uint32_t a8), (a0, a1, a2, a3, a4, a5, a6, a7, a8), NULL)
LIBETPAN_WRAP_VOID(mailmbox_msg_info_free, (struct mailmbox_msg_info * a0), (a0))
LIBETPAN_WRAP_RET(struct mailmbox_append_info *, mailmbox_append_info_new, (const char * a0, size_t a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailmbox_append_info_free, (struct mailmbox_append_info * a0), (a0))
LIBETPAN_WRAP_RET(int, mailmbox_append_message_list, (struct mailmbox_folder * a0, carray * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailmbox_append_message, (struct mailmbox_folder * a0, const char * a1, size_t a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailmbox_append_message_uid, (struct mailmbox_folder * a0, const char * a1, size_t a2, unsigned int * a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailmbox_fetch_msg, (struct mailmbox_folder * a0, uint32_t a1, char ** a2, size_t * a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailmbox_fetch_msg_headers, (struct mailmbox_folder * a0, uint32_t a1, char ** a2, size_t * a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_VOID(mailmbox_fetch_result_free, (char * a0), (a0))
LIBETPAN_WRAP_RET(int, mailmbox_copy_msg_list, (struct mailmbox_folder * a0, struct mailmbox_folder * a1, carray * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailmbox_copy_msg, (struct mailmbox_folder * a0, struct mailmbox_folder * a1, uint32_t a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailmbox_expunge, (struct mailmbox_folder * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailmbox_delete_msg, (struct mailmbox_folder * a0, uint32_t a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailmbox_init, (const char * a0, int a1, int a2, uint32_t a3, struct mailmbox_folder ** a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_VOID(mailmbox_done, (struct mailmbox_folder * a0), (a0))
LIBETPAN_WRAP_RET(int, mailmbox_write_lock, (struct mailmbox_folder * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailmbox_write_unlock, (struct mailmbox_folder * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailmbox_read_lock, (struct mailmbox_folder * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailmbox_read_unlock, (struct mailmbox_folder * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailmbox_map, (struct mailmbox_folder * a0), (a0), 0)
LIBETPAN_WRAP_VOID(mailmbox_unmap, (struct mailmbox_folder * a0), (a0))
LIBETPAN_WRAP_VOID(mailmbox_sync, (struct mailmbox_folder * a0), (a0))
LIBETPAN_WRAP_RET(int, mailmbox_open, (struct mailmbox_folder * a0), (a0), 0)
LIBETPAN_WRAP_VOID(mailmbox_close, (struct mailmbox_folder * a0), (a0))
LIBETPAN_WRAP_RET(int, mailmbox_validate_write_lock, (struct mailmbox_folder * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailmbox_validate_read_lock, (struct mailmbox_folder * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailmbox_fetch_msg_no_lock, (struct mailmbox_folder * a0, uint32_t a1, char ** a2, size_t * a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailmbox_fetch_msg_headers_no_lock, (struct mailmbox_folder * a0, uint32_t a1, char ** a2, size_t * a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailmbox_append_message_list_no_lock, (struct mailmbox_folder * a0, carray * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailmbox_expunge_no_lock, (struct mailmbox_folder * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mbox_mailstorage_init, (struct mailstorage * a0, const char * a1, int a2, const char * a3, const char * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(struct mailmh *, mailmh_new, (const char * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailmh_free, (struct mailmh * a0), (a0))
LIBETPAN_WRAP_RET(struct mailmh_msg_info *, mailmh_msg_info_new, (uint32_t a0, size_t a1, time_t a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_VOID(mailmh_msg_info_free, (struct mailmh_msg_info * a0), (a0))
LIBETPAN_WRAP_RET(struct mailmh_folder *, mailmh_folder_new, (struct mailmh_folder * a0, const char * a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailmh_folder_free, (struct mailmh_folder * a0), (a0))
LIBETPAN_WRAP_RET(int, mailmh_folder_add_subfolder, (struct mailmh_folder * a0, const char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(struct mailmh_folder *, mailmh_folder_find, (struct mailmh_folder * a0, const char * a1), (a0, a1), NULL)
LIBETPAN_WRAP_RET(int, mailmh_folder_remove_subfolder, (struct mailmh_folder * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailmh_folder_rename_subfolder, (struct mailmh_folder * a0, struct mailmh_folder * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailmh_folder_get_message_filename, (struct mailmh_folder * a0, uint32_t a1, char ** a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailmh_folder_get_message_fd, (struct mailmh_folder * a0, uint32_t a1, int a2, int * a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailmh_folder_get_message_size, (struct mailmh_folder * a0, uint32_t a1, size_t * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailmh_folder_add_message_uid, (struct mailmh_folder * a0, const char * a1, size_t a2, uint32_t * a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailmh_folder_add_message, (struct mailmh_folder * a0, const char * a1, size_t a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailmh_folder_add_message_file_uid, (struct mailmh_folder * a0, int a1, uint32_t * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailmh_folder_add_message_file, (struct mailmh_folder * a0, int a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailmh_folder_remove_message, (struct mailmh_folder * a0, uint32_t a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailmh_folder_move_message, (struct mailmh_folder * a0, struct mailmh_folder * a1, uint32_t a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailmh_folder_update, (struct mailmh_folder * a0), (a0), 0)
LIBETPAN_WRAP_RET(unsigned int, mailmh_folder_get_message_number, (struct mailmh_folder * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mh_mailstorage_init, (struct mailstorage * a0, const char * a1, int a2, const char * a3, const char * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(struct mailimap_address *, mailimap_address_new, (char * a0, char * a1, char * a2, char * a3), (a0, a1, a2, a3), NULL)
LIBETPAN_WRAP_VOID(mailimap_address_free, (struct mailimap_address * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_body *, mailimap_body_new, (int a0, struct mailimap_body_type_1part * a1, struct mailimap_body_type_mpart * a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_VOID(mailimap_body_free, (struct mailimap_body * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_body_extension *, mailimap_body_extension_new, (int a0, char * a1, uint32_t a2, clist * a3), (a0, a1, a2, a3), NULL)
LIBETPAN_WRAP_VOID(mailimap_body_extension_free, (struct mailimap_body_extension * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_body_ext_1part *, mailimap_body_ext_1part_new, (char * a0, struct mailimap_body_fld_dsp * a1, struct mailimap_body_fld_lang * a2, char * a3, clist * a4), (a0, a1, a2, a3, a4), NULL)
LIBETPAN_WRAP_VOID(mailimap_body_ext_1part_free, (struct mailimap_body_ext_1part * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_body_ext_mpart *, mailimap_body_ext_mpart_new, (struct mailimap_body_fld_param * a0, struct mailimap_body_fld_dsp * a1, struct mailimap_body_fld_lang * a2, char * a3, clist * a4), (a0, a1, a2, a3, a4), NULL)
LIBETPAN_WRAP_VOID(mailimap_body_ext_mpart_free, (struct mailimap_body_ext_mpart * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_body_fields *, mailimap_body_fields_new, (struct mailimap_body_fld_param * a0, char * a1, char * a2, struct mailimap_body_fld_enc * a3, uint32_t a4), (a0, a1, a2, a3, a4), NULL)
LIBETPAN_WRAP_VOID(mailimap_body_fields_free, (struct mailimap_body_fields * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_body_fld_dsp *, mailimap_body_fld_dsp_new, (char * a0, struct mailimap_body_fld_param * a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailimap_body_fld_dsp_free, (struct mailimap_body_fld_dsp * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_body_fld_enc *, mailimap_body_fld_enc_new, (int a0, char * a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailimap_body_fld_enc_free, (struct mailimap_body_fld_enc * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_body_fld_lang *, mailimap_body_fld_lang_new, (int a0, char * a1, clist * a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_VOID(mailimap_body_fld_lang_free, (struct mailimap_body_fld_lang * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_single_body_fld_param *, mailimap_single_body_fld_param_new, (char * a0, char * a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailimap_single_body_fld_param_free, (struct mailimap_single_body_fld_param * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_body_fld_param *, mailimap_body_fld_param_new, (clist * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailimap_body_fld_param_free, (struct mailimap_body_fld_param * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_body_type_1part *, mailimap_body_type_1part_new, (int a0, struct mailimap_body_type_basic * a1, struct mailimap_body_type_msg * a2, struct mailimap_body_type_text * a3, struct mailimap_body_ext_1part * a4), (a0, a1, a2, a3, a4), NULL)
LIBETPAN_WRAP_VOID(mailimap_body_type_1part_free, (struct mailimap_body_type_1part * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_body_type_basic *, mailimap_body_type_basic_new, (struct mailimap_media_basic * a0, struct mailimap_body_fields * a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailimap_body_type_basic_free, (struct mailimap_body_type_basic * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_body_type_mpart *, mailimap_body_type_mpart_new, (clist * a0, char * a1, struct mailimap_body_ext_mpart * a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_VOID(mailimap_body_type_mpart_free, (struct mailimap_body_type_mpart * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_body_type_msg *, mailimap_body_type_msg_new, (struct mailimap_body_fields * a0, struct mailimap_envelope * a1, struct mailimap_body * a2, uint32_t a3), (a0, a1, a2, a3), NULL)
LIBETPAN_WRAP_VOID(mailimap_body_type_msg_free, (struct mailimap_body_type_msg * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_body_type_text *, mailimap_body_type_text_new, (char * a0, struct mailimap_body_fields * a1, uint32_t a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_VOID(mailimap_body_type_text_free, (struct mailimap_body_type_text * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_capability *, mailimap_capability_new, (int a0, char * a1, char * a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_VOID(mailimap_capability_free, (struct mailimap_capability * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_capability_data *, mailimap_capability_data_new, (clist * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailimap_capability_data_free, (struct mailimap_capability_data * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_continue_req *, mailimap_continue_req_new, (int a0, struct mailimap_resp_text * a1, char * a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_VOID(mailimap_continue_req_free, (struct mailimap_continue_req * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_date_time *, mailimap_date_time_new, (int a0, int a1, int a2, int a3, int a4, int a5, int a6), (a0, a1, a2, a3, a4, a5, a6), NULL)
LIBETPAN_WRAP_VOID(mailimap_date_time_free, (struct mailimap_date_time * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_envelope *, mailimap_envelope_new, (char * a0, char * a1, struct mailimap_env_from * a2, struct mailimap_env_sender * a3, struct mailimap_env_reply_to * a4, struct mailimap_env_to * a5, struct mailimap_env_cc * a6, struct mailimap_env_bcc * a7, char * a8, char * a9), (a0, a1, a2, a3, a4, a5, a6, a7, a8, a9), NULL)
LIBETPAN_WRAP_VOID(mailimap_envelope_free, (struct mailimap_envelope * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_env_bcc *, mailimap_env_bcc_new, (clist * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailimap_env_bcc_free, (struct mailimap_env_bcc * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_env_cc *, mailimap_env_cc_new, (clist * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailimap_env_cc_free, (struct mailimap_env_cc * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_env_from *, mailimap_env_from_new, (clist * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailimap_env_from_free, (struct mailimap_env_from * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_env_reply_to *, mailimap_env_reply_to_new, (clist * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailimap_env_reply_to_free, (struct mailimap_env_reply_to * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_env_sender *, mailimap_env_sender_new, (clist * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailimap_env_sender_free, (struct mailimap_env_sender * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_env_to *, mailimap_env_to_new, (clist * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailimap_env_to_free, (struct mailimap_env_to * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_flag *, mailimap_flag_new, (int a0, char * a1, char * a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_VOID(mailimap_flag_free, (struct mailimap_flag * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_flag_fetch *, mailimap_flag_fetch_new, (int a0, struct mailimap_flag * a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailimap_flag_fetch_free, (struct mailimap_flag_fetch * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_flag_perm *, mailimap_flag_perm_new, (int a0, struct mailimap_flag * a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailimap_flag_perm_free, (struct mailimap_flag_perm * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_flag_list *, mailimap_flag_list_new, (clist * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailimap_flag_list_free, (struct mailimap_flag_list * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_greeting *, mailimap_greeting_new, (int a0, struct mailimap_resp_cond_auth * a1, struct mailimap_resp_cond_bye * a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_VOID(mailimap_greeting_free, (struct mailimap_greeting * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_header_list *, mailimap_header_list_new, (clist * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailimap_header_list_free, (struct mailimap_header_list * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_status_info *, mailimap_status_info_new, (int a0, uint32_t a1, struct mailimap_extension_data * a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_VOID(mailimap_status_info_free, (struct mailimap_status_info * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_mailbox_data_status *, mailimap_mailbox_data_status_new, (char * a0, clist * a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailimap_mailbox_data_status_free, (struct mailimap_mailbox_data_status * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_mailbox_data *, mailimap_mailbox_data_new, (int a0, struct mailimap_flag_list * a1, struct mailimap_mailbox_list * a2, struct mailimap_mailbox_list * a3, clist * a4, struct mailimap_mailbox_data_status * a5, uint32_t a6, uint32_t a7, struct mailimap_extension_data * a8), (a0, a1, a2, a3, a4, a5, a6, a7, a8), NULL)
LIBETPAN_WRAP_VOID(mailimap_mailbox_data_free, (struct mailimap_mailbox_data * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_mbx_list_flags *, mailimap_mbx_list_flags_new, (int a0, clist * a1, int a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_VOID(mailimap_mbx_list_flags_free, (struct mailimap_mbx_list_flags * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_mbx_list_oflag *, mailimap_mbx_list_oflag_new, (int a0, char * a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailimap_mbx_list_oflag_free, (struct mailimap_mbx_list_oflag * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_mailbox_list *, mailimap_mailbox_list_new, (struct mailimap_mbx_list_flags * a0, char a1, char * a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_VOID(mailimap_mailbox_list_free, (struct mailimap_mailbox_list * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_media_basic *, mailimap_media_basic_new, (int a0, char * a1, char * a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_VOID(mailimap_media_basic_free, (struct mailimap_media_basic * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_message_data *, mailimap_message_data_new, (uint32_t a0, int a1, struct mailimap_msg_att * a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_VOID(mailimap_message_data_free, (struct mailimap_message_data * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_msg_att_item *, mailimap_msg_att_item_new, (int a0, struct mailimap_msg_att_dynamic * a1, struct mailimap_msg_att_static * a2, struct mailimap_extension_data * a3), (a0, a1, a2, a3), NULL)
LIBETPAN_WRAP_VOID(mailimap_msg_att_item_free, (struct mailimap_msg_att_item * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_msg_att *, mailimap_msg_att_new, (clist * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailimap_msg_att_free, (struct mailimap_msg_att * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_msg_att_dynamic *, mailimap_msg_att_dynamic_new, (clist * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailimap_msg_att_dynamic_free, (struct mailimap_msg_att_dynamic * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_msg_att_body_section *, mailimap_msg_att_body_section_new, (struct mailimap_section * a0, uint32_t a1, char * a2, size_t a3), (a0, a1, a2, a3), NULL)
LIBETPAN_WRAP_VOID(mailimap_msg_att_body_section_free, (struct mailimap_msg_att_body_section * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_msg_att_static *, mailimap_msg_att_static_new, (int a0, struct mailimap_envelope * a1, struct mailimap_date_time * a2, char * a3, char * a4, char * a5, size_t a6, uint32_t a7, struct mailimap_body * a8, struct mailimap_body * a9, struct mailimap_msg_att_body_section * a10, uint32_t a11), (a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11), NULL)
LIBETPAN_WRAP_VOID(mailimap_msg_att_static_free, (struct mailimap_msg_att_static * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_cont_req_or_resp_data *, mailimap_cont_req_or_resp_data_new, (int a0, struct mailimap_continue_req * a1, struct mailimap_response_data * a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_VOID(mailimap_cont_req_or_resp_data_free, (struct mailimap_cont_req_or_resp_data * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_response *, mailimap_response_new, (clist * a0, struct mailimap_response_done * a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailimap_response_free, (struct mailimap_response * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_response_data *, mailimap_response_data_new, (int a0, struct mailimap_resp_cond_state * a1, struct mailimap_resp_cond_bye * a2, struct mailimap_mailbox_data * a3, struct mailimap_message_data * a4, struct mailimap_capability_data * a5, struct mailimap_extension_data * a6), (a0, a1, a2, a3, a4, a5, a6), NULL)
LIBETPAN_WRAP_VOID(mailimap_response_data_free, (struct mailimap_response_data * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_response_done *, mailimap_response_done_new, (int a0, struct mailimap_response_tagged * a1, struct mailimap_response_fatal * a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_VOID(mailimap_response_done_free, (struct mailimap_response_done * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_response_fatal *, mailimap_response_fatal_new, (struct mailimap_resp_cond_bye * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailimap_response_fatal_free, (struct mailimap_response_fatal * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_response_tagged *, mailimap_response_tagged_new, (char * a0, struct mailimap_resp_cond_state * a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailimap_response_tagged_free, (struct mailimap_response_tagged * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_resp_cond_auth *, mailimap_resp_cond_auth_new, (int a0, struct mailimap_resp_text * a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailimap_resp_cond_auth_free, (struct mailimap_resp_cond_auth * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_resp_cond_bye *, mailimap_resp_cond_bye_new, (struct mailimap_resp_text * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailimap_resp_cond_bye_free, (struct mailimap_resp_cond_bye * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_resp_cond_state *, mailimap_resp_cond_state_new, (int a0, struct mailimap_resp_text * a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailimap_resp_cond_state_free, (struct mailimap_resp_cond_state * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_resp_text *, mailimap_resp_text_new, (struct mailimap_resp_text_code * a0, char * a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailimap_resp_text_free, (struct mailimap_resp_text * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_resp_text_code *, mailimap_resp_text_code_new, (int a0, clist * a1, struct mailimap_capability_data * a2, clist * a3, uint32_t a4, uint32_t a5, uint32_t a6, char * a7, char * a8, struct mailimap_extension_data * a9), (a0, a1, a2, a3, a4, a5, a6, a7, a8, a9), NULL)
LIBETPAN_WRAP_VOID(mailimap_resp_text_code_free, (struct mailimap_resp_text_code * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_section *, mailimap_section_new, (struct mailimap_section_spec * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailimap_section_free, (struct mailimap_section * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_section_msgtext *, mailimap_section_msgtext_new, (int a0, struct mailimap_header_list * a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailimap_section_msgtext_free, (struct mailimap_section_msgtext * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_section_part *, mailimap_section_part_new, (clist * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailimap_section_part_free, (struct mailimap_section_part * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_section_spec *, mailimap_section_spec_new, (int a0, struct mailimap_section_msgtext * a1, struct mailimap_section_part * a2, struct mailimap_section_text * a3), (a0, a1, a2, a3), NULL)
LIBETPAN_WRAP_VOID(mailimap_section_spec_free, (struct mailimap_section_spec * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_section_text *, mailimap_section_text_new, (int a0, struct mailimap_section_msgtext * a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailimap_section_text_free, (struct mailimap_section_text * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_set_item *, mailimap_set_item_new, (uint32_t a0, uint32_t a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailimap_set_item_free, (struct mailimap_set_item * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_set *, mailimap_set_new, (clist * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailimap_set_free, (struct mailimap_set * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_date *, mailimap_date_new, (int a0, int a1, int a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_VOID(mailimap_date_free, (struct mailimap_date * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_fetch_att *, mailimap_fetch_att_new, (int a0, struct mailimap_section * a1, uint32_t a2, uint32_t a3, char * a4), (a0, a1, a2, a3, a4), NULL)
LIBETPAN_WRAP_VOID(mailimap_fetch_att_free, (struct mailimap_fetch_att * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_fetch_type *, mailimap_fetch_type_new, (int a0, struct mailimap_fetch_att * a1, clist * a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_VOID(mailimap_fetch_type_free, (struct mailimap_fetch_type * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_store_att_flags *, mailimap_store_att_flags_new, (int a0, int a1, struct mailimap_flag_list * a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_VOID(mailimap_store_att_flags_free, (struct mailimap_store_att_flags * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new, (int a0, char * a1, struct mailimap_date * a2, char * a3, char * a4, char * a5, char * a6, struct mailimap_date * a7, struct mailimap_date * a8, char * a9, char * a10, char * a11, char * a12, char * a13, char * a14, uint32_t a15, struct mailimap_search_key * a16, struct mailimap_search_key * a17, struct mailimap_search_key * a18, struct mailimap_date * a19, struct mailimap_date * a20, struct mailimap_date * a21, uint32_t a22, struct mailimap_set * a23, struct mailimap_set * a24, clist * a25), (a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15, a16, a17, a18, a19, a20, a21, a22, a23, a24, a25), NULL)
LIBETPAN_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_xgmthrid, (uint64_t a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_xgmmsgid, (uint64_t a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_xgmraw, (char * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailimap_search_key_free, (struct mailimap_search_key * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_status_att_list *, mailimap_status_att_list_new, (clist * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailimap_status_att_list_free, (struct mailimap_status_att_list * a0), (a0))
LIBETPAN_WRAP_RET(uint32_t *, mailimap_number_alloc_new, (uint32_t a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailimap_number_alloc_free, (uint32_t * a0), (a0))
LIBETPAN_WRAP_VOID(mailimap_addr_host_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailimap_addr_mailbox_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailimap_addr_adl_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailimap_addr_name_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailimap_astring_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailimap_atom_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailimap_auth_type_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailimap_base64_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailimap_body_fld_desc_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailimap_body_fld_id_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailimap_body_fld_md5_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailimap_body_fld_loc_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailimap_env_date_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailimap_env_in_reply_to_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailimap_env_message_id_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailimap_env_subject_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailimap_flag_extension_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailimap_flag_keyword_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailimap_header_fld_name_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailimap_literal_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailimap_mailbox_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailimap_mailbox_data_search_free, (clist * a0), (a0))
LIBETPAN_WRAP_VOID(mailimap_media_subtype_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailimap_media_text_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailimap_msg_att_envelope_free, (struct mailimap_envelope * a0), (a0))
LIBETPAN_WRAP_VOID(mailimap_msg_att_internaldate_free, (struct mailimap_date_time * a0), (a0))
LIBETPAN_WRAP_VOID(mailimap_msg_att_rfc822_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailimap_msg_att_rfc822_header_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailimap_msg_att_rfc822_text_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailimap_msg_att_body_free, (struct mailimap_body * a0), (a0))
LIBETPAN_WRAP_VOID(mailimap_msg_att_bodystructure_free, (struct mailimap_body * a0), (a0))
LIBETPAN_WRAP_VOID(mailimap_nstring_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailimap_string_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailimap_tag_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailimap_text_free, (char * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_connection_info *, mailimap_connection_info_new, (), (), NULL)
LIBETPAN_WRAP_VOID(mailimap_connection_info_free, (struct mailimap_connection_info * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_selection_info *, mailimap_selection_info_new, (), (), NULL)
LIBETPAN_WRAP_VOID(mailimap_selection_info_free, (struct mailimap_selection_info * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_response_info *, mailimap_response_info_new, (), (), NULL)
LIBETPAN_WRAP_VOID(mailimap_response_info_free, (struct mailimap_response_info * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_parser_context *, mailimap_parser_context_new, (mailimap * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailimap_parser_context_free, (struct mailimap_parser_context * a0), (a0))
LIBETPAN_WRAP_RET(int, mailimap_parser_context_is_rambler_workaround_enabled, (struct mailimap_parser_context * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailimap_parser_context_is_qip_workaround_enabled, (struct mailimap_parser_context * a0), (a0), 0)
LIBETPAN_WRAP_RET(struct mailimap_set_item *, mailimap_set_item_new_single, (uint32_t a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_set *, mailimap_set_new_single_item, (struct mailimap_set_item * a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_set *, mailimap_set_new_interval, (uint32_t a0, uint32_t a1), (a0, a1), NULL)
LIBETPAN_WRAP_RET(struct mailimap_set *, mailimap_set_new_single, (uint32_t a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_set *, mailimap_set_new_empty, (), (), NULL)
LIBETPAN_WRAP_RET(int, mailimap_set_add, (struct mailimap_set * a0, struct mailimap_set_item * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailimap_set_add_interval, (struct mailimap_set * a0, uint32_t a1, uint32_t a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailimap_set_add_single, (struct mailimap_set * a0, uint32_t a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(struct mailimap_section *, mailimap_section_new_header, (), (), NULL)
LIBETPAN_WRAP_RET(struct mailimap_section *, mailimap_section_new_header_fields, (struct mailimap_header_list * a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_section *, mailimap_section_new_header_fields_not, (struct mailimap_header_list * a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_section *, mailimap_section_new_text, (), (), NULL)
LIBETPAN_WRAP_RET(struct mailimap_section *, mailimap_section_new_part, (struct mailimap_section_part * a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_section *, mailimap_section_new_part_mime, (struct mailimap_section_part * a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_section *, mailimap_section_new_part_header, (struct mailimap_section_part * a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_section *, mailimap_section_new_part_header_fields, (struct mailimap_section_part * a0, struct mailimap_header_list * a1), (a0, a1), NULL)
LIBETPAN_WRAP_RET(struct mailimap_section *, mailimap_section_new_part_header_fields_not, (struct mailimap_section_part * a0, struct mailimap_header_list * a1), (a0, a1), NULL)
LIBETPAN_WRAP_RET(struct mailimap_section *, mailimap_section_new_part_text, (struct mailimap_section_part * a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_fetch_att *, mailimap_fetch_att_new_envelope, (), (), NULL)
LIBETPAN_WRAP_RET(struct mailimap_fetch_att *, mailimap_fetch_att_new_flags, (), (), NULL)
LIBETPAN_WRAP_RET(struct mailimap_fetch_att *, mailimap_fetch_att_new_internaldate, (), (), NULL)
LIBETPAN_WRAP_RET(struct mailimap_fetch_att *, mailimap_fetch_att_new_rfc822, (), (), NULL)
LIBETPAN_WRAP_RET(struct mailimap_fetch_att *, mailimap_fetch_att_new_rfc822_header, (), (), NULL)
LIBETPAN_WRAP_RET(struct mailimap_fetch_att *, mailimap_fetch_att_new_rfc822_size, (), (), NULL)
LIBETPAN_WRAP_RET(struct mailimap_fetch_att *, mailimap_fetch_att_new_rfc822_text, (), (), NULL)
LIBETPAN_WRAP_RET(struct mailimap_fetch_att *, mailimap_fetch_att_new_body, (), (), NULL)
LIBETPAN_WRAP_RET(struct mailimap_fetch_att *, mailimap_fetch_att_new_bodystructure, (), (), NULL)
LIBETPAN_WRAP_RET(struct mailimap_fetch_att *, mailimap_fetch_att_new_uid, (), (), NULL)
LIBETPAN_WRAP_RET(struct mailimap_fetch_att *, mailimap_fetch_att_new_body_section, (struct mailimap_section * a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_fetch_att *, mailimap_fetch_att_new_body_peek_section, (struct mailimap_section * a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_fetch_att *, mailimap_fetch_att_new_body_section_partial, (struct mailimap_section * a0, uint32_t a1, uint32_t a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_RET(struct mailimap_fetch_att *, mailimap_fetch_att_new_body_peek_section_partial, (struct mailimap_section * a0, uint32_t a1, uint32_t a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_RET(struct mailimap_fetch_att *, mailimap_fetch_att_new_extension, (char * a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_fetch_type *, mailimap_fetch_type_new_all, (), (), NULL)
LIBETPAN_WRAP_RET(struct mailimap_fetch_type *, mailimap_fetch_type_new_full, (), (), NULL)
LIBETPAN_WRAP_RET(struct mailimap_fetch_type *, mailimap_fetch_type_new_fast, (), (), NULL)
LIBETPAN_WRAP_RET(struct mailimap_fetch_type *, mailimap_fetch_type_new_fetch_att, (struct mailimap_fetch_att * a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_fetch_type *, mailimap_fetch_type_new_fetch_att_list, (clist * a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_fetch_type *, mailimap_fetch_type_new_fetch_att_list_empty, (), (), NULL)
LIBETPAN_WRAP_RET(int, mailimap_fetch_type_new_fetch_att_list_add, (struct mailimap_fetch_type * a0, struct mailimap_fetch_att * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(struct mailimap_store_att_flags *, mailimap_store_att_flags_new_set_flags, (struct mailimap_flag_list * a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_store_att_flags *, mailimap_store_att_flags_new_set_flags_silent, (struct mailimap_flag_list * a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_store_att_flags *, mailimap_store_att_flags_new_add_flags, (struct mailimap_flag_list * a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_store_att_flags *, mailimap_store_att_flags_new_add_flags_silent, (struct mailimap_flag_list * a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_store_att_flags *, mailimap_store_att_flags_new_remove_flags, (struct mailimap_flag_list * a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_store_att_flags *, mailimap_store_att_flags_new_remove_flags_silent, (struct mailimap_flag_list * a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_all, (), (), NULL)
LIBETPAN_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_bcc, (char * a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_before, (struct mailimap_date * a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_body, (char * a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_cc, (char * a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_from, (char * a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_keyword, (char * a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_on, (struct mailimap_date * a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_since, (struct mailimap_date * a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_subject, (char * a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_text, (char * a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_to, (char * a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_unkeyword, (char * a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_header, (char * a0, char * a1), (a0, a1), NULL)
LIBETPAN_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_larger, (uint32_t a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_not, (struct mailimap_search_key * a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_or, (struct mailimap_search_key * a0, struct mailimap_search_key * a1), (a0, a1), NULL)
LIBETPAN_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_sentbefore, (struct mailimap_date * a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_senton, (struct mailimap_date * a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_sentsince, (struct mailimap_date * a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_smaller, (uint32_t a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_uid, (struct mailimap_set * a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_set, (struct mailimap_set * a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_multiple, (clist * a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_multiple_empty, (), (), NULL)
LIBETPAN_WRAP_RET(int, mailimap_search_key_multiple_add, (struct mailimap_search_key * a0, struct mailimap_search_key * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(struct mailimap_flag_list *, mailimap_flag_list_new_empty, (), (), NULL)
LIBETPAN_WRAP_RET(int, mailimap_flag_list_add, (struct mailimap_flag_list * a0, struct mailimap_flag * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(struct mailimap_flag *, mailimap_flag_new_answered, (), (), NULL)
LIBETPAN_WRAP_RET(struct mailimap_flag *, mailimap_flag_new_flagged, (), (), NULL)
LIBETPAN_WRAP_RET(struct mailimap_flag *, mailimap_flag_new_deleted, (), (), NULL)
LIBETPAN_WRAP_RET(struct mailimap_flag *, mailimap_flag_new_seen, (), (), NULL)
LIBETPAN_WRAP_RET(struct mailimap_flag *, mailimap_flag_new_draft, (), (), NULL)
LIBETPAN_WRAP_RET(struct mailimap_flag *, mailimap_flag_new_flag_keyword, (char * a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_flag *, mailimap_flag_new_flag_extension, (char * a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_status_att_list *, mailimap_status_att_list_new_empty, (), (), NULL)
LIBETPAN_WRAP_RET(int, mailimap_status_att_list_add, (struct mailimap_status_att_list * a0, int a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailimap_get_section_part_from_body, (struct mailimap_body * a0, struct mailimap_body * a1, struct mailimap_section_part ** a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailimap_fetch_rfc822, (mailimap * a0, uint32_t a1, char ** a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailimap_fetch_rfc822_header, (mailimap * a0, uint32_t a1, char ** a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailimap_fetch_envelope, (mailimap * a0, uint32_t a1, uint32_t a2, clist ** a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailimap_append_simple, (mailimap * a0, const char * a1, const char * a2, size_t a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailimap_login_simple, (mailimap * a0, const char * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailimap_socket_connect_voip, (mailimap * a0, const char * a1, uint16_t a2, int a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailimap_socket_connect, (mailimap * a0, const char * a1, uint16_t a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailimap_socket_starttls, (mailimap * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailimap_socket_starttls_with_callback, (mailimap * a0, void (*a1) (struct mailstream_ssl_context *, void *), void * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailimap_ssl_connect, (mailimap * a0, const char * a1, uint16_t a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailimap_ssl_connect_voip, (mailimap * a0, const char * a1, uint16_t a2, int a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailimap_ssl_connect_with_callback, (mailimap * a0, const char * a1, uint16_t a2, void (*a3) (struct mailstream_ssl_context *, void *), void * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(int, mailimap_ssl_connect_voip_with_callback, (mailimap * a0, const char * a1, uint16_t a2, int a3, void (*a4) (struct mailstream_ssl_context *, void *), void * a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN_WRAP_RET(int, mailimap_extension_register, (struct mailimap_extension_api * a0), (a0), 0)
LIBETPAN_WRAP_VOID(mailimap_extension_unregister_all, (), ())
LIBETPAN_WRAP_RET(int, mailimap_extension_data_parse, (int a0, mailstream * a1, MMAPString * a2, struct mailimap_parser_context * a3, size_t * a4, struct mailimap_extension_data ** a5, size_t a6, progress_function (*a7)), (a0, a1, a2, a3, a4, a5, a6, a7), 0)
LIBETPAN_WRAP_RET(struct mailimap_extension_data *, mailimap_extension_data_new, (struct mailimap_extension_api * a0, int a1, void * a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_VOID(mailimap_extension_data_free, (struct mailimap_extension_data * a0), (a0))
LIBETPAN_WRAP_VOID(mailimap_extension_data_store, (mailimap * a0, struct mailimap_extension_data ** a1), (a0, a1))
LIBETPAN_WRAP_RET(int, mailimap_has_extension, (mailimap * a0, const char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailimap_has_authentication, (mailimap * a0, const char * a1), (a0, a1), 0)
LIBETPAN_WRAP_VOID(mailimap_acl_identifier_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailimap_acl_rights_free, (char * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_acl_identifier_rights *, mailimap_acl_identifier_rights_new, (char * a0, char * a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailimap_acl_identifier_rights_free, (struct mailimap_acl_identifier_rights * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_acl_acl_data *, mailimap_acl_acl_data_new, (char * a0, clist * a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailimap_acl_acl_data_free, (struct mailimap_acl_acl_data * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_acl_listrights_data *, mailimap_acl_listrights_data_new, (char * a0, char * a1, clist * a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_VOID(mailimap_acl_listrights_data_free, (struct mailimap_acl_listrights_data * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_acl_myrights_data *, mailimap_acl_myrights_data_new, (char * a0, char * a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailimap_acl_myrights_data_free, (struct mailimap_acl_myrights_data * a0), (a0))
LIBETPAN_WRAP_VOID(mailimap_acl_free, (struct mailimap_extension_data * a0), (a0))
LIBETPAN_WRAP_RET(int, mailimap_acl_setacl, (mailimap * a0, const char * a1, const char * a2, const char * a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailimap_acl_deleteacl, (mailimap * a0, const char * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailimap_acl_getacl, (mailimap * a0, const char * a1, clist ** a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailimap_acl_listrights, (mailimap * a0, const char * a1, const char * a2, struct mailimap_acl_listrights_data ** a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailimap_acl_myrights, (mailimap * a0, const char * a1, struct mailimap_acl_myrights_data ** a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailimap_has_acl, (mailimap * a0), (a0), 0)
LIBETPAN_WRAP_VOID(mailimap_annotatemore_attrib_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailimap_annotatemore_value_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailimap_annotatemore_entry_free, (char * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_annotatemore_att_value *, mailimap_annotatemore_att_value_new, (char * a0, char * a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailimap_annotatemore_att_value_free, (struct mailimap_annotatemore_att_value * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_annotatemore_entry_att *, mailimap_annotatemore_entry_att_new, (char * a0, clist * a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailimap_annotatemore_entry_att_free, (struct mailimap_annotatemore_entry_att * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_annotatemore_entry_att *, mailimap_annotatemore_entry_att_new_empty, (char * a0), (a0), NULL)
LIBETPAN_WRAP_RET(int, mailimap_annotatemore_entry_att_add, (struct mailimap_annotatemore_entry_att * a0, struct mailimap_annotatemore_att_value * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(struct mailimap_annotatemore_entry_list *, mailimap_annotatemore_entry_list_new, (int a0, clist * a1, clist * a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_VOID(mailimap_annotatemore_entry_list_free, (struct mailimap_annotatemore_entry_list * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_annotatemore_annotate_data *, mailimap_annotatemore_annotate_data_new, (char * a0, struct mailimap_annotatemore_entry_list * a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailimap_annotatemore_annotate_data_free, (struct mailimap_annotatemore_annotate_data * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_annotatemore_entry_match_list *, mailimap_annotatemore_entry_match_list_new, (clist * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailimap_annotatemore_entry_match_list_free, (struct mailimap_annotatemore_entry_match_list * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_annotatemore_attrib_match_list *, mailimap_annotatemore_attrib_match_list_new, (clist * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailimap_annotatemore_attrib_match_list_free, (struct mailimap_annotatemore_attrib_match_list * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_annotatemore_entry_match_list *, mailimap_annotatemore_entry_match_list_new_empty, (), (), NULL)
LIBETPAN_WRAP_RET(int, mailimap_annotatemore_entry_match_list_add, (struct mailimap_annotatemore_entry_match_list * a0, char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(struct mailimap_annotatemore_attrib_match_list *, mailimap_annotatemore_attrib_match_list_new_empty, (), (), NULL)
LIBETPAN_WRAP_RET(int, mailimap_annotatemore_attrib_match_list_add, (struct mailimap_annotatemore_attrib_match_list * a0, char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(struct mailimap_annotatemore_entry_att_list *, mailimap_annotatemore_entry_att_list_new, (clist * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailimap_annotatemore_entry_att_list_free, (struct mailimap_annotatemore_entry_att_list * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_annotatemore_entry_att_list *, mailimap_annotatemore_entry_att_list_new_empty, (), (), NULL)
LIBETPAN_WRAP_RET(int, mailimap_annotatemore_entry_att_list_add, (struct mailimap_annotatemore_entry_att_list * a0, struct mailimap_annotatemore_entry_att * a1), (a0, a1), 0)
LIBETPAN_WRAP_VOID(mailimap_annotatemore_free, (struct mailimap_extension_data * a0), (a0))
LIBETPAN_WRAP_RET(int, mailimap_annotatemore_getannotation, (mailimap * a0, const char * a1, struct mailimap_annotatemore_entry_match_list * a2, struct mailimap_annotatemore_attrib_match_list * a3, clist ** a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(int, mailimap_annotatemore_setannotation, (mailimap * a0, const char * a1, struct mailimap_annotatemore_entry_att_list * a2, int * a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailimap_has_annotatemore, (mailimap * a0), (a0), 0)
LIBETPAN_WRAP_RET(struct mailimap_uidplus_resp_code_apnd *, mailimap_uidplus_resp_code_apnd_new, (uint32_t a0, struct mailimap_set * a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailimap_uidplus_resp_code_apnd_free, (struct mailimap_uidplus_resp_code_apnd * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_uidplus_resp_code_copy *, mailimap_uidplus_resp_code_copy_new, (uint32_t a0, struct mailimap_set * a1, struct mailimap_set * a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_VOID(mailimap_uidplus_resp_code_copy_free, (struct mailimap_uidplus_resp_code_copy * a0), (a0))
LIBETPAN_WRAP_VOID(mailimap_uidplus_free, (struct mailimap_extension_data * a0), (a0))
LIBETPAN_WRAP_RET(int, mailimap_uid_expunge, (mailimap * a0, struct mailimap_set * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailimap_uidplus_copy, (mailimap * a0, struct mailimap_set * a1, const char * a2, uint32_t * a3, struct mailimap_set ** a4, struct mailimap_set ** a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN_WRAP_RET(int, mailimap_uidplus_uid_copy, (mailimap * a0, struct mailimap_set * a1, const char * a2, uint32_t * a3, struct mailimap_set ** a4, struct mailimap_set ** a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN_WRAP_RET(int, mailimap_uidplus_move, (mailimap * a0, struct mailimap_set * a1, const char * a2, uint32_t * a3, struct mailimap_set ** a4, struct mailimap_set ** a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN_WRAP_RET(int, mailimap_uidplus_uid_move, (mailimap * a0, struct mailimap_set * a1, const char * a2, uint32_t * a3, struct mailimap_set ** a4, struct mailimap_set ** a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN_WRAP_RET(int, mailimap_uidplus_append, (mailimap * a0, const char * a1, struct mailimap_flag_list * a2, struct mailimap_date_time * a3, const char * a4, size_t a5, uint32_t * a6, uint32_t * a7), (a0, a1, a2, a3, a4, a5, a6, a7), 0)
LIBETPAN_WRAP_RET(int, mailimap_uidplus_append_simple, (mailimap * a0, const char * a1, const char * a2, size_t a3, uint32_t * a4, uint32_t * a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN_WRAP_RET(int, mailimap_has_uidplus, (mailimap * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailimap_idle, (mailimap * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailimap_idle_done, (mailimap * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailimap_idle_get_fd, (mailimap * a0), (a0), 0)
LIBETPAN_WRAP_VOID(mailimap_idle_set_delay, (mailimap * a0, long int a1), (a0, a1))
LIBETPAN_WRAP_RET(long int, mailimap_idle_get_done_delay, (mailimap * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailimap_has_idle, (mailimap * a0), (a0), 0)
LIBETPAN_WRAP_RET(struct mailimap_quota_quota_resource *, mailimap_quota_quota_resource_new, (char * a0, uint32_t a1, uint32_t a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_VOID(mailimap_quota_quota_resource_free, (struct mailimap_quota_quota_resource * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_quota_quota_data *, mailimap_quota_quota_data_new, (char * a0, clist * a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailimap_quota_quota_data_free, (struct mailimap_quota_quota_data * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_quota_quotaroot_data *, mailimap_quota_quotaroot_data_new, (char * a0, clist * a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailimap_quota_quotaroot_data_free, (struct mailimap_quota_quotaroot_data * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_quota_complete_data *, mailimap_quota_complete_data_new, (struct mailimap_quota_quotaroot_data * a0, clist * a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailimap_quota_complete_data_free, (struct mailimap_quota_complete_data * a0), (a0))
LIBETPAN_WRAP_VOID(mailimap_quota_free, (struct mailimap_extension_data * a0), (a0))
LIBETPAN_WRAP_RET(int, mailimap_quota_getquotaroot, (mailimap * a0, const char * a1, struct mailimap_quota_complete_data ** a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailimap_has_quota, (mailimap * a0), (a0), 0)
LIBETPAN_WRAP_RET(struct mailimap_namespace_response_extension *, mailimap_namespace_response_extension_new, (char * a0, clist * a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailimap_namespace_response_extension_free, (struct mailimap_namespace_response_extension * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_namespace_info *, mailimap_namespace_info_new, (char * a0, char a1, clist * a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_VOID(mailimap_namespace_info_free, (struct mailimap_namespace_info * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_namespace_item *, mailimap_namespace_item_new, (clist * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailimap_namespace_item_free, (struct mailimap_namespace_item * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_namespace_data *, mailimap_namespace_data_new, (struct mailimap_namespace_item * a0, struct mailimap_namespace_item * a1, struct mailimap_namespace_item * a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_VOID(mailimap_namespace_data_free, (struct mailimap_namespace_data * a0), (a0))
LIBETPAN_WRAP_RET(int, mailimap_namespace, (mailimap * a0, struct mailimap_namespace_data ** a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailimap_has_namespace, (mailimap * a0), (a0), 0)
LIBETPAN_WRAP_RET(struct mailimap_id_params_list *, mailimap_id_params_list_new, (clist * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailimap_id_params_list_free, (struct mailimap_id_params_list * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_id_param *, mailimap_id_param_new, (char * a0, char * a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailimap_id_param_free, (struct mailimap_id_param * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_id_params_list *, mailimap_id_params_list_new_empty, (), (), NULL)
LIBETPAN_WRAP_RET(int, mailimap_id_params_list_add_name_value, (struct mailimap_id_params_list * a0, char * a1, char * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailimap_has_id, (mailimap * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailimap_id, (mailimap * a0, struct mailimap_id_params_list * a1, struct mailimap_id_params_list ** a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailimap_id_basic, (mailimap * a0, const char * a1, const char * a2, char ** a3, char ** a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(int, mailimap_enable, (mailimap * a0, struct mailimap_capability_data * a1, struct mailimap_capability_data ** a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailimap_has_enable, (mailimap * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailimap_xlist, (mailimap * a0, const char * a1, const char * a2, clist ** a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailimap_has_xlist, (mailimap * a0), (a0), 0)
LIBETPAN_WRAP_RET(struct mailimap_fetch_att *, mailimap_fetch_att_new_xgmlabels, (), (), NULL)
LIBETPAN_WRAP_RET(int, mailimap_has_xgmlabels, (mailimap * a0), (a0), 0)
LIBETPAN_WRAP_RET(struct mailimap_msg_att_xgmlabels *, mailimap_msg_att_xgmlabels_new, (clist * a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_msg_att_xgmlabels *, mailimap_msg_att_xgmlabels_new_empty, (), (), NULL)
LIBETPAN_WRAP_RET(int, mailimap_msg_att_xgmlabels_add, (struct mailimap_msg_att_xgmlabels * a0, char * a1), (a0, a1), 0)
LIBETPAN_WRAP_VOID(mailimap_msg_att_xgmlabels_free, (struct mailimap_msg_att_xgmlabels * a0), (a0))
LIBETPAN_WRAP_RET(int, mailimap_store_xgmlabels, (mailimap * a0, struct mailimap_set * a1, int a2, int a3, struct mailimap_msg_att_xgmlabels * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(int, mailimap_uid_store_xgmlabels, (mailimap * a0, struct mailimap_set * a1, int a2, int a3, struct mailimap_msg_att_xgmlabels * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(struct mailimap_fetch_att *, mailimap_fetch_att_new_xgmmsgid, (), (), NULL)
LIBETPAN_WRAP_RET(struct mailimap_fetch_att *, mailimap_fetch_att_new_xgmthrid, (), (), NULL)
LIBETPAN_WRAP_RET(struct mailimap_condstore_fetch_mod_resp *, mailimap_condstore_fetch_mod_resp_new, (uint64_t a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailimap_condstore_fetch_mod_resp_free, (struct mailimap_condstore_fetch_mod_resp * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_condstore_resptextcode *, mailimap_condstore_resptextcode_new, (int a0, uint64_t a1, struct mailimap_set * a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_VOID(mailimap_condstore_resptextcode_free, (struct mailimap_condstore_resptextcode * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_condstore_search *, mailimap_condstore_search_new, (clist * a0, uint64_t a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailimap_condstore_search_free, (struct mailimap_condstore_search * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_condstore_status_info *, mailimap_condstore_status_info_new, (uint64_t a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailimap_condstore_status_info_free, (struct mailimap_condstore_status_info * a0), (a0))
LIBETPAN_WRAP_RET(int, mailimap_store_unchangedsince, (mailimap * a0, struct mailimap_set * a1, uint64_t a2, struct mailimap_store_att_flags * a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailimap_uid_store_unchangedsince, (mailimap * a0, struct mailimap_set * a1, uint64_t a2, struct mailimap_store_att_flags * a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailimap_fetch_changedsince, (mailimap * a0, struct mailimap_set * a1, struct mailimap_fetch_type * a2, uint64_t a3, clist ** a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(int, mailimap_uid_fetch_changedsince, (mailimap * a0, struct mailimap_set * a1, struct mailimap_fetch_type * a2, uint64_t a3, clist ** a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(struct mailimap_fetch_att *, mailimap_fetch_att_new_modseq, (), (), NULL)
LIBETPAN_WRAP_RET(int, mailimap_search_modseq, (mailimap * a0, const char * a1, struct mailimap_search_key * a2, clist ** a3, uint64_t * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(int, mailimap_uid_search_modseq, (mailimap * a0, const char * a1, struct mailimap_search_key * a2, clist ** a3, uint64_t * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(int, mailimap_search_literalplus_modseq, (mailimap * a0, const char * a1, struct mailimap_search_key * a2, clist ** a3, uint64_t * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(int, mailimap_uid_search_literalplus_modseq, (mailimap * a0, const char * a1, struct mailimap_search_key * a2, clist ** a3, uint64_t * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(int, mailimap_select_condstore, (mailimap * a0, const char * a1, uint64_t * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailimap_examine_condstore, (mailimap * a0, const char * a1, uint64_t * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailimap_has_condstore, (mailimap * a0), (a0), 0)
LIBETPAN_WRAP_RET(struct mailimap_qresync_vanished *, mailimap_qresync_vanished_new, (int a0, struct mailimap_set * a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailimap_qresync_vanished_free, (struct mailimap_qresync_vanished * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_qresync_resptextcode *, mailimap_qresync_resptextcode_new, (int a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mailimap_qresync_resptextcode_free, (struct mailimap_qresync_resptextcode * a0), (a0))
LIBETPAN_WRAP_RET(int, mailimap_select_qresync, (mailimap * a0, const char * a1, uint32_t a2, uint64_t a3, struct mailimap_set * a4, struct mailimap_set * a5, struct mailimap_set * a6, clist ** a7, struct mailimap_qresync_vanished ** a8, uint64_t * a9), (a0, a1, a2, a3, a4, a5, a6, a7, a8, a9), 0)
LIBETPAN_WRAP_RET(int, mailimap_fetch_qresync, (mailimap * a0, struct mailimap_set * a1, struct mailimap_fetch_type * a2, uint64_t a3, clist ** a4, struct mailimap_qresync_vanished ** a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN_WRAP_RET(int, mailimap_uid_fetch_qresync, (mailimap * a0, struct mailimap_set * a1, struct mailimap_fetch_type * a2, uint64_t a3, clist ** a4, struct mailimap_qresync_vanished ** a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN_WRAP_RET(int, mailimap_has_qresync, (mailimap * a0), (a0), 0)
LIBETPAN_WRAP_RET(struct mailimap_sort_key *, mailimap_sort_key_new, (int a0, int a1, clist * a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_VOID(mailimap_sort_key_free, (struct mailimap_sort_key * a0), (a0))
LIBETPAN_WRAP_RET(struct mailimap_sort_key *, mailimap_sort_key_new_arrival, (int a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_sort_key *, mailimap_sort_key_new_cc, (int a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_sort_key *, mailimap_sort_key_new_date, (int a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_sort_key *, mailimap_sort_key_new_from, (int a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_sort_key *, mailimap_sort_key_new_size, (int a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_sort_key *, mailimap_sort_key_new_subject, (int a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_sort_key *, mailimap_sort_key_new_to, (int a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_sort_key *, mailimap_sort_key_new_multiple, (clist * a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailimap_sort_key *, mailimap_sort_key_new_multiple_empty, (), (), NULL)
LIBETPAN_WRAP_RET(int, mailimap_sort_key_multiple_add, (struct mailimap_sort_key * a0, struct mailimap_sort_key * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailimap_sort, (mailimap * a0, const char * a1, struct mailimap_sort_key * a2, struct mailimap_search_key * a3, clist ** a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(int, mailimap_uid_sort, (mailimap * a0, const char * a1, struct mailimap_sort_key * a2, struct mailimap_search_key * a3, clist ** a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_VOID(mailimap_sort_result_free, (clist * a0), (a0))
LIBETPAN_WRAP_RET(int, mailimap_has_sort, (mailimap * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailimap_compress, (mailimap * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailimap_has_compress_deflate, (mailimap * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailimap_oauth2_authenticate, (mailimap * a0, const char * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailimap_has_xoauth2, (mailimap * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailimap_connect, (mailimap * a0, mailstream * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailimap_append, (mailimap * a0, const char * a1, struct mailimap_flag_list * a2, struct mailimap_date_time * a3, const char * a4, size_t a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN_WRAP_RET(int, mailimap_noop, (mailimap * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailimap_logout, (mailimap * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailimap_capability, (mailimap * a0, struct mailimap_capability_data ** a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailimap_check, (mailimap * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailimap_close, (mailimap * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailimap_expunge, (mailimap * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailimap_copy, (mailimap * a0, struct mailimap_set * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailimap_uid_copy, (mailimap * a0, struct mailimap_set * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailimap_move, (mailimap * a0, struct mailimap_set * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailimap_uid_move, (mailimap * a0, struct mailimap_set * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailimap_create, (mailimap * a0, const char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailimap_delete, (mailimap * a0, const char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailimap_examine, (mailimap * a0, const char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailimap_fetch, (mailimap * a0, struct mailimap_set * a1, struct mailimap_fetch_type * a2, clist ** a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailimap_uid_fetch, (mailimap * a0, struct mailimap_set * a1, struct mailimap_fetch_type * a2, clist ** a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_VOID(mailimap_fetch_list_free, (clist * a0), (a0))
LIBETPAN_WRAP_RET(int, mailimap_list, (mailimap * a0, const char * a1, const char * a2, clist ** a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailimap_login, (mailimap * a0, const char * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailimap_authenticate, (mailimap * a0, const char * a1, const char * a2, const char * a3, const char * a4, const char * a5, const char * a6, const char * a7, const char * a8), (a0, a1, a2, a3, a4, a5, a6, a7, a8), 0)
LIBETPAN_WRAP_RET(int, mailimap_lsub, (mailimap * a0, const char * a1, const char * a2, clist ** a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_VOID(mailimap_list_result_free, (clist * a0), (a0))
LIBETPAN_WRAP_RET(int, mailimap_rename, (mailimap * a0, const char * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailimap_search, (mailimap * a0, const char * a1, struct mailimap_search_key * a2, clist ** a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailimap_uid_search, (mailimap * a0, const char * a1, struct mailimap_search_key * a2, clist ** a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailimap_search_literalplus, (mailimap * a0, const char * a1, struct mailimap_search_key * a2, clist ** a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailimap_uid_search_literalplus, (mailimap * a0, const char * a1, struct mailimap_search_key * a2, clist ** a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_VOID(mailimap_search_result_free, (clist * a0), (a0))
LIBETPAN_WRAP_RET(int, mailimap_select, (mailimap * a0, const char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailimap_custom_command, (mailimap * a0, const char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailimap_status, (mailimap * a0, const char * a1, struct mailimap_status_att_list * a2, struct mailimap_mailbox_data_status ** a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailimap_store, (mailimap * a0, struct mailimap_set * a1, struct mailimap_store_att_flags * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailimap_uid_store, (mailimap * a0, struct mailimap_set * a1, struct mailimap_store_att_flags * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailimap_subscribe, (mailimap * a0, const char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailimap_unsubscribe, (mailimap * a0, const char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailimap_starttls, (mailimap * a0), (a0), 0)
LIBETPAN_WRAP_RET(mailimap *, mailimap_new, (size_t a0, progress_function (*a1)), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailimap_free, (mailimap * a0), (a0))
LIBETPAN_WRAP_RET(int, mailimap_send_current_tag, (mailimap * a0), (a0), 0)
LIBETPAN_WRAP_RET(char *, mailimap_read_line, (mailimap * a0), (a0), NULL)
LIBETPAN_WRAP_RET(int, mailimap_parse_response, (mailimap * a0, struct mailimap_response ** a1), (a0, a1), 0)
LIBETPAN_WRAP_VOID(mailimap_set_progress_callback, (mailimap * a0, mailprogress_function (*a1), mailprogress_function (*a2), void * a3), (a0, a1, a2, a3))
LIBETPAN_WRAP_VOID(mailimap_set_msg_att_handler, (mailimap * a0, mailimap_msg_att_handler (*a1), void * a2), (a0, a1, a2))
LIBETPAN_WRAP_VOID(mailimap_set_msg_body_handler, (mailimap * a0, mailimap_msg_body_handler (*a1), void * a2), (a0, a1, a2))
LIBETPAN_WRAP_VOID(mailimap_set_timeout, (mailimap * a0, time_t a1), (a0, a1))
LIBETPAN_WRAP_RET(time_t, mailimap_get_timeout, (mailimap * a0), (a0), 0)
LIBETPAN_WRAP_VOID(mailimap_set_logger, (mailimap * a0, void (*a1) (mailimap *, int, const char *, size_t, void *), void * a2), (a0, a1, a2))
LIBETPAN_WRAP_RET(int, mailimap_is_163_workaround_enabled, (mailimap * a0), (a0), 0)
LIBETPAN_WRAP_VOID(mailimap_set_163_workaround_enabled, (mailimap * a0, int a1), (a0, a1))
LIBETPAN_WRAP_RET(int, mailimap_is_rambler_workaround_enabled, (mailimap * a0), (a0), 0)
LIBETPAN_WRAP_VOID(mailimap_set_rambler_workaround_enabled, (mailimap * a0, int a1), (a0, a1))
LIBETPAN_WRAP_RET(int, mailimap_is_qip_workaround_enabled, (mailimap * a0), (a0), 0)
LIBETPAN_WRAP_VOID(mailimap_set_qip_workaround_enabled, (mailimap * a0, int a1), (a0, a1))
LIBETPAN_WRAP_RET(int, imap_mailstorage_init, (struct mailstorage * a0, const char * a1, uint16_t a2, const char * a3, int a4, int a5, const char * a6, const char * a7, int a8, const char * a9), (a0, a1, a2, a3, a4, a5, a6, a7, a8, a9), 0)
LIBETPAN_WRAP_RET(int, imap_mailstorage_init_sasl, (struct mailstorage * a0, const char * a1, uint16_t a2, const char * a3, int a4, const char * a5, const char * a6, const char * a7, const char * a8, const char * a9, const char * a10, const char * a11, const char * a12, int a13, const char * a14), (a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14), 0)
LIBETPAN_WRAP_RET(int, imap_mailstorage_init_sasl_with_local_address, (struct mailstorage * a0, const char * a1, uint16_t a2, const char * a3, uint16_t a4, const char * a5, int a6, const char * a7, const char * a8, const char * a9, const char * a10, const char * a11, const char * a12, const char * a13, const char * a14, int a15, const char * a16), (a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15, a16), 0)
LIBETPAN_WRAP_RET(int, mailpop3_login_apop, (mailpop3 * a0, const char * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailpop3_login, (mailpop3 * a0, const char * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailpop3_header, (mailpop3 * a0, uint32_t a1, char ** a2, size_t * a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_VOID(mailpop3_header_free, (char * a0), (a0))
LIBETPAN_WRAP_RET(int, mailpop3_socket_connect, (mailpop3 * a0, const char * a1, uint16_t a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailpop3_socket_starttls, (mailpop3 * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailpop3_socket_starttls_with_callback, (mailpop3 * a0, void (*a1) (struct mailstream_ssl_context *, void *), void * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailpop3_ssl_connect, (mailpop3 * a0, const char * a1, uint16_t a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailpop3_ssl_connect_with_callback, (mailpop3 * a0, const char * a1, uint16_t a2, void (*a3) (struct mailstream_ssl_context *, void *), void * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(mailpop3 *, mailpop3_new, (size_t a0, progress_function (*a1)), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailpop3_free, (mailpop3 * a0), (a0))
LIBETPAN_WRAP_VOID(mailpop3_set_timeout, (mailpop3 * a0, time_t a1), (a0, a1))
LIBETPAN_WRAP_RET(time_t, mailpop3_get_timeout, (mailpop3 * a0), (a0), 0)
LIBETPAN_WRAP_VOID(mailpop3_set_progress_callback, (mailpop3 * a0, mailprogress_function (*a1), void * a2), (a0, a1, a2))
LIBETPAN_WRAP_RET(int, mailpop3_connect, (mailpop3 * a0, mailstream * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailpop3_quit, (mailpop3 * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailpop3_apop, (mailpop3 * a0, const char * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailpop3_user, (mailpop3 * a0, const char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailpop3_pass, (mailpop3 * a0, const char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailpop3_list, (mailpop3 * a0, carray ** a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailpop3_retr, (mailpop3 * a0, unsigned int a1, char ** a2, size_t * a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailpop3_top, (mailpop3 * a0, unsigned int a1, unsigned int a2, char ** a3, size_t * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(int, mailpop3_dele, (mailpop3 * a0, unsigned int a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailpop3_noop, (mailpop3 * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailpop3_rset, (mailpop3 * a0), (a0), 0)
LIBETPAN_WRAP_VOID(mailpop3_top_free, (char * a0), (a0))
LIBETPAN_WRAP_VOID(mailpop3_retr_free, (char * a0), (a0))
LIBETPAN_WRAP_RET(int, mailpop3_get_msg_info, (mailpop3 * a0, unsigned int a1, struct mailpop3_msg_info ** a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailpop3_capa, (mailpop3 * a0, clist ** a1), (a0, a1), 0)
LIBETPAN_WRAP_VOID(mailpop3_capa_resp_free, (clist * a0), (a0))
LIBETPAN_WRAP_RET(int, mailpop3_stat, (mailpop3 * a0, struct mailpop3_stat_response ** a1), (a0, a1), 0)
LIBETPAN_WRAP_VOID(mailpop3_stat_resp_free, (struct mailpop3_stat_response * a0), (a0))
LIBETPAN_WRAP_RET(int, mailpop3_stls, (mailpop3 * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, mailpop3_auth, (mailpop3 * a0, const char * a1, const char * a2, const char * a3, const char * a4, const char * a5, const char * a6, const char * a7, const char * a8), (a0, a1, a2, a3, a4, a5, a6, a7, a8), 0)
LIBETPAN_WRAP_VOID(mailpop3_set_logger, (mailpop3 * a0, void (*a1) (mailpop3 *, int, const char *, size_t, void *), void * a2), (a0, a1, a2))
LIBETPAN_WRAP_RET(int, pop3_mailstorage_init, (struct mailstorage * a0, const char * a1, uint16_t a2, const char * a3, int a4, int a5, const char * a6, const char * a7, int a8, const char * a9, const char * a10), (a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10), 0)
LIBETPAN_WRAP_RET(int, pop3_mailstorage_init_sasl, (struct mailstorage * a0, const char * a1, uint16_t a2, const char * a3, int a4, const char * a5, const char * a6, const char * a7, const char * a8, const char * a9, const char * a10, const char * a11, const char * a12, int a13, const char * a14, const char * a15), (a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15), 0)
LIBETPAN_WRAP_RET(int, pop3_mailstorage_init_sasl_with_local_address, (struct mailstorage * a0, const char * a1, uint16_t a2, const char * a3, uint16_t a4, const char * a5, int a6, const char * a7, const char * a8, const char * a9, const char * a10, const char * a11, const char * a12, const char * a13, const char * a14, int a15, const char * a16, const char * a17), (a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15, a16, a17), 0)
LIBETPAN_WRAP_RET(int, hotmail_mailstorage_init, (struct mailstorage * a0, char * a1, char * a2, int a3, char * a4, char * a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN_WRAP_RET(int, newsnntp_socket_connect, (newsnntp * a0, const char * a1, uint16_t a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, newsnntp_ssl_connect, (newsnntp * a0, const char * a1, uint16_t a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, newsnntp_ssl_connect_with_callback, (newsnntp * a0, const char * a1, uint16_t a2, void (*a3) (struct mailstream_ssl_context *, void *), void * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(newsnntp *, newsnntp_new, (size_t a0, progress_function (*a1)), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(newsnntp_free, (newsnntp * a0), (a0))
LIBETPAN_WRAP_VOID(newsnntp_set_logger, (newsnntp * a0, void (*a1) (newsnntp *, int, const char *, size_t, void *), void * a2), (a0, a1, a2))
LIBETPAN_WRAP_VOID(newsnntp_set_progress_callback, (newsnntp * a0, mailprogress_function (*a1), void * a2), (a0, a1, a2))
LIBETPAN_WRAP_VOID(newsnntp_set_timeout, (newsnntp * a0, time_t a1), (a0, a1))
LIBETPAN_WRAP_RET(time_t, newsnntp_get_timeout, (newsnntp * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, newsnntp_connect, (newsnntp * a0, mailstream * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, newsnntp_quit, (newsnntp * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, newsnntp_head, (newsnntp * a0, uint32_t a1, char ** a2, size_t * a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_VOID(newsnntp_head_free, (char * a0), (a0))
LIBETPAN_WRAP_RET(int, newsnntp_article, (newsnntp * a0, uint32_t a1, char ** a2, size_t * a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, newsnntp_article_by_message_id, (newsnntp * a0, char * a1, char ** a2, size_t * a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_VOID(newsnntp_article_free, (char * a0), (a0))
LIBETPAN_WRAP_RET(int, newsnntp_body, (newsnntp * a0, uint32_t a1, char ** a2, size_t * a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_VOID(newsnntp_body_free, (char * a0), (a0))
LIBETPAN_WRAP_RET(int, newsnntp_mode_reader, (newsnntp * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, newsnntp_date, (newsnntp * a0, struct tm * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, newsnntp_authinfo_username, (newsnntp * a0, const char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, newsnntp_authinfo_password, (newsnntp * a0, const char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, newsnntp_post, (newsnntp * a0, const char * a1, size_t a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, newsnntp_group, (newsnntp * a0, const char * a1, struct newsnntp_group_info ** a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_VOID(newsnntp_group_free, (struct newsnntp_group_info * a0), (a0))
LIBETPAN_WRAP_RET(int, newsnntp_list, (newsnntp * a0, clist ** a1), (a0, a1), 0)
LIBETPAN_WRAP_VOID(newsnntp_list_free, (clist * a0), (a0))
LIBETPAN_WRAP_RET(int, newsnntp_list_overview_fmt, (newsnntp * a0, clist ** a1), (a0, a1), 0)
LIBETPAN_WRAP_VOID(newsnntp_list_overview_fmt_free, (clist * a0), (a0))
LIBETPAN_WRAP_RET(int, newsnntp_list_active, (newsnntp * a0, const char * a1, clist ** a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_VOID(newsnntp_list_active_free, (clist * a0), (a0))
LIBETPAN_WRAP_RET(int, newsnntp_list_active_times, (newsnntp * a0, clist ** a1), (a0, a1), 0)
LIBETPAN_WRAP_VOID(newsnntp_list_active_times_free, (clist * a0), (a0))
LIBETPAN_WRAP_RET(int, newsnntp_list_distribution, (newsnntp * a0, clist ** a1), (a0, a1), 0)
LIBETPAN_WRAP_VOID(newsnntp_list_distribution_free, (clist * a0), (a0))
LIBETPAN_WRAP_RET(int, newsnntp_list_distrib_pats, (newsnntp * a0, clist ** a1), (a0, a1), 0)
LIBETPAN_WRAP_VOID(newsnntp_list_distrib_pats_free, (clist * a0), (a0))
LIBETPAN_WRAP_RET(int, newsnntp_list_newsgroups, (newsnntp * a0, const char * a1, clist ** a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_VOID(newsnntp_list_newsgroups_free, (clist * a0), (a0))
LIBETPAN_WRAP_RET(int, newsnntp_list_subscriptions, (newsnntp * a0, clist ** a1), (a0, a1), 0)
LIBETPAN_WRAP_VOID(newsnntp_list_subscriptions_free, (clist * a0), (a0))
LIBETPAN_WRAP_RET(int, newsnntp_listgroup, (newsnntp * a0, const char * a1, clist ** a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_VOID(newsnntp_listgroup_free, (clist * a0), (a0))
LIBETPAN_WRAP_RET(int, newsnntp_xhdr_single, (newsnntp * a0, const char * a1, uint32_t a2, clist ** a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, newsnntp_xhdr_range, (newsnntp * a0, const char * a1, uint32_t a2, uint32_t a3, clist ** a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_VOID(newsnntp_xhdr_free, (clist * a0), (a0))
LIBETPAN_WRAP_RET(int, newsnntp_xover_single, (newsnntp * a0, uint32_t a1, struct newsnntp_xover_resp_item ** a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, newsnntp_xover_range, (newsnntp * a0, uint32_t a1, uint32_t a2, clist ** a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_VOID(xover_resp_item_free, (struct newsnntp_xover_resp_item * a0), (a0))
LIBETPAN_WRAP_VOID(newsnntp_xover_resp_list_free, (clist * a0), (a0))
LIBETPAN_WRAP_RET(int, newsnntp_authinfo_generic, (newsnntp * a0, const char * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, nntp_mailstorage_init, (struct mailstorage * a0, const char * a1, uint16_t a2, const char * a3, int a4, int a5, const char * a6, const char * a7, int a8, const char * a9, const char * a10), (a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10), 0)
LIBETPAN_WRAP_RET(int, nntp_mailstorage_init_with_local_address, (struct mailstorage * a0, const char * a1, uint16_t a2, const char * a3, uint16_t a4, const char * a5, int a6, int a7, const char * a8, const char * a9, int a10, const char * a11, const char * a12), (a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12), 0)
LIBETPAN_WRAP_RET(struct maildir *, maildir_new, (const char * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(maildir_free, (struct maildir * a0), (a0))
LIBETPAN_WRAP_RET(int, maildir_update, (struct maildir * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, maildir_message_add_uid, (struct maildir * a0, const char * a1, size_t a2, char * a3, size_t a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(int, maildir_message_add, (struct maildir * a0, const char * a1, size_t a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, maildir_message_add_file_uid, (struct maildir * a0, int a1, char * a2, size_t a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, maildir_message_add_file, (struct maildir * a0, int a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(char *, maildir_message_get, (struct maildir * a0, const char * a1), (a0, a1), NULL)
LIBETPAN_WRAP_RET(int, maildir_message_remove, (struct maildir * a0, const char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, maildir_message_change_flags, (struct maildir * a0, const char * a1, int a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, maildir_mailstorage_init, (struct mailstorage * a0, const char * a1, int a2, const char * a3, const char * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(int, db_mailstorage_init, (struct mailstorage * a0, char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(struct newsfeed_item *, newsfeed_item_new, (struct newsfeed * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(newsfeed_item_free, (struct newsfeed_item * a0), (a0))
LIBETPAN_WRAP_RET(struct newsfeed *, newsfeed_item_get_feed, (struct newsfeed_item * a0), (a0), NULL)
LIBETPAN_WRAP_RET(const char *, newsfeed_item_get_url, (struct newsfeed_item * a0), (a0), NULL)
LIBETPAN_WRAP_RET(int, newsfeed_item_set_url, (struct newsfeed_item * a0, const char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(const char *, newsfeed_item_get_title, (struct newsfeed_item * a0), (a0), NULL)
LIBETPAN_WRAP_RET(int, newsfeed_item_set_title, (struct newsfeed_item * a0, const char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(const char *, newsfeed_item_get_summary, (struct newsfeed_item * a0), (a0), NULL)
LIBETPAN_WRAP_RET(int, newsfeed_item_set_summary, (struct newsfeed_item * a0, const char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(const char *, newsfeed_item_get_text, (struct newsfeed_item * a0), (a0), NULL)
LIBETPAN_WRAP_RET(int, newsfeed_item_set_text, (struct newsfeed_item * a0, const char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(const char *, newsfeed_item_get_author, (struct newsfeed_item * a0), (a0), NULL)
LIBETPAN_WRAP_RET(int, newsfeed_item_set_author, (struct newsfeed_item * a0, const char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(const char *, newsfeed_item_get_id, (struct newsfeed_item * a0), (a0), NULL)
LIBETPAN_WRAP_RET(int, newsfeed_item_set_id, (struct newsfeed_item * a0, const char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(time_t, newsfeed_item_get_date_published, (struct newsfeed_item * a0), (a0), 0)
LIBETPAN_WRAP_VOID(newsfeed_item_set_date_published, (struct newsfeed_item * a0, time_t a1), (a0, a1))
LIBETPAN_WRAP_RET(time_t, newsfeed_item_get_date_modified, (struct newsfeed_item * a0), (a0), 0)
LIBETPAN_WRAP_VOID(newsfeed_item_set_date_modified, (struct newsfeed_item * a0, time_t a1), (a0, a1))
LIBETPAN_WRAP_RET(struct newsfeed_item_enclosure *, newsfeed_item_get_enclosure, (struct newsfeed_item * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(newsfeed_item_set_enclosure, (struct newsfeed_item * a0, struct newsfeed_item_enclosure * a1), (a0, a1))
LIBETPAN_WRAP_RET(struct newsfeed_item_enclosure *, newsfeed_item_enclosure_new, (), (), NULL)
LIBETPAN_WRAP_VOID(newsfeed_item_enclosure_free, (struct newsfeed_item_enclosure * a0), (a0))
LIBETPAN_WRAP_RET(char *, newsfeed_item_enclosure_get_url, (struct newsfeed_item_enclosure * a0), (a0), NULL)
LIBETPAN_WRAP_RET(int, newsfeed_item_enclosure_set_url, (struct newsfeed_item_enclosure * a0, const char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(char *, newsfeed_item_enclosure_get_type, (struct newsfeed_item_enclosure * a0), (a0), NULL)
LIBETPAN_WRAP_RET(int, newsfeed_item_enclosure_set_type, (struct newsfeed_item_enclosure * a0, const char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(size_t, newsfeed_item_enclosure_get_size, (struct newsfeed_item_enclosure * a0), (a0), 0)
LIBETPAN_WRAP_VOID(newsfeed_item_enclosure_set_size, (struct newsfeed_item_enclosure * a0, size_t a1), (a0, a1))
LIBETPAN_WRAP_RET(struct newsfeed *, newsfeed_new, (), (), NULL)
LIBETPAN_WRAP_VOID(newsfeed_free, (struct newsfeed * a0), (a0))
LIBETPAN_WRAP_RET(int, newsfeed_get_response_code, (struct newsfeed * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, newsfeed_set_url, (struct newsfeed * a0, const char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(const char *, newsfeed_get_url, (struct newsfeed * a0), (a0), NULL)
LIBETPAN_WRAP_RET(int, newsfeed_set_title, (struct newsfeed * a0, const char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(const char *, newsfeed_get_title, (struct newsfeed * a0), (a0), NULL)
LIBETPAN_WRAP_RET(int, newsfeed_set_description, (struct newsfeed * a0, const char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(const char *, newsfeed_get_description, (struct newsfeed * a0), (a0), NULL)
LIBETPAN_WRAP_RET(int, newsfeed_set_language, (struct newsfeed * a0, const char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(const char *, newsfeed_get_language, (struct newsfeed * a0), (a0), NULL)
LIBETPAN_WRAP_RET(int, newsfeed_set_author, (struct newsfeed * a0, const char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(const char *, newsfeed_get_author, (struct newsfeed * a0), (a0), NULL)
LIBETPAN_WRAP_RET(int, newsfeed_set_generator, (struct newsfeed * a0, const char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(const char *, newsfeed_get_generator, (struct newsfeed * a0), (a0), NULL)
LIBETPAN_WRAP_RET(unsigned int, newsfeed_item_list_get_count, (struct newsfeed * a0), (a0), 0)
LIBETPAN_WRAP_RET(struct newsfeed_item *, newsfeed_get_item, (struct newsfeed * a0, unsigned int a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(newsfeed_set_date, (struct newsfeed * a0, time_t a1), (a0, a1))
LIBETPAN_WRAP_RET(time_t, newsfeed_get_date, (struct newsfeed * a0), (a0), 0)
LIBETPAN_WRAP_VOID(newsfeed_set_timeout, (struct newsfeed * a0, unsigned int a1), (a0, a1))
LIBETPAN_WRAP_RET(unsigned int, newsfeed_get_timeout, (struct newsfeed * a0), (a0), 0)
LIBETPAN_WRAP_RET(int, newsfeed_add_item, (struct newsfeed * a0, struct newsfeed_item * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, newsfeed_update, (struct newsfeed * a0, time_t a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, feed_mailstorage_init, (struct mailstorage * a0, const char * a1, int a2, const char * a3, const char * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(mailmessage *, mime_message_init, (struct mailmime * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(mime_message_detach_mime, (mailmessage * a0), (a0))
LIBETPAN_WRAP_RET(int, mime_message_set_tmpdir, (mailmessage * a0, char * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(mailmessage *, data_message_init, (char * a0, size_t a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(data_message_detach_mime, (mailmessage * a0), (a0))
LIBETPAN_WRAP_VOID(mailprivacy_mime_clear, (struct mailmime * a0), (a0))
LIBETPAN_WRAP_RET(FILE *, mailprivacy_get_tmp_file, (struct mailprivacy * a0, char * a1, size_t a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_RET(int, mailprivacy_get_tmp_filename, (struct mailprivacy * a0, char * a1, size_t a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(struct mailmime *, mailprivacy_new_file_part, (struct mailprivacy * a0, char * a1, char * a2, int a3), (a0, a1, a2, a3), NULL)
LIBETPAN_WRAP_RET(int, mailmime_substitute, (struct mailmime * a0, struct mailmime * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, mailprivacy_fetch_mime_body_to_file, (struct mailprivacy * a0, char * a1, size_t a2, mailmessage * a3, struct mailmime * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(int, mailprivacy_get_part_from_file, (struct mailprivacy * a0, int a1, int a2, char * a3, struct mailmime ** a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(int, mail_quote_filename, (char * a0, size_t a1, char * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_VOID(mailprivacy_prepare_mime, (struct mailmime * a0), (a0))
LIBETPAN_WRAP_RET(char *, mailprivacy_dup_imf_file, (struct mailprivacy * a0, char * a1), (a0, a1), NULL)
LIBETPAN_WRAP_RET(struct mailmime_fields *, mailprivacy_mime_fields_dup, (struct mailprivacy * a0, struct mailmime_fields * a1), (a0, a1), NULL)
LIBETPAN_WRAP_RET(struct mailmime_parameter *, mailmime_parameter_dup, (struct mailmime_parameter * a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailmime_composite_type *, mailmime_composite_type_dup, (struct mailmime_composite_type * a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailmime_discrete_type *, mailmime_discrete_type_dup, (struct mailmime_discrete_type * a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailmime_type *, mailmime_type_dup, (struct mailmime_type * a0), (a0), NULL)
LIBETPAN_WRAP_RET(struct mailmime_content *, mailmime_content_dup, (struct mailmime_content * a0), (a0), NULL)
LIBETPAN_WRAP_RET(int, mailprivacy_fetch_decoded_to_file, (struct mailprivacy * a0, char * a1, size_t a2, mailmessage * a3, struct mailmime * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(int, mailprivacy_get_mime, (struct mailprivacy * a0, int a1, int a2, char * a3, size_t a4, struct mailmime ** a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN_WRAP_RET(struct mailprivacy *, mailprivacy_new, (char * a0, int a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailprivacy_free, (struct mailprivacy * a0), (a0))
LIBETPAN_WRAP_RET(int, mailprivacy_msg_get_bodystructure, (struct mailprivacy * a0, mailmessage * a1, struct mailmime ** a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_VOID(mailprivacy_msg_flush, (struct mailprivacy * a0, mailmessage * a1), (a0, a1))
LIBETPAN_WRAP_RET(int, mailprivacy_msg_fetch_section, (struct mailprivacy * a0, mailmessage * a1, struct mailmime * a2, char ** a3, size_t * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(int, mailprivacy_msg_fetch_section_header, (struct mailprivacy * a0, mailmessage * a1, struct mailmime * a2, char ** a3, size_t * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(int, mailprivacy_msg_fetch_section_mime, (struct mailprivacy * a0, mailmessage * a1, struct mailmime * a2, char ** a3, size_t * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(int, mailprivacy_msg_fetch_section_body, (struct mailprivacy * a0, mailmessage * a1, struct mailmime * a2, char ** a3, size_t * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_VOID(mailprivacy_msg_fetch_result_free, (struct mailprivacy * a0, mailmessage * a1, char * a2), (a0, a1, a2))
LIBETPAN_WRAP_RET(int, mailprivacy_msg_fetch, (struct mailprivacy * a0, mailmessage * a1, char ** a2, size_t * a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailprivacy_msg_fetch_header, (struct mailprivacy * a0, mailmessage * a1, char ** a2, size_t * a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, mailprivacy_register, (struct mailprivacy * a0, struct mailprivacy_protocol * a1), (a0, a1), 0)
LIBETPAN_WRAP_VOID(mailprivacy_unregister, (struct mailprivacy * a0, struct mailprivacy_protocol * a1), (a0, a1))
LIBETPAN_WRAP_RET(char *, mailprivacy_get_encryption_name, (struct mailprivacy * a0, char * a1, char * a2), (a0, a1, a2), NULL)
LIBETPAN_WRAP_RET(int, mailprivacy_encrypt, (struct mailprivacy * a0, char * a1, char * a2, struct mailmime * a3, struct mailmime ** a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN_WRAP_RET(int, mailprivacy_encrypt_msg, (struct mailprivacy * a0, char * a1, char * a2, mailmessage * a3, struct mailmime * a4, struct mailmime ** a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN_WRAP_VOID(mailprivacy_debug, (struct mailprivacy * a0, FILE * a1), (a0, a1))
LIBETPAN_WRAP_RET(carray *, mailprivacy_get_protocols, (struct mailprivacy * a0), (a0), NULL)
LIBETPAN_WRAP_RET(int, mailprivacy_is_encrypted, (struct mailprivacy * a0, mailmessage * a1, struct mailmime * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_VOID(mailprivacy_recursive_unregister_mime, (struct mailprivacy * a0, struct mailmime * a1), (a0, a1))
LIBETPAN_WRAP_RET(struct mailengine *, libetpan_engine_new, (struct mailprivacy * a0), (a0), NULL)
LIBETPAN_WRAP_VOID(libetpan_engine_free, (struct mailengine * a0), (a0))
LIBETPAN_WRAP_RET(struct mailprivacy *, libetpan_engine_get_privacy, (struct mailengine * a0), (a0), NULL)
LIBETPAN_WRAP_RET(int, libetpan_message_ref, (struct mailengine * a0, mailmessage * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, libetpan_message_unref, (struct mailengine * a0, mailmessage * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, libetpan_message_mime_ref, (struct mailengine * a0, mailmessage * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, libetpan_message_mime_unref, (struct mailengine * a0, mailmessage * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, libetpan_folder_get_msg_list, (struct mailengine * a0, struct mailfolder * a1, struct mailmessage_list ** a2, struct mailmessage_list ** a3), (a0, a1, a2, a3), 0)
LIBETPAN_WRAP_RET(int, libetpan_folder_fetch_env_list, (struct mailengine * a0, struct mailfolder * a1, struct mailmessage_list * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_VOID(libetpan_folder_free_msg_list, (struct mailengine * a0, struct mailfolder * a1, struct mailmessage_list * a2), (a0, a1, a2))
LIBETPAN_WRAP_RET(int, libetpan_storage_add, (struct mailengine * a0, struct mailstorage * a1), (a0, a1), 0)
LIBETPAN_WRAP_VOID(libetpan_storage_remove, (struct mailengine * a0, struct mailstorage * a1), (a0, a1))
LIBETPAN_WRAP_RET(int, libetpan_storage_connect, (struct mailengine * a0, struct mailstorage * a1), (a0, a1), 0)
LIBETPAN_WRAP_VOID(libetpan_storage_disconnect, (struct mailengine * a0, struct mailstorage * a1), (a0, a1))
LIBETPAN_WRAP_RET(int, libetpan_storage_used, (struct mailengine * a0, struct mailstorage * a1), (a0, a1), 0)
LIBETPAN_WRAP_RET(int, libetpan_folder_connect, (struct mailengine * a0, struct mailfolder * a1), (a0, a1), 0)
LIBETPAN_WRAP_VOID(libetpan_folder_disconnect, (struct mailengine * a0, struct mailfolder * a1), (a0, a1))
LIBETPAN_WRAP_RET(struct mailfolder *, libetpan_message_get_folder, (struct mailengine * a0, mailmessage * a1), (a0, a1), NULL)
LIBETPAN_WRAP_RET(struct mailstorage *, libetpan_message_get_storage, (struct mailengine * a0, mailmessage * a1), (a0, a1), NULL)
LIBETPAN_WRAP_RET(int, libetpan_message_register, (struct mailengine * a0, struct mailfolder * a1, mailmessage * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_VOID(libetpan_engine_debug, (struct mailengine * a0, FILE * a1), (a0, a1))
LIBETPAN_WRAP_RET(int, mailprivacy_gnupg_init, (struct mailprivacy * a0), (a0), 0)
LIBETPAN_WRAP_VOID(mailprivacy_gnupg_done, (struct mailprivacy * a0), (a0))
LIBETPAN_WRAP_RET(clist *, mailprivacy_gnupg_encryption_id_list, (struct mailprivacy * a0, mailmessage * a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailprivacy_gnupg_encryption_id_list_clear, (struct mailprivacy * a0, mailmessage * a1), (a0, a1))
LIBETPAN_WRAP_RET(int, mailprivacy_gnupg_set_encryption_id, (struct mailprivacy * a0, char * a1, char * a2), (a0, a1, a2), 0)
LIBETPAN_WRAP_RET(int, mailprivacy_smime_init, (struct mailprivacy * a0), (a0), 0)
LIBETPAN_WRAP_VOID(mailprivacy_smime_done, (struct mailprivacy * a0), (a0))
LIBETPAN_WRAP_VOID(mailprivacy_smime_set_cert_dir, (struct mailprivacy * a0, char * a1), (a0, a1))
LIBETPAN_WRAP_VOID(mailprivacy_smime_set_CA_dir, (struct mailprivacy * a0, char * a1), (a0, a1))
LIBETPAN_WRAP_VOID(mailprivacy_smime_set_CA_check, (struct mailprivacy * a0, int a1), (a0, a1))
LIBETPAN_WRAP_VOID(mailprivacy_smime_set_store_cert, (struct mailprivacy * a0, int a1), (a0, a1))
LIBETPAN_WRAP_VOID(mailprivacy_smime_set_private_keys_dir, (struct mailprivacy * a0, char * a1), (a0, a1))
LIBETPAN_WRAP_RET(clist *, mailprivacy_smime_encryption_id_list, (struct mailprivacy * a0, mailmessage * a1), (a0, a1), NULL)
LIBETPAN_WRAP_VOID(mailprivacy_smime_encryption_id_list_clear, (struct mailprivacy * a0, mailmessage * a1), (a0, a1))
LIBETPAN_WRAP_RET(int, mailprivacy_smime_set_encryption_id, (struct mailprivacy * a0, char * a1, char * a2), (a0, a1, a2), 0)

/* ============================================================================
 * libetpan_dyn.c end
 * ========================================================================== */
