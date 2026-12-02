/* ============================================================================
 * libetpan2_dyn.c — libetpan 2.x 动态加载封装层（公开头文件 API 全量封装）
 *
 * 统计：导出函数 2368 / 封装 1764 / 跳过内部导出 604 / 数据符号 54 /
 *       static inline 8 / 函数式宏 14
 * 目标库：libetpan 2.0.1（API_CURRENT=27，SONAME=libetpan.so.27）
 * 设计要点（与 rtdb/libetpan1_dyn.c 一致，但 helper 前缀为 libetpan2_）：
 *   1. 单文件、无自定义 .h、无 wrapper 层；链接期不链接目标库（只 -ldl）。
 *   2. 每个封装函数首次调用时才 dlsym 并缓存；未调用的 API 不解析。
 *   3. 编译期引入官方头文件 <libetpan/libetpan.h> 校验强类型签名；
 *      无最小 ABI 回退，缺头文件时直接 #error。
 *   4. 加载顺序：显式路径 > LIBETPAN2_DYN_LIB > 系统 search path > soname
 *      > Nix > 平台默认路径。默认只尝试 2.x SONAME，不回退 libetpan.so.26。
 *   5. 54 个数据符号定义为同名真实变量，加载成功后从目标库同步值。
 *   6. libetpan2_dyn_cleanup() 只复位状态，不 dlclose；返回对象可能仍存活。
 *   7. 多线程首次并发调用前需先显式调用 libetpan2_dyn_init(NULL)。
 *   8. 公开 API 函数名保持原样；1.x/2.x wrapper 不能链入同一个可执行文件。
 *   9. 未封装符号为公开头未声明的内部导出函数，清单见下（共 604 个）。
 *
 * 未封装的内部导出符号（共 604 个）：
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
 *   imapdriver_get_cached_envelope
 *   imapdriver_write_cached_envelope
 *   is_etoken_char
 *   lep_MD5Final
 *   lep_MD5Init
 *   lep_MD5Update
 *   lep_hmac_md5
 *   lep_hmac_md5_final
 *   lep_hmac_md5_import
 *   lep_hmac_md5_init
 *   lep_hmac_md5_precalc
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
 *   mail_flags_add_extension
 *   mail_flags_compare
 *   mail_flags_has_extension
 *   mail_flags_remove_extension
 *   mail_flags_store_clear
 *   mail_flags_store_free
 *   mail_flags_store_get
 *   mail_flags_store_new
 *   mail_flags_store_set
 *   mail_flags_store_sort
 *   mail_get_service_port
 *   mail_mkgmtime
 *   mail_private_smime_clear_private_keys
 *   mail_serialize_clear
 *   mail_serialize_read
 *   mail_serialize_write
 *   mail_tcp_connect
 *   mail_tcp_connect_timeout
 *   mail_tcp_connect_with_local_address
 *   mail_tcp_connect_with_local_address_timeout
 *   mail_unix_connect_socket
 *   mailactivesync_command_folder_create
 *   mailactivesync_command_folder_delete
 *   mailactivesync_command_folder_sync
 *   mailactivesync_command_folder_update
 *   mailactivesync_command_get_item_estimate
 *   mailactivesync_command_get_item_estimate_multi
 *   mailactivesync_command_item_operations_fetch
 *   mailactivesync_command_item_operations_fetch_attachment
 *   mailactivesync_command_item_operations_fetch_body_part
 *   mailactivesync_command_item_operations_fetch_multi
 *   mailactivesync_command_mail_find
 *   mailactivesync_command_mail_search
 *   mailactivesync_command_move_items
 *   mailactivesync_command_options
 *   mailactivesync_command_ping
 *   mailactivesync_command_post
 *   mailactivesync_command_provision
 *   mailactivesync_command_resolve_recipients
 *   mailactivesync_command_resolve_recipients_ext
 *   mailactivesync_command_send_mail
 *   mailactivesync_command_send_mail_ext
 *   mailactivesync_command_settings_get_user_information
 *   mailactivesync_command_settings_set_device_information
 *   mailactivesync_command_smart_forward
 *   mailactivesync_command_smart_forward_ext
 *   mailactivesync_command_smart_reply
 *   mailactivesync_command_smart_reply_ext
 *   mailactivesync_command_sync
 *   mailactivesync_command_sync_multi
 *   mailactivesync_command_validate_cert
 *   mailactivesync_wbxml_decode
 *   mailactivesync_wbxml_document_free
 *   mailactivesync_wbxml_document_new
 *   mailactivesync_wbxml_encode
 *   mailactivesync_wbxml_node_add_child
 *   mailactivesync_wbxml_node_free
 *   mailactivesync_wbxml_node_new
 *   mailactivesync_wbxml_node_new_opaque
 *   mailactivesync_wbxml_node_new_text
 *   mailactivesync_wbxml_tag_lookup
 *   mailactivesync_wbxml_tag_name
 *   maildir_free
 *   maildir_get_messages_list
 *   maildir_message_add
 *   maildir_message_add_file
 *   maildir_message_add_file_uid
 *   maildir_message_add_uid
 *   maildir_message_change_flags
 *   maildir_message_get
 *   maildir_message_remove
 *   maildir_new
 *   maildir_update
 *   maildirdriver_flags_to_maildir_flags
 *   maildirdriver_maildir_error_to_mail_error
 *   maildirdriver_maildir_flags_to_flags
 *   maildriver_cache_clean_up
 *   maildriver_env_list_to_msg_list
 *   maildriver_env_list_to_msg_list_no_flags
 *   maildriver_generic_get_envelopes_list
 *   maildriver_imf_error_to_mail_error
 *   maildriver_message_cache_clean_up
 *   maildriver_quote_mailbox
 *   mailesmtp_parse_ehlo
 *   mailgmail_http_header_free
 *   mailgmail_http_header_new
 *   mailgmail_http_perform
 *   mailgmail_http_request_add_header
 *   mailgmail_http_request_free
 *   mailgmail_http_request_new
 *   mailgmail_http_request_set_body
 *   mailgmail_http_response_add_header
 *   mailgmail_http_response_free
 *   mailgmail_http_response_header_value
 *   mailgmail_http_response_new
 *   mailgmail_http_transport_free
 *   mailgmail_http_transport_new_curl
 *   mailgmail_http_transport_new_default
 *   mailgmail_http_transport_new_mailhttp
 *   mailgmail_http_transport_new_nsurlsession
 *   mailgmail_parser_parse_attachment
 *   mailgmail_parser_parse_error_message
 *   mailgmail_parser_parse_label
 *   mailgmail_parser_parse_label_list
 *   mailgmail_parser_parse_message
 *   mailgmail_parser_parse_message_list
 *   mailgmail_parser_parse_profile
 *   mailgmail_url_attachment_get
 *   mailgmail_url_label_get
 *   mailgmail_url_labels_list
 *   mailgmail_url_message_get
 *   mailgmail_url_messages_list
 *   mailgmail_url_profile_get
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
 *   mailimap_annotatemore_att_value_parse
 *   mailimap_annotatemore_attrib_parse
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
 *   mailimap_clientid_send
 *   mailimap_close_send
 *   mailimap_colon_parse
 *   mailimap_cont_req_or_resp_data_parse
 *   mailimap_continue_req_parse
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
 *   mailimap_quota_getquota_send
 *   mailimap_quota_getquotaroot_send
 *   mailimap_quota_parse
 *   mailimap_quota_quota_resource_parse
 *   mailimap_quoted_char_parse
 *   mailimap_quoted_send
 *   mailimap_rename_send
 *   mailimap_resp_cond_state_get_token_value
 *   mailimap_resp_text_code_1_get_token_value
 *   mailimap_resp_text_code_2_get_token_value
 *   mailimap_response_data_parse
 *   mailimap_response_parse
 *   mailimap_response_parse_with_context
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
 *   mailimap_uid_search_literalplus_send
 *   mailimap_uid_search_send
 *   mailimap_uid_sort_send
 *   mailimap_uid_store_send
 *   mailimap_uid_store_unchangedsince_optional
 *   mailimap_uidplus_parse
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
 *   mailjmap_private_add_auth_header
 *   mailjmap_private_clear_last_error
 *   mailjmap_private_normalize_parse_error
 *   mailjmap_private_remember_http_problem_diagnostics
 *   mailjmap_private_set_last_error_message_if_empty
 *   maillock_read_lock
 *   maillock_read_unlock
 *   maillock_write_lock
 *   maillock_write_unlock
 *   mailmbox_append_info_free
 *   mailmbox_append_info_new
 *   mailmbox_append_message
 *   mailmbox_append_message_list
 *   mailmbox_append_message_list_no_lock
 *   mailmbox_append_message_uid
 *   mailmbox_close
 *   mailmbox_copy_msg
 *   mailmbox_copy_msg_list
 *   mailmbox_delete_msg
 *   mailmbox_done
 *   mailmbox_expunge
 *   mailmbox_expunge_no_lock
 *   mailmbox_fetch_msg
 *   mailmbox_fetch_msg_headers
 *   mailmbox_fetch_msg_headers_no_lock
 *   mailmbox_fetch_msg_no_lock
 *   mailmbox_fetch_result_free
 *   mailmbox_folder_free
 *   mailmbox_folder_new
 *   mailmbox_init
 *   mailmbox_map
 *   mailmbox_msg_info_free
 *   mailmbox_msg_info_new
 *   mailmbox_msg_info_update
 *   mailmbox_open
 *   mailmbox_parse
 *   mailmbox_parse_additionnal
 *   mailmbox_read_lock
 *   mailmbox_read_unlock
 *   mailmbox_sync
 *   mailmbox_timestamp
 *   mailmbox_unmap
 *   mailmbox_validate_read_lock
 *   mailmbox_validate_write_lock
 *   mailmbox_write_lock
 *   mailmbox_write_unlock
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
 *   mailmh_folder_add_message
 *   mailmh_folder_add_message_file
 *   mailmh_folder_add_message_file_uid
 *   mailmh_folder_add_message_uid
 *   mailmh_folder_add_subfolder
 *   mailmh_folder_find
 *   mailmh_folder_free
 *   mailmh_folder_get_message_fd
 *   mailmh_folder_get_message_filename
 *   mailmh_folder_get_message_number
 *   mailmh_folder_get_message_size
 *   mailmh_folder_move_message
 *   mailmh_folder_new
 *   mailmh_folder_remove_message
 *   mailmh_folder_remove_subfolder
 *   mailmh_folder_rename_subfolder
 *   mailmh_folder_update
 *   mailmh_free
 *   mailmh_msg_info_free
 *   mailmh_msg_info_new
 *   mailmh_new
 *   mailmime_multipart_next_parse
 *   mailmime_rfc2231_normalize_disposition_parameters
 *   mailmime_rfc2231_normalize_parameters
 *   mailmime_rfc2231_parameter_has_base
 *   mailpgp_fingerprint_result_add
 *   mailpgp_fingerprint_result_add_key_id
 *   mailpgp_key_free_internal
 *   mailpgp_result_new
 *   mailpop3_capa_free
 *   mailpop3_capa_new
 *   mailpop3_stat_response_new
 *   mailprivacy_spawn_and_wait
 *   mailsasl_external_ref
 *   mailsasl_init_lock
 *   mailsasl_ref
 *   mailsasl_uninit_lock
 *   mailsasl_unref
 *   mailsem_internal_wait
 *   mailsession_append_message
 *   mailsession_append_message_flags
 *   mailsession_build_folder_name
 *   mailsession_check_folder
 *   mailsession_connect_path
 *   mailsession_connect_stream
 *   mailsession_copy_message
 *   mailsession_create_folder
 *   mailsession_delete_folder
 *   mailsession_examine_folder
 *   mailsession_expunge_folder
 *   mailsession_free
 *   mailsession_get_envelopes_list
 *   mailsession_get_message
 *   mailsession_get_message_by_uid
 *   mailsession_get_messages_list
 *   mailsession_list_folders
 *   mailsession_login
 *   mailsession_login_sasl
 *   mailsession_logout
 *   mailsession_lsub_folders
 *   mailsession_messages_number
 *   mailsession_move_message
 *   mailsession_new
 *   mailsession_noop
 *   mailsession_parameters
 *   mailsession_recent_number
 *   mailsession_remove_message
 *   mailsession_rename_folder
 *   mailsession_select_folder
 *   mailsession_starttls
 *   mailsession_status_folder
 *   mailsession_subscribe_folder
 *   mailsession_unseen_number
 *   mailsession_unsubscribe_folder
 *   mailsmtp_read_response
 *   mailsmtp_send_command
 *   mailsmtp_send_command_private
 *   mailsmtp_status
 *   mailstorage_generic_auth
 *   mailstorage_generic_auth_sasl
 *   mailstorage_generic_connect
 *   mailstorage_generic_connect_with_local_address
 *   mailstorage_generic_connect_with_local_address_tls
 *   mailstream_cancel_ack
 *   mailstream_cancel_cancelled
 *   mailstream_cancel_free
 *   mailstream_cancel_get_fd
 *   mailstream_cancel_new
 *   mailstream_cancel_notify
 *   mailstream_low_compress_open
 *   mailstream_low_compress_wait_idle
 *   mailstream_low_ssl_get_certificate_chain
 *   mailstream_openssl_low_driver
 *   mailstream_openssl_low_ssl_open
 *   mailstream_openssl_low_ssl_open_with_callback
 *   mailstream_openssl_low_ssl_open_with_server_name_callback_timeout
 *   mailstream_openssl_low_tls_open
 *   mailstream_openssl_low_tls_open_with_callback
 *   mailstream_openssl_low_tls_open_with_server_name_callback_timeout
 *   mailstream_openssl_open_low
 *   mailstream_openssl_ssl_get_certificate
 *   mailstream_openssl_ssl_get_fd
 *   mailstream_openssl_ssl_get_openssl_ssl_ctx
 *   mailstream_openssl_ssl_init_lock
 *   mailstream_openssl_ssl_init_not_required
 *   mailstream_openssl_ssl_open
 *   mailstream_openssl_ssl_open_with_callback
 *   mailstream_openssl_ssl_open_with_server_name_callback_timeout
 *   mailstream_openssl_ssl_set_client_certicate
 *   mailstream_openssl_ssl_set_client_certificate_data
 *   mailstream_openssl_ssl_set_client_private_key_data
 *   mailstream_openssl_ssl_set_server_certicate
 *   mailstream_openssl_ssl_set_server_name
 *   mailstream_openssl_ssl_set_server_name_callback
 *   mailstream_openssl_ssl_uninit_lock
 *   mailstream_ssl_init_lock
 *   mailstream_ssl_uninit_lock
 *   mbox_get_locked_messages_list
 *   mbox_get_messages_list
 *   mbox_get_uid_messages_list
 *   mboxdriver_fetch_header
 *   mboxdriver_fetch_msg
 *   mboxdriver_fetch_size
 *   mboxdriver_get_cached_flags
 *   mboxdriver_mbox_error_to_mail_error
 *   mboxdriver_write_cached_flags
 *   mh_get_messages_list
 *   mhdriver_fetch_header
 *   mhdriver_fetch_message
 *   mhdriver_fetch_size
 *   mhdriver_get_cached_flags
 *   mhdriver_mh_error_to_mail_error
 *   mhdriver_write_cached_flags
 *   mime_message_detach_mime
 *   mime_message_init
 *   mime_message_set_tmpdir
 *   mmapstring_init_lock
 *   mmapstring_uninit_lock
 *   newsfeed_add_item
 *   newsfeed_free
 *   newsfeed_get_author
 *   newsfeed_get_date
 *   newsfeed_get_description
 *   newsfeed_get_generator
 *   newsfeed_get_item
 *   newsfeed_get_language
 *   newsfeed_get_response_code
 *   newsfeed_get_timeout
 *   newsfeed_get_title
 *   newsfeed_get_url
 *   newsfeed_iso8601_date_parse
 *   newsfeed_item_enclosure_free
 *   newsfeed_item_enclosure_get_size
 *   newsfeed_item_enclosure_get_type
 *   newsfeed_item_enclosure_get_url
 *   newsfeed_item_enclosure_new
 *   newsfeed_item_enclosure_set_size
 *   newsfeed_item_enclosure_set_type
 *   newsfeed_item_enclosure_set_url
 *   newsfeed_item_free
 *   newsfeed_item_get_author
 *   newsfeed_item_get_date_modified
 *   newsfeed_item_get_date_published
 *   newsfeed_item_get_enclosure
 *   newsfeed_item_get_feed
 *   newsfeed_item_get_id
 *   newsfeed_item_get_summary
 *   newsfeed_item_get_text
 *   newsfeed_item_get_title
 *   newsfeed_item_get_url
 *   newsfeed_item_list_get_count
 *   newsfeed_item_new
 *   newsfeed_item_set_author
 *   newsfeed_item_set_date_modified
 *   newsfeed_item_set_date_published
 *   newsfeed_item_set_enclosure
 *   newsfeed_item_set_id
 *   newsfeed_item_set_summary
 *   newsfeed_item_set_text
 *   newsfeed_item_set_title
 *   newsfeed_item_set_url
 *   newsfeed_new
 *   newsfeed_parser_atom03_end
 *   newsfeed_parser_atom03_start
 *   newsfeed_parser_atom10_end
 *   newsfeed_parser_atom10_start
 *   newsfeed_parser_context_cleanup
 *   newsfeed_parser_context_init
 *   newsfeed_parser_end
 *   newsfeed_parser_get_attribute_value
 *   newsfeed_parser_rdf_end
 *   newsfeed_parser_rdf_start
 *   newsfeed_parser_rss20_end
 *   newsfeed_parser_rss20_start
 *   newsfeed_rfc822_date_parse
 *   newsfeed_set_author
 *   newsfeed_set_date
 *   newsfeed_set_description
 *   newsfeed_set_generator
 *   newsfeed_set_http_transport
 *   newsfeed_set_language
 *   newsfeed_set_timeout
 *   newsfeed_set_title
 *   newsfeed_set_url
 *   newsfeed_update
 *   newsfeed_writefunc
 *   nntp_get_messages_list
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
 *   pgp_is_clearsigned
 *   pgp_is_crypted_armor
 *   pop3_get_messages_list
 *   pop3driver_get_cached_flags
 *   pop3driver_header
 *   pop3driver_pop3_error_to_mail_error
 *   pop3driver_retr
 *   pop3driver_size
 *   pop3driver_write_cached_flags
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
#    define LIBETPAN2_DYN_HAVE_HEADER 1
#  endif
#endif
#ifndef LIBETPAN2_DYN_HAVE_HEADER
#  error "libetpan2_dyn.c requires libetpan 2.x <libetpan/libetpan.h> at compile time"
#endif

/* ============================================================
 * 平台适配层：统一动态库 API 与默认库名
 * ============================================================ */
#ifdef _WIN32
#  include <windows.h>
typedef HMODULE libetpan2_lib_handle_t;
static libetpan2_lib_handle_t libetpan2_load_lib(const char *path) { return LoadLibraryA(path); }
static void *libetpan2_get_sym(libetpan2_lib_handle_t h, const char *name) {
    return (void *)GetProcAddress(h, name);
}
static void libetpan2_free_lib(libetpan2_lib_handle_t h) { if (h) FreeLibrary(h); }
static const char *libetpan2_lib_error(void) { return "LoadLibrary failed"; }
#  define LIBETPAN2_PATH_SEP ';'
#else
#  include <dlfcn.h>
typedef void *libetpan2_lib_handle_t;
static libetpan2_lib_handle_t libetpan2_load_lib(const char *path) {
    return dlopen(path, RTLD_LAZY | RTLD_LOCAL);
}
static void *libetpan2_get_sym(libetpan2_lib_handle_t h, const char *name) { return dlsym(h, name); }
static void libetpan2_free_lib(libetpan2_lib_handle_t h) { if (h) dlclose(h); }
static const char *libetpan2_lib_error(void) { return dlerror(); }
#  define LIBETPAN2_PATH_SEP ':'
#endif

/* ============================================================
 * 全局状态
 * ============================================================ */
static libetpan2_lib_handle_t libetpan2_handle = NULL;
static int libetpan2_init_state = 0;

#define LIBETPAN2_MAX_CANDIDATES 64
#define LIBETPAN2_PATH_BUF_LEN   1024

static const char *libetpan2_defaults[] = {
    "libetpan.so.27", "libetpan.so",
    "libetpan.27.dylib", "libetpan.dylib",
    "libetpan-27.dll", "libetpan.dll"
};

static void *libetpan2_sym(const char *name) {
    return libetpan2_handle ? libetpan2_get_sym(libetpan2_handle, name) : NULL;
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
void libetpan2_dyn_sync_globals(void) {
    void *p;
    (void)p;
    if ((p = libetpan2_sym("data_message_driver")) != NULL) memcpy(&data_message_driver, p, sizeof(data_message_driver));
    if ((p = libetpan2_sym("db_message_driver")) != NULL) memcpy(&db_message_driver, p, sizeof(db_message_driver));
    if ((p = libetpan2_sym("db_session_driver")) != NULL) memcpy(&db_session_driver, p, sizeof(db_session_driver));
    if ((p = libetpan2_sym("extended_charconv")) != NULL) memcpy(&extended_charconv, p, sizeof(extended_charconv));
    if ((p = libetpan2_sym("feed_message_driver")) != NULL) memcpy(&feed_message_driver, p, sizeof(feed_message_driver));
    if ((p = libetpan2_sym("feed_session_driver")) != NULL) memcpy(&feed_session_driver, p, sizeof(feed_session_driver));
    if ((p = libetpan2_sym("imap_cached_message_driver")) != NULL) memcpy(&imap_cached_message_driver, p, sizeof(imap_cached_message_driver));
    if ((p = libetpan2_sym("imap_cached_session_driver")) != NULL) memcpy(&imap_cached_session_driver, p, sizeof(imap_cached_session_driver));
    if ((p = libetpan2_sym("imap_message_driver")) != NULL) memcpy(&imap_message_driver, p, sizeof(imap_message_driver));
    if ((p = libetpan2_sym("imap_session_driver")) != NULL) memcpy(&imap_session_driver, p, sizeof(imap_session_driver));
    if ((p = libetpan2_sym("maildir_cached_message_driver")) != NULL) memcpy(&maildir_cached_message_driver, p, sizeof(maildir_cached_message_driver));
    if ((p = libetpan2_sym("maildir_cached_session_driver")) != NULL) memcpy(&maildir_cached_session_driver, p, sizeof(maildir_cached_session_driver));
    if ((p = libetpan2_sym("maildir_message_driver")) != NULL) memcpy(&maildir_message_driver, p, sizeof(maildir_message_driver));
    if ((p = libetpan2_sym("maildir_session_driver")) != NULL) memcpy(&maildir_session_driver, p, sizeof(maildir_session_driver));
    if ((p = libetpan2_sym("mailimap_extension_acl")) != NULL) memcpy(&mailimap_extension_acl, p, sizeof(mailimap_extension_acl));
    if ((p = libetpan2_sym("mailimap_extension_annotatemore")) != NULL) memcpy(&mailimap_extension_annotatemore, p, sizeof(mailimap_extension_annotatemore));
    if ((p = libetpan2_sym("mailimap_extension_condstore")) != NULL) memcpy(&mailimap_extension_condstore, p, sizeof(mailimap_extension_condstore));
    if ((p = libetpan2_sym("mailimap_extension_enable")) != NULL) memcpy(&mailimap_extension_enable, p, sizeof(mailimap_extension_enable));
    if ((p = libetpan2_sym("mailimap_extension_id")) != NULL) memcpy(&mailimap_extension_id, p, sizeof(mailimap_extension_id));
    if ((p = libetpan2_sym("mailimap_extension_namespace")) != NULL) memcpy(&mailimap_extension_namespace, p, sizeof(mailimap_extension_namespace));
    if ((p = libetpan2_sym("mailimap_extension_qresync")) != NULL) memcpy(&mailimap_extension_qresync, p, sizeof(mailimap_extension_qresync));
    if ((p = libetpan2_sym("mailimap_extension_quota")) != NULL) memcpy(&mailimap_extension_quota, p, sizeof(mailimap_extension_quota));
    if ((p = libetpan2_sym("mailimap_extension_sort")) != NULL) memcpy(&mailimap_extension_sort, p, sizeof(mailimap_extension_sort));
    if ((p = libetpan2_sym("mailimap_extension_uidplus")) != NULL) memcpy(&mailimap_extension_uidplus, p, sizeof(mailimap_extension_uidplus));
    if ((p = libetpan2_sym("mailimap_extension_xgmlabels")) != NULL) memcpy(&mailimap_extension_xgmlabels, p, sizeof(mailimap_extension_xgmlabels));
    if ((p = libetpan2_sym("mailimap_extension_xgmmsgid")) != NULL) memcpy(&mailimap_extension_xgmmsgid, p, sizeof(mailimap_extension_xgmmsgid));
    if ((p = libetpan2_sym("mailimap_extension_xgmthrid")) != NULL) memcpy(&mailimap_extension_xgmthrid, p, sizeof(mailimap_extension_xgmthrid));
    if ((p = libetpan2_sym("mailimap_extension_xlist")) != NULL) memcpy(&mailimap_extension_xlist, p, sizeof(mailimap_extension_xlist));
    if ((p = libetpan2_sym("mailstream_cfstream_driver")) != NULL) memcpy(&mailstream_cfstream_driver, p, sizeof(mailstream_cfstream_driver));
    if ((p = libetpan2_sym("mailstream_cfstream_enabled")) != NULL) memcpy(&mailstream_cfstream_enabled, p, sizeof(mailstream_cfstream_enabled));
    if ((p = libetpan2_sym("mailstream_cfstream_voip_enabled")) != NULL) memcpy(&mailstream_cfstream_voip_enabled, p, sizeof(mailstream_cfstream_voip_enabled));
    if ((p = libetpan2_sym("mailstream_compress_driver")) != NULL) memcpy(&mailstream_compress_driver, p, sizeof(mailstream_compress_driver));
    if ((p = libetpan2_sym("mailstream_debug")) != NULL) memcpy(&mailstream_debug, p, sizeof(mailstream_debug));
    if ((p = libetpan2_sym("mailstream_logger")) != NULL) memcpy(&mailstream_logger, p, sizeof(mailstream_logger));
    if ((p = libetpan2_sym("mailstream_logger_id")) != NULL) memcpy(&mailstream_logger_id, p, sizeof(mailstream_logger_id));
    if ((p = libetpan2_sym("mailstream_network_delay")) != NULL) memcpy(&mailstream_network_delay, p, sizeof(mailstream_network_delay));
    if ((p = libetpan2_sym("mailstream_socket_driver")) != NULL) memcpy(&mailstream_socket_driver, p, sizeof(mailstream_socket_driver));
    if ((p = libetpan2_sym("mbox_cached_message_driver")) != NULL) memcpy(&mbox_cached_message_driver, p, sizeof(mbox_cached_message_driver));
    if ((p = libetpan2_sym("mbox_cached_session_driver")) != NULL) memcpy(&mbox_cached_session_driver, p, sizeof(mbox_cached_session_driver));
    if ((p = libetpan2_sym("mbox_message_driver")) != NULL) memcpy(&mbox_message_driver, p, sizeof(mbox_message_driver));
    if ((p = libetpan2_sym("mbox_session_driver")) != NULL) memcpy(&mbox_session_driver, p, sizeof(mbox_session_driver));
    if ((p = libetpan2_sym("mh_cached_message_driver")) != NULL) memcpy(&mh_cached_message_driver, p, sizeof(mh_cached_message_driver));
    if ((p = libetpan2_sym("mh_cached_session_driver")) != NULL) memcpy(&mh_cached_session_driver, p, sizeof(mh_cached_session_driver));
    if ((p = libetpan2_sym("mh_message_driver")) != NULL) memcpy(&mh_message_driver, p, sizeof(mh_message_driver));
    if ((p = libetpan2_sym("mh_session_driver")) != NULL) memcpy(&mh_session_driver, p, sizeof(mh_session_driver));
    if ((p = libetpan2_sym("mime_message_driver")) != NULL) memcpy(&mime_message_driver, p, sizeof(mime_message_driver));
    if ((p = libetpan2_sym("nntp_cached_message_driver")) != NULL) memcpy(&nntp_cached_message_driver, p, sizeof(nntp_cached_message_driver));
    if ((p = libetpan2_sym("nntp_cached_session_driver")) != NULL) memcpy(&nntp_cached_session_driver, p, sizeof(nntp_cached_session_driver));
    if ((p = libetpan2_sym("nntp_message_driver")) != NULL) memcpy(&nntp_message_driver, p, sizeof(nntp_message_driver));
    if ((p = libetpan2_sym("nntp_session_driver")) != NULL) memcpy(&nntp_session_driver, p, sizeof(nntp_session_driver));
    if ((p = libetpan2_sym("pop3_cached_message_driver")) != NULL) memcpy(&pop3_cached_message_driver, p, sizeof(pop3_cached_message_driver));
    if ((p = libetpan2_sym("pop3_cached_session_driver")) != NULL) memcpy(&pop3_cached_session_driver, p, sizeof(pop3_cached_session_driver));
    if ((p = libetpan2_sym("pop3_message_driver")) != NULL) memcpy(&pop3_message_driver, p, sizeof(pop3_message_driver));
    if ((p = libetpan2_sym("pop3_session_driver")) != NULL) memcpy(&pop3_session_driver, p, sizeof(pop3_session_driver));
}

/* ============================================================
 * 库加载
 * ============================================================ */
static int libetpan2_do_load(const char *library_path) {
    if (libetpan2_handle) return 0;

    static char bufs[LIBETPAN2_MAX_CANDIDATES][LIBETPAN2_PATH_BUF_LEN];
    const char *candidates[LIBETPAN2_MAX_CANDIDATES];
    int n = 0, i;

    if (library_path && *library_path && n < LIBETPAN2_MAX_CANDIDATES - 1) {
        snprintf(bufs[n], LIBETPAN2_PATH_BUF_LEN, "%s", library_path);
        candidates[n] = bufs[n]; n++;
    }
    const char *explicit_lib = getenv("LIBETPAN2_DYN_LIB");
    if (explicit_lib && *explicit_lib && n < LIBETPAN2_MAX_CANDIDATES - 1) {
        snprintf(bufs[n], LIBETPAN2_PATH_BUF_LEN, "%s", explicit_lib);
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
            while (p && *p && n < LIBETPAN2_MAX_CANDIDATES - 2) {
                char *sep = strchr(p, LIBETPAN2_PATH_SEP);
                if (sep) *sep = '\0';
                if (*p) {
                    for (i = 0; i < (int)(sizeof(libetpan2_defaults)/sizeof(libetpan2_defaults[0])); i++) {
                        if (n >= LIBETPAN2_MAX_CANDIDATES - 2) break;
                        snprintf(bufs[n], LIBETPAN2_PATH_BUF_LEN, "%s/%s", p, libetpan2_defaults[i]);
                        candidates[n] = bufs[n]; n++;
                    }
                }
                p = sep ? sep + 1 : NULL;
            }
            free(copy);
        }
    }

    for (i = 0; i < (int)(sizeof(libetpan2_defaults)/sizeof(libetpan2_defaults[0])) &&
              n < LIBETPAN2_MAX_CANDIDATES - 1; i++) {
        candidates[n++] = libetpan2_defaults[i];
    }
    const char *home = getenv("HOME");
    if (home && *home && n < LIBETPAN2_MAX_CANDIDATES - 1) {
        snprintf(bufs[n], LIBETPAN2_PATH_BUF_LEN, "%s/.nix-profile/lib/%s", home, libetpan2_defaults[0]);
        candidates[n] = bufs[n]; n++;
    }
    if (n < LIBETPAN2_MAX_CANDIDATES - 1) {
        snprintf(bufs[n], LIBETPAN2_PATH_BUF_LEN, "/nix/var/nix/profiles/default/lib/%s", libetpan2_defaults[0]);
        candidates[n] = bufs[n]; n++;
    }
    candidates[n] = NULL;

    for (i = 0; i < n; i++) {
        libetpan2_handle = libetpan2_load_lib(candidates[i]);
        if (libetpan2_handle) break;
    }
    if (!libetpan2_handle) {
        fprintf(stderr, "libetpan2_dyn: cannot load library (%s)\n", libetpan2_lib_error());
        return -1;
    }
    if (!libetpan2_get_sym(libetpan2_handle, "libetpan_get_version_major")) {
        fprintf(stderr, "libetpan2_dyn: loaded library does not export %s\n", "libetpan_get_version_major");
        libetpan2_free_lib(libetpan2_handle);
        libetpan2_handle = NULL;
        return -1;
    }
    fprintf(stderr, "libetpan2_dyn: loaded %s\n", candidates[i]);
    libetpan2_dyn_sync_globals();
    return 0;
}

int libetpan2_libok(void) {
    if (libetpan2_init_state == 0)
        libetpan2_init_state = (libetpan2_do_load(NULL) == 0) ? 1 : -1;
    return (libetpan2_init_state == 1 && libetpan2_handle != NULL) ? 1 : 0;
}

int libetpan2_dyn_init(const char *library_path) {
    if (libetpan2_do_load(library_path) == 0) {
        libetpan2_init_state = 1;
        return 0;
    }
    if (libetpan2_init_state == 0) libetpan2_init_state = -1;
    return -1;
}

void libetpan2_dyn_cleanup(void) {
    /* 不 dlclose：调用方可能仍持有 driver/session/mime 等返回对象。 */
    libetpan2_init_state = 0;
}

int libetpan2_dyn_has_symbol(const char *name) {
    if (!name || !*name) return 0;
    if (!libetpan2_libok()) return 0;
    return libetpan2_sym(name) != NULL;
}

/* ============================================================
 * WRAP 宏：首次调用 dlsym 并缓存；失败打印 stderr 并返回安全值
 * ============================================================ */
#define LIBETPAN2_WRAP_RET(ret, name, params, args, fallback)                     \
ret name params {                                                          \
    static ret (*fn) params = NULL;                                        \
    if (!fn) {                                                             \
        if (!libetpan2_libok()) return fallback;                             \
        *(void **)(&fn) = libetpan2_sym(#name);                               \
        if (!fn) {                                                         \
            fprintf(stderr, "libetpan2_dyn: dlsym failed: %s\n", #name);      \
            return fallback;                                               \
        }                                                                  \
    }                                                                      \
    return fn args;                                                        \
}

#define LIBETPAN2_WRAP_VOID(name, params, args)                                   \
void name params {                                                         \
    static void (*fn) params = NULL;                                       \
    if (!fn) {                                                             \
        if (!libetpan2_libok()) return;                                      \
        *(void **)(&fn) = libetpan2_sym(#name);                               \
        if (!fn) {                                                         \
            fprintf(stderr, "libetpan2_dyn: dlsym failed: %s\n", #name);      \
            return;                                                        \
        }                                                                  \
    }                                                                      \
    fn args;                                                               \
}

/* ---------- 全量函数封装（1764 个） ---------- */
LIBETPAN2_WRAP_RET(carray *, carray_new, (unsigned int a0), (a0), NULL)
LIBETPAN2_WRAP_RET(int, carray_add, (carray * a0, void * a1, unsigned int * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, carray_set_size, (carray * a0, unsigned int a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, carray_delete, (carray * a0, unsigned int a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, carray_delete_slow, (carray * a0, unsigned int a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, carray_delete_fast, (carray * a0, unsigned int a1), (a0, a1), 0)
LIBETPAN2_WRAP_VOID(carray_free, (carray * a0), (a0))
LIBETPAN2_WRAP_RET(int, charconv, (const char * a0, const char * a1, const char * a2, size_t a3, char ** a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, charconv_buffer, (const char * a0, const char * a1, const char * a2, size_t a3, char ** a4, size_t * a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN2_WRAP_VOID(charconv_buffer_free, (char * a0), (a0))
LIBETPAN2_WRAP_RET(char *, charconv_decode_mutf7, (const char * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(char *, charconv_encode_mutf7, (const char * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(chash *, chash_new, (unsigned int a0, int a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(chash_free, (chash * a0), (a0))
LIBETPAN2_WRAP_VOID(chash_clear, (chash * a0), (a0))
LIBETPAN2_WRAP_RET(int, chash_set, (chash * a0, chashdatum * a1, chashdatum * a2, chashdatum * a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, chash_get, (chash * a0, chashdatum * a1, chashdatum * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, chash_delete, (chash * a0, chashdatum * a1, chashdatum * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, chash_resize, (chash * a0, unsigned int a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(chashiter *, chash_begin, (chash * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(chashiter *, chash_next, (chash * a0, chashiter * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_RET(clist *, clist_new, (), (), NULL)
LIBETPAN2_WRAP_VOID(clist_free, (clist * a0), (a0))
LIBETPAN2_WRAP_RET(int, clist_insert_before, (clist * a0, clistiter * a1, void * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, clist_insert_after, (clist * a0, clistiter * a1, void * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(clistiter *, clist_delete, (clist * a0, clistiter * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(clist_foreach, (clist * a0, clist_func a1, void * a2), (a0, a1, a2))
LIBETPAN2_WRAP_VOID(clist_concat, (clist * a0, clist * a1), (a0, a1))
LIBETPAN2_WRAP_RET(void *, clist_nth_data, (clist * a0, int a1), (a0, a1), NULL)
LIBETPAN2_WRAP_RET(clistiter *, clist_nth, (clist * a0, int a1), (a0, a1), NULL)
LIBETPAN2_WRAP_RET(struct mailhttp_header *, mailhttp_header_new, (const char * a0, const char * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailhttp_header_free, (struct mailhttp_header * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailhttp_request *, mailhttp_request_new, (const char * a0, const char * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailhttp_request_free, (struct mailhttp_request * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailhttp_request_add_header, (struct mailhttp_request * a0, const char * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailhttp_request_set_body, (struct mailhttp_request * a0, const void * a1, size_t a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_VOID(mailhttp_request_set_body_sink, (struct mailhttp_request * a0, mailhttp_body_sink a1, void * a2), (a0, a1, a2))
LIBETPAN2_WRAP_RET(struct mailhttp_response *, mailhttp_response_new, (int a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailhttp_response_free, (struct mailhttp_response * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailhttp_response_add_header, (struct mailhttp_response * a0, const char * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(const char *, mailhttp_response_header_value, (const struct mailhttp_response * a0, const char * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_RET(int, mailhttp_response_set_final_url, (struct mailhttp_response * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailhttp_response_append_body, (struct mailhttp_response * a0, const void * a1, size_t a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(struct mailhttp_transport *, mailhttp_transport_new, (void * a0, const struct mailhttp_transport_driver * a1, enum mailhttp_backend a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_VOID(mailhttp_transport_free, (struct mailhttp_transport * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailhttp_perform, (struct mailhttp_transport * a0, struct mailhttp_request * a1, struct mailhttp_response ** a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailhttp_backend_is_available, (enum mailhttp_backend a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailhttp_set_backend, (enum mailhttp_backend a0), (a0), 0)
LIBETPAN2_WRAP_RET(enum mailhttp_backend, mailhttp_get_backend, (), (), 0)
LIBETPAN2_WRAP_RET(int, mailhttp_transport_new_default, (struct mailhttp_transport ** a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailhttp_transport_new_curl, (struct mailhttp_transport ** a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailhttp_transport_new_nsurlsession, (struct mailhttp_transport ** a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailjson_parse, (const char * a0, size_t a1, mailjson_value ** a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailjson_serialize, (mailjson_value * a0, int a1, char ** a2, size_t * a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_VOID(mailjson_free, (mailjson_value * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailjson_deep_copy, (mailjson_value * a0, mailjson_value ** a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailjson_new_object, (mailjson_value ** a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailjson_new_array, (mailjson_value ** a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailjson_new_string, (const char * a0, mailjson_value ** a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailjson_new_integer, (int64_t a0, mailjson_value ** a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailjson_new_boolean, (int a0, mailjson_value ** a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailjson_new_null, (mailjson_value ** a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailjson_is_object, (mailjson_value * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailjson_is_array, (mailjson_value * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailjson_is_string, (mailjson_value * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailjson_is_integer, (mailjson_value * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailjson_is_boolean, (mailjson_value * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailjson_is_null, (mailjson_value * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailjson_object_set_new, (mailjson_value * a0, const char * a1, mailjson_value * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailjson_object_get, (mailjson_value * a0, const char * a1, mailjson_value ** a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailjson_object_get_string_dup, (mailjson_value * a0, const char * a1, char ** a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailjson_object_get_integer, (mailjson_value * a0, const char * a1, int64_t * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailjson_object_get_boolean, (mailjson_value * a0, const char * a1, int * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailjson_object_foreach, (mailjson_value * a0, mailjson_object_iter_func a1, void * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailjson_array_append_new, (mailjson_value * a0, mailjson_value * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(size_t, mailjson_array_size, (mailjson_value * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailjson_array_get, (mailjson_value * a0, size_t a1, mailjson_value ** a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailjson_string_dup, (mailjson_value * a0, char ** a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailjson_integer_value, (mailjson_value * a0, int64_t * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailjson_boolean_value, (mailjson_value * a0, int * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(struct mailsem *, mailsem_new, (), (), NULL)
LIBETPAN2_WRAP_VOID(mailsem_free, (struct mailsem * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailsem_up, (struct mailsem * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailsem_down, (struct mailsem * a0), (a0), 0)
LIBETPAN2_WRAP_RET(mailstream_low *, mailstream_low_new, (void * a0, mailstream_low_driver * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_RET(ssize_t, mailstream_low_write, (mailstream_low * a0, const void * a1, size_t a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(ssize_t, mailstream_low_read, (mailstream_low * a0, void * a1, size_t a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailstream_low_close, (mailstream_low * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailstream_low_get_fd, (mailstream_low * a0), (a0), 0)
LIBETPAN2_WRAP_RET(struct mailstream_cancel *, mailstream_low_get_cancel, (mailstream_low * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailstream_low_free, (mailstream_low * a0), (a0))
LIBETPAN2_WRAP_VOID(mailstream_low_cancel, (mailstream_low * a0), (a0))
LIBETPAN2_WRAP_VOID(mailstream_low_log_error, (mailstream_low * a0, const void * a1, size_t a2), (a0, a1, a2))
LIBETPAN2_WRAP_VOID(mailstream_low_set_privacy, (mailstream_low * a0, int a1), (a0, a1))
LIBETPAN2_WRAP_RET(int, mailstream_low_set_identifier, (mailstream_low * a0, char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(const char *, mailstream_low_get_identifier, (mailstream_low * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailstream_low_set_timeout, (mailstream_low * a0, time_t a1), (a0, a1))
LIBETPAN2_WRAP_RET(time_t, mailstream_low_get_timeout, (mailstream_low * a0), (a0), 0)
LIBETPAN2_WRAP_VOID(mailstream_low_set_logger, (mailstream_low * a0, void (*a1) (mailstream_low *, int, const char *, size_t, void *), void * a2), (a0, a1, a2))
LIBETPAN2_WRAP_RET(carray *, mailstream_low_get_certificate_chain, (mailstream_low * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(int, mailstream_low_wait_idle, (mailstream_low * a0, struct mailstream_cancel * a1, int a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailstream_low_setup_idle, (mailstream_low * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailstream_low_unsetup_idle, (mailstream_low * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailstream_low_interrupt_idle, (mailstream_low * a0), (a0), 0)
LIBETPAN2_WRAP_VOID(mmap_string_set_tmpdir, (const char * a0), (a0))
LIBETPAN2_WRAP_RET(MMAPString *, mmap_string_new, (const char * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(MMAPString *, mmap_string_new_len, (const char * a0, size_t a1), (a0, a1), NULL)
LIBETPAN2_WRAP_RET(MMAPString *, mmap_string_sized_new, (size_t a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mmap_string_free, (MMAPString * a0), (a0))
LIBETPAN2_WRAP_RET(MMAPString *, mmap_string_assign, (MMAPString * a0, const char * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_RET(MMAPString *, mmap_string_truncate, (MMAPString * a0, size_t a1), (a0, a1), NULL)
LIBETPAN2_WRAP_RET(MMAPString *, mmap_string_set_size, (MMAPString * a0, size_t a1), (a0, a1), NULL)
LIBETPAN2_WRAP_RET(MMAPString *, mmap_string_insert_len, (MMAPString * a0, size_t a1, const char * a2, size_t a3), (a0, a1, a2, a3), NULL)
LIBETPAN2_WRAP_RET(MMAPString *, mmap_string_append, (MMAPString * a0, const char * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_RET(MMAPString *, mmap_string_append_len, (MMAPString * a0, const char * a1, size_t a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_RET(MMAPString *, mmap_string_append_c, (MMAPString * a0, char a1), (a0, a1), NULL)
LIBETPAN2_WRAP_RET(MMAPString *, mmap_string_prepend, (MMAPString * a0, const char * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_RET(MMAPString *, mmap_string_prepend_c, (MMAPString * a0, char a1), (a0, a1), NULL)
LIBETPAN2_WRAP_RET(MMAPString *, mmap_string_prepend_len, (MMAPString * a0, const char * a1, size_t a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_RET(MMAPString *, mmap_string_insert, (MMAPString * a0, size_t a1, const char * a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_RET(MMAPString *, mmap_string_insert_c, (MMAPString * a0, size_t a1, char a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_RET(MMAPString *, mmap_string_erase, (MMAPString * a0, size_t a1, size_t a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_VOID(mmap_string_set_ceil, (size_t a0), (a0))
LIBETPAN2_WRAP_RET(int, mmap_string_ref, (MMAPString * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mmap_string_unref, (char * a0), (a0), 0)
LIBETPAN2_WRAP_RET(char *, mailstream_read_line, (mailstream * a0, MMAPString * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_RET(char *, mailstream_read_line_append, (mailstream * a0, MMAPString * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_RET(char *, mailstream_read_line_remove_eol, (mailstream * a0, MMAPString * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_RET(char *, mailstream_read_multiline, (mailstream * a0, size_t a1, MMAPString * a2, MMAPString * a3, size_t a4, progress_function (*a5), mailprogress_function (*a6), void * a7), (a0, a1, a2, a3, a4, a5, a6, a7), NULL)
LIBETPAN2_WRAP_RET(int, mailstream_is_end_multiline, (const char * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailstream_send_data_crlf, (mailstream * a0, const char * a1, size_t a2, size_t a3, progress_function (*a4)), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailstream_send_data_crlf_with_context, (mailstream * a0, const char * a1, size_t a2, mailprogress_function (*a3), void * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailstream_send_data, (mailstream * a0, const char * a1, size_t a2, size_t a3, progress_function (*a4)), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailstream_send_data_with_context, (mailstream * a0, const char * a1, size_t a2, mailprogress_function (*a3), void * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(size_t, mailstream_get_data_crlf_size, (const char * a0, size_t a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(mailstream_low *, mailstream_low_socket_open, (int a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailstream_socket_set_use_read, (mailstream * a0, int a1), (a0, a1))
LIBETPAN2_WRAP_RET(mailstream *, mailstream_socket_open, (int a0), (a0), NULL)
LIBETPAN2_WRAP_RET(mailstream *, mailstream_socket_open_timeout, (int a0, time_t a1), (a0, a1), NULL)
LIBETPAN2_WRAP_RET(mailstream *, mailstream_socket_connect_timeout, (const char * a0, uint16_t a1, time_t a2, enum mailstream_socket_connect_error * a3), (a0, a1, a2, a3), NULL)
LIBETPAN2_WRAP_RET(int, mailstream_ssl_set_backend, (enum mailstream_ssl_backend a0), (a0), 0)
LIBETPAN2_WRAP_RET(enum mailstream_ssl_backend, mailstream_ssl_get_backend, (), (), 0)
LIBETPAN2_WRAP_RET(int, mailstream_ssl_backend_is_available, (enum mailstream_ssl_backend a0), (a0), 0)
LIBETPAN2_WRAP_RET(mailstream_low *, mailstream_low_ssl_open, (int a0), (a0), NULL)
LIBETPAN2_WRAP_RET(mailstream_low *, mailstream_low_ssl_open_timeout, (int a0, time_t a1), (a0, a1), NULL)
LIBETPAN2_WRAP_RET(mailstream_low *, mailstream_low_tls_open, (int a0), (a0), NULL)
LIBETPAN2_WRAP_RET(mailstream_low *, mailstream_low_tls_open_timeout, (int a0, time_t a1), (a0, a1), NULL)
LIBETPAN2_WRAP_RET(mailstream *, mailstream_ssl_open, (int a0), (a0), NULL)
LIBETPAN2_WRAP_RET(mailstream *, mailstream_ssl_open_timeout, (int a0, time_t a1), (a0, a1), NULL)
LIBETPAN2_WRAP_RET(mailstream *, mailstream_ssl_open_with_callback, (int a0, void (*a1) (struct mailstream_ssl_context *, void *), void * a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_RET(mailstream *, mailstream_ssl_open_with_callback_timeout, (int a0, time_t a1, void (*a2) (struct mailstream_ssl_context *, void *), void * a3), (a0, a1, a2, a3), NULL)
LIBETPAN2_WRAP_RET(mailstream *, mailstream_ssl_open_with_server_name_callback_timeout, (int a0, time_t a1, const char * a2, void (*a3) (struct mailstream_ssl_context *, void *), void * a4), (a0, a1, a2, a3, a4), NULL)
LIBETPAN2_WRAP_RET(mailstream *, mailstream_ssl_connect_timeout, (const char * a0, uint16_t a1, time_t a2, void (*a3) (struct mailstream_ssl_context *, void *), void * a4, enum mailstream_ssl_connect_error * a5), (a0, a1, a2, a3, a4, a5), NULL)
LIBETPAN2_WRAP_VOID(mailstream_gnutls_init_not_required, (), ())
LIBETPAN2_WRAP_VOID(mailstream_openssl_init_not_required, (), ())
LIBETPAN2_WRAP_VOID(mailstream_ssl_init_not_required, (), ())
LIBETPAN2_WRAP_RET(ssize_t, mailstream_ssl_get_certificate, (mailstream * a0, unsigned char ** a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(mailstream_low *, mailstream_low_ssl_open_with_callback, (int a0, void (*a1) (struct mailstream_ssl_context *, void *), void * a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_RET(mailstream_low *, mailstream_low_ssl_open_with_callback_timeout, (int a0, time_t a1, void (*a2) (struct mailstream_ssl_context *, void *), void * a3), (a0, a1, a2, a3), NULL)
LIBETPAN2_WRAP_RET(mailstream_low *, mailstream_low_tls_open_with_callback, (int a0, void (*a1) (struct mailstream_ssl_context *, void *), void * a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_RET(mailstream_low *, mailstream_low_tls_open_with_callback_timeout, (int a0, time_t a1, void (*a2) (struct mailstream_ssl_context *, void *), void * a3), (a0, a1, a2, a3), NULL)
LIBETPAN2_WRAP_RET(mailstream_low *, mailstream_low_ssl_open_with_server_name_callback_timeout, (int a0, time_t a1, const char * a2, void (*a3) (struct mailstream_ssl_context *, void *), void * a4), (a0, a1, a2, a3, a4), NULL)
LIBETPAN2_WRAP_RET(mailstream_low *, mailstream_low_tls_open_with_server_name_callback_timeout, (int a0, time_t a1, const char * a2, void (*a3) (struct mailstream_ssl_context *, void *), void * a4), (a0, a1, a2, a3, a4), NULL)
LIBETPAN2_WRAP_RET(int, mailstream_ssl_set_client_certicate, (struct mailstream_ssl_context * a0, char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailstream_ssl_set_client_certificate_data, (struct mailstream_ssl_context * a0, unsigned char * a1, size_t a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailstream_ssl_set_client_private_key_data, (struct mailstream_ssl_context * a0, unsigned char * a1, size_t a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailstream_ssl_set_server_certicate, (struct mailstream_ssl_context * a0, char * a1, char * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailstream_ssl_set_server_name, (struct mailstream_ssl_context * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_VOID(mailstream_ssl_set_server_name_callback, (struct mailstream_ssl_context * a0, void * a1), (a0, a1))
LIBETPAN2_WRAP_RET(void *, mailstream_ssl_get_openssl_ssl_ctx, (struct mailstream_ssl_context * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(int, mailstream_ssl_get_fd, (struct mailstream_ssl_context * a0), (a0), 0)
LIBETPAN2_WRAP_RET(mailstream *, mailstream_cfstream_open, (const char * a0, int16_t a1), (a0, a1), NULL)
LIBETPAN2_WRAP_RET(mailstream *, mailstream_cfstream_open_timeout, (const char * a0, int16_t a1, time_t a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_RET(mailstream *, mailstream_cfstream_open_voip, (const char * a0, int16_t a1, int a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_RET(mailstream *, mailstream_cfstream_open_voip_timeout, (const char * a0, int16_t a1, int a2, time_t a3), (a0, a1, a2, a3), NULL)
LIBETPAN2_WRAP_RET(mailstream_low *, mailstream_low_cfstream_open, (const char * a0, int16_t a1), (a0, a1), NULL)
LIBETPAN2_WRAP_RET(mailstream_low *, mailstream_low_cfstream_open_timeout, (const char * a0, int16_t a1, time_t a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_RET(mailstream_low *, mailstream_low_cfstream_open_voip, (const char * a0, int16_t a1, int a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_RET(mailstream_low *, mailstream_low_cfstream_open_voip_timeout, (const char * a0, int16_t a1, int a2, time_t a3), (a0, a1, a2, a3), NULL)
LIBETPAN2_WRAP_VOID(mailstream_cfstream_set_ssl_verification_mask, (mailstream * a0, int a1), (a0, a1))
LIBETPAN2_WRAP_VOID(mailstream_cfstream_set_ssl_peer_name, (mailstream * a0, const char * a1), (a0, a1))
LIBETPAN2_WRAP_VOID(mailstream_cfstream_set_ssl_is_server, (mailstream * a0, int a1), (a0, a1))
LIBETPAN2_WRAP_VOID(mailstream_cfstream_set_ssl_level, (mailstream * a0, int a1), (a0, a1))
LIBETPAN2_WRAP_RET(int, mailstream_cfstream_set_ssl_enabled, (mailstream * a0, int a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailstream_cfstream_is_ssl_enabled, (mailstream * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailstream_cfstream_wait_idle, (mailstream * a0, int a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailstream_low_cfstream_wait_idle, (mailstream_low * a0, int a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(mailstream *, mailstream_new, (mailstream_low * a0, size_t a1), (a0, a1), NULL)
LIBETPAN2_WRAP_RET(ssize_t, mailstream_write, (mailstream * a0, const void * a1, size_t a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(ssize_t, mailstream_read, (mailstream * a0, void * a1, size_t a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailstream_close, (mailstream * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailstream_flush, (mailstream * a0), (a0), 0)
LIBETPAN2_WRAP_RET(ssize_t, mailstream_feed_read_buffer, (mailstream * a0), (a0), 0)
LIBETPAN2_WRAP_VOID(mailstream_log_error, (mailstream * a0, char * a1, size_t a2), (a0, a1, a2))
LIBETPAN2_WRAP_RET(mailstream_low *, mailstream_get_low, (mailstream * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailstream_set_low, (mailstream * a0, mailstream_low * a1), (a0, a1))
LIBETPAN2_WRAP_VOID(mailstream_cancel, (mailstream * a0), (a0))
LIBETPAN2_WRAP_VOID(mailstream_set_privacy, (mailstream * a0, int a1), (a0, a1))
LIBETPAN2_WRAP_VOID(mailstream_set_logger, (mailstream * a0, void (*a1) (mailstream *, int, const char *, size_t, void *), void * a2), (a0, a1, a2))
LIBETPAN2_WRAP_RET(int, mailstream_wait_idle, (mailstream * a0, int a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailstream_setup_idle, (mailstream * a0), (a0), 0)
LIBETPAN2_WRAP_VOID(mailstream_unsetup_idle, (mailstream * a0), (a0))
LIBETPAN2_WRAP_VOID(mailstream_interrupt_idle, (mailstream * a0), (a0))
LIBETPAN2_WRAP_RET(carray *, mailstream_get_certificate_chain, (mailstream * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailstream_certificate_chain_free, (carray * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimf_date_time *, mailimf_date_time_new, (int a0, int a1, int a2, int a3, int a4, int a5, int a6), (a0, a1, a2, a3, a4, a5, a6), NULL)
LIBETPAN2_WRAP_VOID(mailimf_date_time_free, (struct mailimf_date_time * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimf_address *, mailimf_address_new, (int a0, struct mailimf_mailbox * a1, struct mailimf_group * a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_VOID(mailimf_address_free, (struct mailimf_address * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimf_mailbox *, mailimf_mailbox_new, (char * a0, char * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailimf_mailbox_free, (struct mailimf_mailbox * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimf_group *, mailimf_group_new, (char * a0, struct mailimf_mailbox_list * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailimf_group_free, (struct mailimf_group * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimf_mailbox_list *, mailimf_mailbox_list_new, (clist * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailimf_mailbox_list_free, (struct mailimf_mailbox_list * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimf_address_list *, mailimf_address_list_new, (clist * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailimf_address_list_free, (struct mailimf_address_list * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimf_body *, mailimf_body_new, (const char * a0, size_t a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailimf_body_free, (struct mailimf_body * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimf_message *, mailimf_message_new, (struct mailimf_fields * a0, struct mailimf_body * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailimf_message_free, (struct mailimf_message * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimf_fields *, mailimf_fields_new, (clist * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailimf_fields_free, (struct mailimf_fields * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimf_field *, mailimf_field_new, (int a0, struct mailimf_return * a1, struct mailimf_orig_date * a2, struct mailimf_from * a3, struct mailimf_sender * a4, struct mailimf_to * a5, struct mailimf_cc * a6, struct mailimf_bcc * a7, struct mailimf_message_id * a8, struct mailimf_orig_date * a9, struct mailimf_from * a10, struct mailimf_sender * a11, struct mailimf_reply_to * a12, struct mailimf_to * a13, struct mailimf_cc * a14, struct mailimf_bcc * a15, struct mailimf_message_id * a16, struct mailimf_in_reply_to * a17, struct mailimf_references * a18, struct mailimf_subject * a19, struct mailimf_comments * a20, struct mailimf_keywords * a21, struct mailimf_optional_field * a22), (a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15, a16, a17, a18, a19, a20, a21, a22), NULL)
LIBETPAN2_WRAP_VOID(mailimf_field_free, (struct mailimf_field * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimf_orig_date *, mailimf_orig_date_new, (struct mailimf_date_time * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailimf_orig_date_free, (struct mailimf_orig_date * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimf_from *, mailimf_from_new, (struct mailimf_mailbox_list * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailimf_from_free, (struct mailimf_from * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimf_sender *, mailimf_sender_new, (struct mailimf_mailbox * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailimf_sender_free, (struct mailimf_sender * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimf_reply_to *, mailimf_reply_to_new, (struct mailimf_address_list * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailimf_reply_to_free, (struct mailimf_reply_to * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimf_to *, mailimf_to_new, (struct mailimf_address_list * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailimf_to_free, (struct mailimf_to * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimf_cc *, mailimf_cc_new, (struct mailimf_address_list * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailimf_cc_free, (struct mailimf_cc * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimf_bcc *, mailimf_bcc_new, (struct mailimf_address_list * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailimf_bcc_free, (struct mailimf_bcc * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimf_message_id *, mailimf_message_id_new, (char * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailimf_message_id_free, (struct mailimf_message_id * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimf_in_reply_to *, mailimf_in_reply_to_new, (clist * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailimf_in_reply_to_free, (struct mailimf_in_reply_to * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimf_references *, mailimf_references_new, (clist * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailimf_references_free, (struct mailimf_references * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimf_subject *, mailimf_subject_new, (char * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailimf_subject_free, (struct mailimf_subject * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimf_comments *, mailimf_comments_new, (char * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailimf_comments_free, (struct mailimf_comments * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimf_keywords *, mailimf_keywords_new, (clist * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailimf_keywords_free, (struct mailimf_keywords * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimf_return *, mailimf_return_new, (struct mailimf_path * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailimf_return_free, (struct mailimf_return * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimf_path *, mailimf_path_new, (char * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailimf_path_free, (struct mailimf_path * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimf_optional_field *, mailimf_optional_field_new, (char * a0, char * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailimf_optional_field_free, (struct mailimf_optional_field * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimf_atom_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimf_dot_atom_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimf_dot_atom_text_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimf_quoted_string_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimf_word_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimf_phrase_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimf_unstructured_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimf_angle_addr_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimf_display_name_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimf_addr_spec_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimf_local_part_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimf_domain_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimf_domain_literal_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimf_msg_id_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimf_id_left_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimf_id_right_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimf_no_fold_quote_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimf_no_fold_literal_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimf_field_name_free, (char * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailimf_string_write_driver, (int (*a0) (void *, const char *, size_t), void * a1, int * a2, const char * a3, size_t a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailimf_fields_write_driver, (int (*a0) (void *, const char *, size_t), void * a1, int * a2, struct mailimf_fields * a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimf_envelope_fields_write_driver, (int (*a0) (void *, const char *, size_t), void * a1, int * a2, struct mailimf_fields * a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimf_field_write_driver, (int (*a0) (void *, const char *, size_t), void * a1, int * a2, struct mailimf_field * a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimf_quoted_string_write_driver, (int (*a0) (void *, const char *, size_t), void * a1, int * a2, const char * a3, size_t a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailimf_address_list_write_driver, (int (*a0) (void *, const char *, size_t), void * a1, int * a2, struct mailimf_address_list * a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimf_mailbox_list_write_driver, (int (*a0) (void *, const char *, size_t), void * a1, int * a2, struct mailimf_mailbox_list * a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimf_header_string_write_driver, (int (*a0) (void *, const char *, size_t), void * a1, int * a2, const char * a3, size_t a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailimf_string_write_file, (FILE * a0, int * a1, const char * a2, size_t a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimf_fields_write_file, (FILE * a0, int * a1, struct mailimf_fields * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailimf_envelope_fields_write_file, (FILE * a0, int * a1, struct mailimf_fields * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailimf_field_write_file, (FILE * a0, int * a1, struct mailimf_field * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailimf_quoted_string_write_file, (FILE * a0, int * a1, const char * a2, size_t a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimf_address_list_write_file, (FILE * a0, int * a1, struct mailimf_address_list * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailimf_mailbox_list_write_file, (FILE * a0, int * a1, struct mailimf_mailbox_list * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailimf_header_string_write_file, (FILE * a0, int * a1, const char * a2, size_t a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimf_string_write, (FILE * a0, int * a1, const char * a2, size_t a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimf_fields_write, (FILE * a0, int * a1, struct mailimf_fields * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailimf_envelope_fields_write, (FILE * a0, int * a1, struct mailimf_fields * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailimf_field_write, (FILE * a0, int * a1, struct mailimf_field * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailimf_quoted_string_write, (FILE * a0, int * a1, const char * a2, size_t a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimf_address_list_write, (FILE * a0, int * a1, struct mailimf_address_list * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailimf_mailbox_list_write, (FILE * a0, int * a1, struct mailimf_mailbox_list * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailimf_header_string_write, (FILE * a0, int * a1, const char * a2, size_t a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimf_string_write_mem, (MMAPString * a0, int * a1, const char * a2, size_t a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimf_fields_write_mem, (MMAPString * a0, int * a1, struct mailimf_fields * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailimf_envelope_fields_write_mem, (MMAPString * a0, int * a1, struct mailimf_fields * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailimf_field_write_mem, (MMAPString * a0, int * a1, struct mailimf_field * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailimf_quoted_string_write_mem, (MMAPString * a0, int * a1, const char * a2, size_t a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimf_address_list_write_mem, (MMAPString * a0, int * a1, struct mailimf_address_list * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailimf_mailbox_list_write_mem, (MMAPString * a0, int * a1, struct mailimf_mailbox_list * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailimf_header_string_write_mem, (MMAPString * a0, int * a1, const char * a2, size_t a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(struct mailimf_mailbox_list *, mailimf_mailbox_list_new_empty, (), (), NULL)
LIBETPAN2_WRAP_RET(int, mailimf_mailbox_list_add, (struct mailimf_mailbox_list * a0, struct mailimf_mailbox * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailimf_mailbox_list_add_parse, (struct mailimf_mailbox_list * a0, char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailimf_mailbox_list_add_mb, (struct mailimf_mailbox_list * a0, char * a1, char * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(struct mailimf_address_list *, mailimf_address_list_new_empty, (), (), NULL)
LIBETPAN2_WRAP_RET(int, mailimf_address_list_add, (struct mailimf_address_list * a0, struct mailimf_address * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailimf_address_list_add_parse, (struct mailimf_address_list * a0, char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailimf_address_list_add_mb, (struct mailimf_address_list * a0, char * a1, char * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailimf_resent_fields_add_data, (struct mailimf_fields * a0, struct mailimf_date_time * a1, struct mailimf_mailbox_list * a2, struct mailimf_mailbox * a3, struct mailimf_address_list * a4, struct mailimf_address_list * a5, struct mailimf_address_list * a6, char * a7), (a0, a1, a2, a3, a4, a5, a6, a7), 0)
LIBETPAN2_WRAP_RET(struct mailimf_fields *, mailimf_resent_fields_new_with_data_all, (struct mailimf_date_time * a0, struct mailimf_mailbox_list * a1, struct mailimf_mailbox * a2, struct mailimf_address_list * a3, struct mailimf_address_list * a4, struct mailimf_address_list * a5, char * a6), (a0, a1, a2, a3, a4, a5, a6), NULL)
LIBETPAN2_WRAP_RET(struct mailimf_fields *, mailimf_resent_fields_new_with_data, (struct mailimf_mailbox_list * a0, struct mailimf_mailbox * a1, struct mailimf_address_list * a2, struct mailimf_address_list * a3, struct mailimf_address_list * a4), (a0, a1, a2, a3, a4), NULL)
LIBETPAN2_WRAP_RET(struct mailimf_fields *, mailimf_fields_new_empty, (), (), NULL)
LIBETPAN2_WRAP_RET(int, mailimf_fields_add, (struct mailimf_fields * a0, struct mailimf_field * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailimf_fields_add_data, (struct mailimf_fields * a0, struct mailimf_date_time * a1, struct mailimf_mailbox_list * a2, struct mailimf_mailbox * a3, struct mailimf_address_list * a4, struct mailimf_address_list * a5, struct mailimf_address_list * a6, struct mailimf_address_list * a7, char * a8, clist * a9, clist * a10, char * a11), (a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11), 0)
LIBETPAN2_WRAP_RET(struct mailimf_fields *, mailimf_fields_new_with_data_all, (struct mailimf_date_time * a0, struct mailimf_mailbox_list * a1, struct mailimf_mailbox * a2, struct mailimf_address_list * a3, struct mailimf_address_list * a4, struct mailimf_address_list * a5, struct mailimf_address_list * a6, char * a7, clist * a8, clist * a9, char * a10), (a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10), NULL)
LIBETPAN2_WRAP_RET(struct mailimf_fields *, mailimf_fields_new_with_data, (struct mailimf_mailbox_list * a0, struct mailimf_mailbox * a1, struct mailimf_address_list * a2, struct mailimf_address_list * a3, struct mailimf_address_list * a4, struct mailimf_address_list * a5, clist * a6, clist * a7, char * a8), (a0, a1, a2, a3, a4, a5, a6, a7, a8), NULL)
LIBETPAN2_WRAP_RET(char *, mailimf_get_message_id, (), (), NULL)
LIBETPAN2_WRAP_RET(struct mailimf_date_time *, mailimf_get_current_date, (), (), NULL)
LIBETPAN2_WRAP_RET(struct mailimf_date_time *, mailimf_get_date, (time_t a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailimf_single_fields_init, (struct mailimf_single_fields * a0, struct mailimf_fields * a1), (a0, a1))
LIBETPAN2_WRAP_RET(struct mailimf_single_fields *, mailimf_single_fields_new, (struct mailimf_fields * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailimf_single_fields_free, (struct mailimf_single_fields * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimf_field *, mailimf_field_new_custom, (char * a0, char * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_RET(int, mailimf_message_parse, (const char * a0, size_t a1, size_t * a2, struct mailimf_message ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimf_body_parse, (const char * a0, size_t a1, size_t * a2, struct mailimf_body ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimf_fields_parse, (const char * a0, size_t a1, size_t * a2, struct mailimf_fields ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimf_mailbox_list_parse, (const char * a0, size_t a1, size_t * a2, struct mailimf_mailbox_list ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimf_address_list_parse, (const char * a0, size_t a1, size_t * a2, struct mailimf_address_list ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimf_address_parse, (const char * a0, size_t a1, size_t * a2, struct mailimf_address ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimf_mailbox_parse, (const char * a0, size_t a1, size_t * a2, struct mailimf_mailbox ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimf_date_time_parse, (const char * a0, size_t a1, size_t * a2, struct mailimf_date_time ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimf_envelope_fields_parse, (const char * a0, size_t a1, size_t * a2, struct mailimf_fields ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimf_ignore_field_parse, (const char * a0, size_t a1, size_t * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailimf_envelope_and_optional_fields_parse, (const char * a0, size_t a1, size_t * a2, struct mailimf_fields ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimf_optional_fields_parse, (const char * a0, size_t a1, size_t * a2, struct mailimf_fields ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimf_fws_parse, (const char * a0, size_t a1, size_t * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailimf_cfws_parse, (const char * a0, size_t a1, size_t * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailimf_char_parse, (const char * a0, size_t a1, size_t * a2, char a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimf_unstrict_char_parse, (const char * a0, size_t a1, size_t * a2, char a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimf_crlf_parse, (const char * a0, size_t a1, size_t * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailimf_custom_string_parse, (const char * a0, size_t a1, size_t * a2, char ** a3, int (*a4) (char)), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailimf_token_case_insensitive_len_parse, (const char * a0, size_t a1, size_t * a2, char * a3, size_t a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailimf_quoted_string_parse, (const char * a0, size_t a1, size_t * a2, char ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimf_number_parse, (const char * a0, size_t a1, size_t * a2, uint32_t * a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimf_msg_id_parse, (const char * a0, size_t a1, size_t * a2, char ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimf_msg_id_list_parse, (const char * a0, size_t a1, size_t * a2, clist ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimf_word_parse, (const char * a0, size_t a1, size_t * a2, char ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimf_atom_parse, (const char * a0, size_t a1, size_t * a2, char ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimf_fws_atom_parse, (const char * a0, size_t a1, size_t * a2, char ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimf_fws_word_parse, (const char * a0, size_t a1, size_t * a2, char ** a3, int * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailimf_fws_quoted_string_parse, (const char * a0, size_t a1, size_t * a2, char ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimf_references_parse, (const char * a0, size_t a1, size_t * a2, struct mailimf_references ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_VOID(mailmime_attribute_free, (char * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailmime_composite_type *, mailmime_composite_type_new, (int a0, char * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailmime_composite_type_free, (struct mailmime_composite_type * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailmime_content *, mailmime_content_new, (struct mailmime_type * a0, char * a1, clist * a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_VOID(mailmime_content_free, (struct mailmime_content * a0), (a0))
LIBETPAN2_WRAP_VOID(mailmime_description_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailmime_location_free, (char * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailmime_discrete_type *, mailmime_discrete_type_new, (int a0, char * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailmime_discrete_type_free, (struct mailmime_discrete_type * a0), (a0))
LIBETPAN2_WRAP_VOID(mailmime_encoding_free, (struct mailmime_mechanism * a0), (a0))
LIBETPAN2_WRAP_VOID(mailmime_extension_token_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailmime_id_free, (char * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailmime_mechanism *, mailmime_mechanism_new, (int a0, char * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailmime_mechanism_free, (struct mailmime_mechanism * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailmime_parameter *, mailmime_parameter_new, (char * a0, char * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailmime_parameter_free, (struct mailmime_parameter * a0), (a0))
LIBETPAN2_WRAP_VOID(mailmime_subtype_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailmime_token_free, (char * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailmime_type *, mailmime_type_new, (int a0, struct mailmime_discrete_type * a1, struct mailmime_composite_type * a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_VOID(mailmime_type_free, (struct mailmime_type * a0), (a0))
LIBETPAN2_WRAP_VOID(mailmime_value_free, (char * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailmime_language *, mailmime_language_new, (clist * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailmime_language_free, (struct mailmime_language * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailmime_field *, mailmime_field_new, (int a0, struct mailmime_content * a1, struct mailmime_mechanism * a2, char * a3, char * a4, uint32_t a5, struct mailmime_disposition * a6, struct mailmime_language * a7, char * a8), (a0, a1, a2, a3, a4, a5, a6, a7, a8), NULL)
LIBETPAN2_WRAP_VOID(mailmime_field_free, (struct mailmime_field * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailmime_fields *, mailmime_fields_new, (clist * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailmime_fields_free, (struct mailmime_fields * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailmime_multipart_body *, mailmime_multipart_body_new, (clist * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailmime_multipart_body_free, (struct mailmime_multipart_body * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailmime_data *, mailmime_data_new, (int a0, int a1, int a2, const char * a3, size_t a4, char * a5), (a0, a1, a2, a3, a4, a5), NULL)
LIBETPAN2_WRAP_VOID(mailmime_data_free, (struct mailmime_data * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailmime *, mailmime_new, (int a0, const char * a1, size_t a2, struct mailmime_fields * a3, struct mailmime_content * a4, struct mailmime_data * a5, struct mailmime_data * a6, struct mailmime_data * a7, clist * a8, struct mailimf_fields * a9, struct mailmime * a10), (a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10), NULL)
LIBETPAN2_WRAP_VOID(mailmime_free, (struct mailmime * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailmime_encoded_word *, mailmime_encoded_word_new, (char * a0, char * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailmime_encoded_word_free, (struct mailmime_encoded_word * a0), (a0))
LIBETPAN2_WRAP_VOID(mailmime_charset_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailmime_encoded_text_free, (char * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailmime_disposition *, mailmime_disposition_new, (struct mailmime_disposition_type * a0, clist * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailmime_disposition_free, (struct mailmime_disposition * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailmime_disposition_type *, mailmime_disposition_type_new, (int a0, char * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailmime_disposition_type_free, (struct mailmime_disposition_type * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailmime_disposition_parm *, mailmime_disposition_parm_new, (int a0, char * a1, char * a2, char * a3, char * a4, size_t a5, struct mailmime_parameter * a6), (a0, a1, a2, a3, a4, a5, a6), NULL)
LIBETPAN2_WRAP_VOID(mailmime_disposition_parm_free, (struct mailmime_disposition_parm * a0), (a0))
LIBETPAN2_WRAP_VOID(mailmime_filename_parm_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailmime_creation_date_parm_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailmime_modification_date_parm_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailmime_read_date_parm_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailmime_quoted_date_time_free, (char * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailmime_section *, mailmime_section_new, (clist * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailmime_section_free, (struct mailmime_section * a0), (a0))
LIBETPAN2_WRAP_VOID(mailmime_decoded_part_free, (char * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailmime_transfer_encoding_get, (struct mailmime_fields * a0), (a0), 0)
LIBETPAN2_WRAP_RET(struct mailmime_disposition *, mailmime_disposition_new_filename, (int a0, char * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_RET(struct mailmime_fields *, mailmime_fields_new_empty, (), (), NULL)
LIBETPAN2_WRAP_RET(int, mailmime_fields_add, (struct mailmime_fields * a0, struct mailmime_field * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(struct mailmime_fields *, mailmime_fields_new_with_data, (struct mailmime_mechanism * a0, char * a1, char * a2, struct mailmime_disposition * a3, struct mailmime_language * a4), (a0, a1, a2, a3, a4), NULL)
LIBETPAN2_WRAP_RET(struct mailmime_fields *, mailmime_fields_new_with_version, (struct mailmime_mechanism * a0, char * a1, char * a2, struct mailmime_disposition * a3, struct mailmime_language * a4), (a0, a1, a2, a3, a4), NULL)
LIBETPAN2_WRAP_RET(struct mailmime_content *, mailmime_get_content_message, (), (), NULL)
LIBETPAN2_WRAP_RET(struct mailmime_content *, mailmime_get_content_text, (), (), NULL)
LIBETPAN2_WRAP_RET(struct mailmime_data *, mailmime_data_new_data, (int a0, int a1, const char * a2, size_t a3), (a0, a1, a2, a3), NULL)
LIBETPAN2_WRAP_RET(struct mailmime_data *, mailmime_data_new_file, (int a0, int a1, char * a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_RET(struct mailmime *, mailmime_new_message_data, (struct mailmime * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailmime *, mailmime_new_empty, (struct mailmime_content * a0, struct mailmime_fields * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_RET(int, mailmime_new_with_content, (const char * a0, struct mailmime_fields * a1, struct mailmime ** a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailmime_set_preamble_file, (struct mailmime * a0, char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailmime_set_epilogue_file, (struct mailmime * a0, char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailmime_set_preamble_text, (struct mailmime * a0, char * a1, size_t a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailmime_set_epilogue_text, (struct mailmime * a0, char * a1, size_t a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailmime_set_body_file, (struct mailmime * a0, char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailmime_set_body_text, (struct mailmime * a0, char * a1, size_t a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailmime_add_part, (struct mailmime * a0, struct mailmime * a1), (a0, a1), 0)
LIBETPAN2_WRAP_VOID(mailmime_remove_part, (struct mailmime * a0), (a0))
LIBETPAN2_WRAP_VOID(mailmime_set_imf_fields, (struct mailmime * a0, struct mailimf_fields * a1), (a0, a1))
LIBETPAN2_WRAP_RET(struct mailmime_disposition *, mailmime_disposition_new_with_data, (int a0, char * a1, char * a2, char * a3, char * a4, size_t a5), (a0, a1, a2, a3, a4, a5), NULL)
LIBETPAN2_WRAP_VOID(mailmime_single_fields_init, (struct mailmime_single_fields * a0, struct mailmime_fields * a1, struct mailmime_content * a2), (a0, a1, a2))
LIBETPAN2_WRAP_RET(struct mailmime_single_fields *, mailmime_single_fields_new, (struct mailmime_fields * a0, struct mailmime_content * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailmime_single_fields_free, (struct mailmime_single_fields * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailmime_smart_add_part, (struct mailmime * a0, struct mailmime * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailmime_smart_remove_part, (struct mailmime * a0), (a0), 0)
LIBETPAN2_WRAP_RET(struct mailmime_content *, mailmime_content_new_with_str, (const char * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailmime_fields *, mailmime_fields_new_encoding, (int a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailmime *, mailmime_multiple_new, (const char * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailmime_fields *, mailmime_fields_new_filename, (int a0, char * a1, int a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_RET(struct mailmime_parameter *, mailmime_param_new_with_data, (char * a0, char * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_RET(char *, mailmime_generate_boundary, (), (), NULL)
LIBETPAN2_WRAP_RET(char *, mailmime_content_charset_get, (struct mailmime_content * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(char *, mailmime_content_param_get, (struct mailmime_content * a0, char * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_RET(int, mailmime_parse, (const char * a0, size_t a1, size_t * a2, struct mailmime ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailmime_get_section, (struct mailmime * a0, struct mailmime_section * a1, struct mailmime ** a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(char *, mailmime_extract_boundary, (struct mailmime_content * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(int, mailmime_base64_body_parse, (const char * a0, size_t a1, size_t * a2, char ** a3, size_t * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailmime_quoted_printable_body_parse, (const char * a0, size_t a1, size_t * a2, char ** a3, size_t * a4, int a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN2_WRAP_RET(int, mailmime_binary_body_parse, (const char * a0, size_t a1, size_t * a2, char ** a3, size_t * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailmime_part_parse, (const char * a0, size_t a1, size_t * a2, int a3, char ** a4, size_t * a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN2_WRAP_RET(int, mailmime_part_parse_partial, (const char * a0, size_t a1, size_t * a2, int a3, char ** a4, size_t * a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN2_WRAP_RET(int, mailmime_get_section_id, (struct mailmime * a0, struct mailmime_section ** a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailmime_encoded_phrase_parse, (const char * a0, const char * a1, size_t a2, size_t * a3, const char * a4, char ** a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN2_WRAP_RET(int, mailmime_encoded_word_parse, (const char * a0, size_t a1, size_t * a2, struct mailmime_encoded_word ** a3, int * a4, int * a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN2_WRAP_RET(int, mailmime_disposition_parse, (const char * a0, size_t a1, size_t * a2, struct mailmime_disposition ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailmime_disposition_type_parse, (const char * a0, size_t a1, size_t * a2, struct mailmime_disposition_type ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailmime_disposition_guess_type, (const char * a0, size_t a1, size_t a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailmime_fields_write_file, (FILE * a0, int * a1, struct mailmime_fields * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailmime_content_write_file, (FILE * a0, int * a1, struct mailmime_content * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailmime_content_type_write_file, (FILE * a0, int * a1, struct mailmime_content * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailmime_write_file, (FILE * a0, int * a1, struct mailmime * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailmime_quoted_printable_write_file, (FILE * a0, int * a1, int a2, const char * a3, size_t a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailmime_base64_write_file, (FILE * a0, int * a1, const char * a2, size_t a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailmime_data_write_file, (FILE * a0, int * a1, struct mailmime_data * a2, int a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailmime_fields_write, (FILE * a0, int * a1, struct mailmime_fields * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailmime_content_write, (FILE * a0, int * a1, struct mailmime_content * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailmime_content_type_write, (FILE * a0, int * a1, struct mailmime_content * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailmime_write, (FILE * a0, int * a1, struct mailmime * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailmime_quoted_printable_write, (FILE * a0, int * a1, int a2, const char * a3, size_t a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailmime_base64_write, (FILE * a0, int * a1, const char * a2, size_t a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailmime_data_write, (FILE * a0, int * a1, struct mailmime_data * a2, int a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailmime_fields_write_mem, (MMAPString * a0, int * a1, struct mailmime_fields * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailmime_content_write_mem, (MMAPString * a0, int * a1, struct mailmime_content * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailmime_content_type_write_mem, (MMAPString * a0, int * a1, struct mailmime_content * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailmime_write_mem, (MMAPString * a0, int * a1, struct mailmime * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailmime_quoted_printable_write_mem, (MMAPString * a0, int * a1, int a2, const char * a3, size_t a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailmime_base64_write_mem, (MMAPString * a0, int * a1, const char * a2, size_t a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailmime_data_write_mem, (MMAPString * a0, int * a1, struct mailmime_data * a2, int a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailmime_fields_write_driver, (int (*a0) (void *, const char *, size_t), void * a1, int * a2, struct mailmime_fields * a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailmime_content_write_driver, (int (*a0) (void *, const char *, size_t), void * a1, int * a2, struct mailmime_content * a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailmime_content_type_write_driver, (int (*a0) (void *, const char *, size_t), void * a1, int * a2, struct mailmime_content * a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailmime_write_driver, (int (*a0) (void *, const char *, size_t), void * a1, int * a2, struct mailmime * a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailmime_quoted_printable_write_driver, (int (*a0) (void *, const char *, size_t), void * a1, int * a2, int a3, const char * a4, size_t a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN2_WRAP_RET(int, mailmime_base64_write_driver, (int (*a0) (void *, const char *, size_t), void * a1, int * a2, const char * a3, size_t a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailmime_data_write_driver, (int (*a0) (void *, const char *, size_t), void * a1, int * a2, struct mailmime_data * a3, int a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailmime_content_parse, (const char * a0, size_t a1, size_t * a2, struct mailmime_content ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailmime_description_parse, (const char * a0, size_t a1, size_t * a2, char ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailmime_location_parse, (const char * a0, size_t a1, size_t * a2, char ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailmime_encoding_parse, (const char * a0, size_t a1, size_t * a2, struct mailmime_mechanism ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailmime_field_parse, (struct mailimf_optional_field * a0, struct mailmime_field ** a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailmime_id_parse, (const char * a0, size_t a1, size_t * a2, char ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailmime_fields_parse, (struct mailimf_fields * a0, struct mailmime_fields ** a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailmime_version_parse, (const char * a0, size_t a1, size_t * a2, uint32_t * a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailmime_extension_token_parse, (const char * a0, size_t a1, size_t * a2, char ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailmime_parameter_parse, (const char * a0, size_t a1, size_t * a2, struct mailmime_parameter ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailmime_value_parse, (const char * a0, size_t a1, size_t * a2, char ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailmime_language_parse, (const char * a0, size_t a1, size_t * a2, struct mailmime_language ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(struct mailmessage_list *, mailmessage_list_new, (carray * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailmessage_list_free, (struct mailmessage_list * a0), (a0))
LIBETPAN2_WRAP_RET(struct mail_list *, mail_list_new, (clist * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mail_list_free, (struct mail_list * a0), (a0))
LIBETPAN2_WRAP_RET(struct mail_flags *, mail_flags_new, (uint32_t a0, clist * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mail_flags_free, (struct mail_flags * a0), (a0))
LIBETPAN2_WRAP_RET(struct mail_flags *, mail_flags_new_empty, (), (), NULL)
LIBETPAN2_WRAP_RET(int32_t, mailimf_date_time_comp, (struct mailimf_date_time * a0, struct mailimf_date_time * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(struct mailmessage_tree *, mailmessage_tree_new, (char * a0, time_t a1, mailmessage * a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_VOID(mailmessage_tree_free, (struct mailmessage_tree * a0), (a0))
LIBETPAN2_WRAP_VOID(mailmessage_tree_free_recursive, (struct mailmessage_tree * a0), (a0))
LIBETPAN2_WRAP_RET(const char *, maildriver_strerror, (int a0), (a0), NULL)
LIBETPAN2_WRAP_RET(void *, libetpan_malloc, (size_t a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(libetpan_free, (void * a0), (a0))
LIBETPAN2_WRAP_RET(mailmessage *, mailmessage_new, (), (), NULL)
LIBETPAN2_WRAP_VOID(mailmessage_free, (mailmessage * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailmessage_init, (mailmessage * a0, mailsession * a1, mailmessage_driver * a2, uint32_t a3, size_t a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailmessage_flush, (mailmessage * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailmessage_check, (mailmessage * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailmessage_fetch_result_free, (mailmessage * a0, char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailmessage_fetch, (mailmessage * a0, char ** a1, size_t * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailmessage_fetch_header, (mailmessage * a0, char ** a1, size_t * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailmessage_fetch_body, (mailmessage * a0, char ** a1, size_t * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailmessage_fetch_size, (mailmessage * a0, size_t * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailmessage_get_bodystructure, (mailmessage * a0, struct mailmime ** a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailmessage_fetch_section, (mailmessage * a0, struct mailmime * a1, char ** a2, size_t * a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailmessage_fetch_section_header, (mailmessage * a0, struct mailmime * a1, char ** a2, size_t * a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailmessage_fetch_section_mime, (mailmessage * a0, struct mailmime * a1, char ** a2, size_t * a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailmessage_fetch_section_body, (mailmessage * a0, struct mailmime * a1, char ** a2, size_t * a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailmessage_fetch_envelope, (mailmessage * a0, struct mailimf_fields ** a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailmessage_get_flags, (mailmessage * a0, struct mail_flags ** a1), (a0, a1), 0)
LIBETPAN2_WRAP_VOID(mailmessage_resolve_single_fields, (mailmessage * a0), (a0))
LIBETPAN2_WRAP_RET(mailmessage *, data_message_init, (char * a0, size_t a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(data_message_detach_mime, (mailmessage * a0), (a0))
LIBETPAN2_WRAP_RET(int, db_mailstorage_init, (struct mailstorage * a0, char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, feed_mailstorage_init, (struct mailstorage * a0, const char * a1, int a2, const char * a3, const char * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, hotmail_mailstorage_init, (struct mailstorage * a0, char * a1, char * a2, int a3, char * a4, char * a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN2_WRAP_RET(int, imap_mailstorage_init, (struct mailstorage * a0, const char * a1, uint16_t a2, const char * a3, int a4, int a5, const char * a6, const char * a7, int a8, const char * a9), (a0, a1, a2, a3, a4, a5, a6, a7, a8, a9), 0)
LIBETPAN2_WRAP_RET(int, imap_mailstorage_init_sasl, (struct mailstorage * a0, const char * a1, uint16_t a2, const char * a3, int a4, const char * a5, const char * a6, const char * a7, const char * a8, const char * a9, const char * a10, const char * a11, const char * a12, int a13, const char * a14), (a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14), 0)
LIBETPAN2_WRAP_RET(int, imap_mailstorage_init_sasl_with_local_address, (struct mailstorage * a0, const char * a1, uint16_t a2, const char * a3, uint16_t a4, const char * a5, int a6, const char * a7, const char * a8, const char * a9, const char * a10, const char * a11, const char * a12, const char * a13, const char * a14, int a15, const char * a16), (a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15, a16), 0)
LIBETPAN2_WRAP_RET(int, maildir_mailstorage_init, (struct mailstorage * a0, const char * a1, int a2, const char * a3, const char * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mbox_mailstorage_init, (struct mailstorage * a0, const char * a1, int a2, const char * a3, const char * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mh_mailstorage_init, (struct mailstorage * a0, const char * a1, int a2, const char * a3, const char * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, nntp_mailstorage_init, (struct mailstorage * a0, const char * a1, uint16_t a2, const char * a3, int a4, int a5, const char * a6, const char * a7, int a8, const char * a9, const char * a10), (a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10), 0)
LIBETPAN2_WRAP_RET(int, nntp_mailstorage_init_with_local_address, (struct mailstorage * a0, const char * a1, uint16_t a2, const char * a3, uint16_t a4, const char * a5, int a6, int a7, const char * a8, const char * a9, int a10, const char * a11, const char * a12), (a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12), 0)
LIBETPAN2_WRAP_RET(int, pop3_mailstorage_init, (struct mailstorage * a0, const char * a1, uint16_t a2, const char * a3, int a4, int a5, const char * a6, const char * a7, int a8, const char * a9, const char * a10), (a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10), 0)
LIBETPAN2_WRAP_RET(int, pop3_mailstorage_init_sasl, (struct mailstorage * a0, const char * a1, uint16_t a2, const char * a3, int a4, const char * a5, const char * a6, const char * a7, const char * a8, const char * a9, const char * a10, const char * a11, const char * a12, int a13, const char * a14, const char * a15), (a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15), 0)
LIBETPAN2_WRAP_RET(int, pop3_mailstorage_init_sasl_with_local_address, (struct mailstorage * a0, const char * a1, uint16_t a2, const char * a3, uint16_t a4, const char * a5, int a6, const char * a7, const char * a8, const char * a9, const char * a10, const char * a11, const char * a12, const char * a13, const char * a14, int a15, const char * a16, const char * a17), (a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15, a16, a17), 0)
LIBETPAN2_WRAP_RET(int, mailfolder_noop, (struct mailfolder * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailfolder_check, (struct mailfolder * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailfolder_expunge, (struct mailfolder * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailfolder_status, (struct mailfolder * a0, uint32_t * a1, uint32_t * a2, uint32_t * a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailfolder_append_message, (struct mailfolder * a0, char * a1, size_t a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailfolder_append_message_flags, (struct mailfolder * a0, char * a1, size_t a2, struct mail_flags * a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailfolder_get_messages_list, (struct mailfolder * a0, struct mailmessage_list ** a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailfolder_get_envelopes_list, (struct mailfolder * a0, struct mailmessage_list * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailfolder_get_message, (struct mailfolder * a0, uint32_t a1, mailmessage ** a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailfolder_get_message_by_uid, (struct mailfolder * a0, const char * a1, mailmessage ** a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(struct mailstorage *, mailstorage_new, (const char * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailstorage_free, (struct mailstorage * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailstorage_connect, (struct mailstorage * a0), (a0), 0)
LIBETPAN2_WRAP_VOID(mailstorage_disconnect, (struct mailstorage * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailstorage_noop, (struct mailstorage * a0), (a0), 0)
LIBETPAN2_WRAP_RET(struct mailfolder *, mailfolder_new, (struct mailstorage * a0, const char * a1, const char * a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_VOID(mailfolder_free, (struct mailfolder * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailfolder_add_child, (struct mailfolder * a0, struct mailfolder * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailfolder_detach_parent, (struct mailfolder * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailfolder_connect, (struct mailfolder * a0), (a0), 0)
LIBETPAN2_WRAP_VOID(mailfolder_disconnect, (struct mailfolder * a0), (a0))
LIBETPAN2_WRAP_RET(int, mail_build_thread, (int a0, char * a1, struct mailmessage_list * a2, struct mailmessage_tree ** a3, int (*a4) (struct mailmessage_tree **, struct mailmessage_tree **)), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mail_thread_sort, (struct mailmessage_tree * a0, int (*a1) (struct mailmessage_tree **, struct mailmessage_tree **), int a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailthread_tree_timecomp, (struct mailmessage_tree ** a0, struct mailmessage_tree ** a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(struct mailengine *, libetpan_engine_new, (struct mailprivacy * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(libetpan_engine_free, (struct mailengine * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailprivacy *, libetpan_engine_get_privacy, (struct mailengine * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(int, libetpan_message_ref, (struct mailengine * a0, mailmessage * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, libetpan_message_unref, (struct mailengine * a0, mailmessage * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, libetpan_message_mime_ref, (struct mailengine * a0, mailmessage * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, libetpan_message_mime_unref, (struct mailengine * a0, mailmessage * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, libetpan_folder_get_msg_list, (struct mailengine * a0, struct mailfolder * a1, struct mailmessage_list ** a2, struct mailmessage_list ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, libetpan_folder_fetch_env_list, (struct mailengine * a0, struct mailfolder * a1, struct mailmessage_list * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_VOID(libetpan_folder_free_msg_list, (struct mailengine * a0, struct mailfolder * a1, struct mailmessage_list * a2), (a0, a1, a2))
LIBETPAN2_WRAP_RET(int, libetpan_storage_add, (struct mailengine * a0, struct mailstorage * a1), (a0, a1), 0)
LIBETPAN2_WRAP_VOID(libetpan_storage_remove, (struct mailengine * a0, struct mailstorage * a1), (a0, a1))
LIBETPAN2_WRAP_RET(int, libetpan_storage_connect, (struct mailengine * a0, struct mailstorage * a1), (a0, a1), 0)
LIBETPAN2_WRAP_VOID(libetpan_storage_disconnect, (struct mailengine * a0, struct mailstorage * a1), (a0, a1))
LIBETPAN2_WRAP_RET(int, libetpan_storage_used, (struct mailengine * a0, struct mailstorage * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, libetpan_folder_connect, (struct mailengine * a0, struct mailfolder * a1), (a0, a1), 0)
LIBETPAN2_WRAP_VOID(libetpan_folder_disconnect, (struct mailengine * a0, struct mailfolder * a1), (a0, a1))
LIBETPAN2_WRAP_RET(struct mailfolder *, libetpan_message_get_folder, (struct mailengine * a0, mailmessage * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_RET(struct mailstorage *, libetpan_message_get_storage, (struct mailengine * a0, mailmessage * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_RET(int, libetpan_message_register, (struct mailengine * a0, struct mailfolder * a1, mailmessage * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_VOID(libetpan_engine_debug, (struct mailengine * a0, FILE * a1), (a0, a1))
LIBETPAN2_WRAP_VOID(mailprivacy_mime_clear, (struct mailmime * a0), (a0))
LIBETPAN2_WRAP_RET(FILE *, mailprivacy_get_tmp_file, (struct mailprivacy * a0, char * a1, size_t a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_RET(int, mailprivacy_get_tmp_filename, (struct mailprivacy * a0, char * a1, size_t a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(struct mailmime *, mailprivacy_new_file_part, (struct mailprivacy * a0, char * a1, char * a2, int a3), (a0, a1, a2, a3), NULL)
LIBETPAN2_WRAP_RET(int, mailmime_substitute, (struct mailmime * a0, struct mailmime * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailprivacy_fetch_mime_body_to_file, (struct mailprivacy * a0, char * a1, size_t a2, mailmessage * a3, struct mailmime * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailprivacy_get_part_from_file, (struct mailprivacy * a0, int a1, int a2, char * a3, struct mailmime ** a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mail_quote_filename, (char * a0, size_t a1, char * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_VOID(mailprivacy_prepare_mime, (struct mailmime * a0), (a0))
LIBETPAN2_WRAP_RET(char *, mailprivacy_dup_imf_file, (struct mailprivacy * a0, char * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_RET(struct mailmime_fields *, mailprivacy_mime_fields_dup, (struct mailprivacy * a0, struct mailmime_fields * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_RET(struct mailmime_parameter *, mailmime_parameter_dup, (struct mailmime_parameter * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailmime_composite_type *, mailmime_composite_type_dup, (struct mailmime_composite_type * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailmime_discrete_type *, mailmime_discrete_type_dup, (struct mailmime_discrete_type * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailmime_type *, mailmime_type_dup, (struct mailmime_type * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailmime_content *, mailmime_content_dup, (struct mailmime_content * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(int, mailprivacy_fetch_decoded_to_file, (struct mailprivacy * a0, char * a1, size_t a2, mailmessage * a3, struct mailmime * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailprivacy_get_mime, (struct mailprivacy * a0, int a1, int a2, char * a3, size_t a4, struct mailmime ** a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN2_WRAP_RET(struct mailprivacy *, mailprivacy_new, (char * a0, int a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailprivacy_free, (struct mailprivacy * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailprivacy_msg_get_bodystructure, (struct mailprivacy * a0, mailmessage * a1, struct mailmime ** a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_VOID(mailprivacy_msg_flush, (struct mailprivacy * a0, mailmessage * a1), (a0, a1))
LIBETPAN2_WRAP_RET(int, mailprivacy_msg_fetch_section, (struct mailprivacy * a0, mailmessage * a1, struct mailmime * a2, char ** a3, size_t * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailprivacy_msg_fetch_section_header, (struct mailprivacy * a0, mailmessage * a1, struct mailmime * a2, char ** a3, size_t * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailprivacy_msg_fetch_section_mime, (struct mailprivacy * a0, mailmessage * a1, struct mailmime * a2, char ** a3, size_t * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailprivacy_msg_fetch_section_body, (struct mailprivacy * a0, mailmessage * a1, struct mailmime * a2, char ** a3, size_t * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_VOID(mailprivacy_msg_fetch_result_free, (struct mailprivacy * a0, mailmessage * a1, char * a2), (a0, a1, a2))
LIBETPAN2_WRAP_RET(int, mailprivacy_msg_fetch, (struct mailprivacy * a0, mailmessage * a1, char ** a2, size_t * a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailprivacy_msg_fetch_header, (struct mailprivacy * a0, mailmessage * a1, char ** a2, size_t * a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailprivacy_register, (struct mailprivacy * a0, struct mailprivacy_protocol * a1), (a0, a1), 0)
LIBETPAN2_WRAP_VOID(mailprivacy_unregister, (struct mailprivacy * a0, struct mailprivacy_protocol * a1), (a0, a1))
LIBETPAN2_WRAP_RET(char *, mailprivacy_get_encryption_name, (struct mailprivacy * a0, char * a1, char * a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_RET(int, mailprivacy_encrypt, (struct mailprivacy * a0, char * a1, char * a2, struct mailmime * a3, struct mailmime ** a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailprivacy_encrypt_msg, (struct mailprivacy * a0, char * a1, char * a2, mailmessage * a3, struct mailmime * a4, struct mailmime ** a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN2_WRAP_VOID(mailprivacy_debug, (struct mailprivacy * a0, FILE * a1), (a0, a1))
LIBETPAN2_WRAP_RET(carray *, mailprivacy_get_protocols, (struct mailprivacy * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(int, mailprivacy_is_encrypted, (struct mailprivacy * a0, mailmessage * a1, struct mailmime * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_VOID(mailprivacy_recursive_unregister_mime, (struct mailprivacy * a0, struct mailmime * a1), (a0, a1))
LIBETPAN2_WRAP_RET(int, mailprivacy_gnupg_init, (struct mailprivacy * a0), (a0), 0)
LIBETPAN2_WRAP_VOID(mailprivacy_gnupg_done, (struct mailprivacy * a0), (a0))
LIBETPAN2_WRAP_RET(clist *, mailprivacy_gnupg_encryption_id_list, (struct mailprivacy * a0, mailmessage * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailprivacy_gnupg_encryption_id_list_clear, (struct mailprivacy * a0, mailmessage * a1), (a0, a1))
LIBETPAN2_WRAP_RET(int, mailprivacy_gnupg_set_encryption_id, (struct mailprivacy * a0, char * a1, char * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailprivacy_smime_init, (struct mailprivacy * a0), (a0), 0)
LIBETPAN2_WRAP_VOID(mailprivacy_smime_done, (struct mailprivacy * a0), (a0))
LIBETPAN2_WRAP_VOID(mailprivacy_smime_set_cert_dir, (struct mailprivacy * a0, char * a1), (a0, a1))
LIBETPAN2_WRAP_VOID(mailprivacy_smime_set_CA_dir, (struct mailprivacy * a0, char * a1), (a0, a1))
LIBETPAN2_WRAP_VOID(mailprivacy_smime_set_CA_check, (struct mailprivacy * a0, int a1), (a0, a1))
LIBETPAN2_WRAP_VOID(mailprivacy_smime_set_store_cert, (struct mailprivacy * a0, int a1), (a0, a1))
LIBETPAN2_WRAP_VOID(mailprivacy_smime_set_private_keys_dir, (struct mailprivacy * a0, char * a1), (a0, a1))
LIBETPAN2_WRAP_RET(clist *, mailprivacy_smime_encryption_id_list, (struct mailprivacy * a0, mailmessage * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailprivacy_smime_encryption_id_list_clear, (struct mailprivacy * a0, mailmessage * a1), (a0, a1))
LIBETPAN2_WRAP_RET(int, mailprivacy_smime_set_encryption_id, (struct mailprivacy * a0, char * a1, char * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_VOID(mailactivesync_options_free, (struct mailactivesync_options * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailactivesync_options_supports_command, (struct mailactivesync_options * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_options_supports_protocol_version, (struct mailactivesync_options * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_options_best_protocol_version, (struct mailactivesync_options * a0, const char *const * a1, const char ** a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(struct mailactivesync_folder *, mailactivesync_folder_new, (char * a0, char * a1, char * a2, int a3), (a0, a1, a2, a3), NULL)
LIBETPAN2_WRAP_VOID(mailactivesync_folder_free, (struct mailactivesync_folder * a0), (a0))
LIBETPAN2_WRAP_VOID(mailactivesync_folder_sync_result_free, (struct mailactivesync_folder_sync_result * a0), (a0))
LIBETPAN2_WRAP_VOID(mailactivesync_folder_mutation_result_free, (struct mailactivesync_folder_mutation_result * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailactivesync_sync_request *, mailactivesync_sync_request_new, (const char * a0, const char * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailactivesync_sync_request_free, (struct mailactivesync_sync_request * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailactivesync_sync_request_set_get_changes, (struct mailactivesync_sync_request * a0, int a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_sync_request_set_window_size, (struct mailactivesync_sync_request * a0, uint32_t a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_sync_request_set_wait, (struct mailactivesync_sync_request * a0, uint32_t a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_sync_request_set_heartbeat_interval, (struct mailactivesync_sync_request * a0, uint32_t a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_sync_request_set_conversation_mode, (struct mailactivesync_sync_request * a0, int a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_sync_request_set_collection_class, (struct mailactivesync_sync_request * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_sync_request_set_deletes_as_moves, (struct mailactivesync_sync_request * a0, int a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_sync_request_set_filter_type, (struct mailactivesync_sync_request * a0, uint32_t a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_sync_request_set_conflict, (struct mailactivesync_sync_request * a0, uint32_t a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_sync_request_set_rights_management_support, (struct mailactivesync_sync_request * a0, int a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_sync_request_set_mime_body_preference, (struct mailactivesync_sync_request * a0, uint32_t a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_sync_request_set_body_preference, (struct mailactivesync_sync_request * a0, int a1, uint32_t a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_sync_request_add_body_preference, (struct mailactivesync_sync_request * a0, int a1, uint32_t a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_sync_request_set_body_preference_all_or_none, (struct mailactivesync_sync_request * a0, int a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_sync_request_add_supported_property, (struct mailactivesync_sync_request * a0, uint8_t a1, uint8_t a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(struct mailactivesync_sync_command *, mailactivesync_sync_command_add_new, (const char * a0, const char * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_RET(struct mailactivesync_sync_command *, mailactivesync_sync_command_change_new, (const char * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailactivesync_sync_command *, mailactivesync_sync_command_delete_new, (const char * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailactivesync_sync_command *, mailactivesync_sync_command_fetch_new, (const char * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailactivesync_sync_command_free, (struct mailactivesync_sync_command * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailactivesync_sync_command_add_application_data_node, (struct mailactivesync_sync_command * a0, struct mailactivesync_wbxml_node * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_sync_command_add_application_data_text, (struct mailactivesync_sync_command * a0, uint8_t a1, uint8_t a2, const char * a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_sync_request_add_command, (struct mailactivesync_sync_request * a0, struct mailactivesync_sync_command * a1), (a0, a1), 0)
LIBETPAN2_WRAP_VOID(mailactivesync_sync_command_response_free, (struct mailactivesync_sync_command_response * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailactivesync_sync_command_response *, mailactivesync_sync_result_command_response, (struct mailactivesync_sync_result * a0, int a1, const char * a2, const char * a3), (a0, a1, a2, a3), NULL)
LIBETPAN2_WRAP_RET(int, mailactivesync_sync_result_command_response_status_to_error, (struct mailactivesync_sync_result * a0, int a1, const char * a2, const char * a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_global_status_to_error, (int a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_sync_status_to_error, (int a0), (a0), 0)
LIBETPAN2_WRAP_RET(struct mailactivesync_sync_result *, mailactivesync_sync_result_collection, (struct mailactivesync_sync_result * a0, const char * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_RET(int, mailactivesync_sync_result_collection_status_to_error, (struct mailactivesync_sync_result * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_folder_sync_status_to_error, (int a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_folder_mutation_status_to_error, (int a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_folder_mutation_result_needs_resync, (struct mailactivesync_folder_mutation_result * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_get_item_estimate_status_to_error, (int a0), (a0), 0)
LIBETPAN2_WRAP_RET(struct mailactivesync_get_item_estimate_collection *, mailactivesync_get_item_estimate_result_collection, (struct mailactivesync_get_item_estimate_result * a0, const char * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_RET(int, mailactivesync_get_item_estimate_result_collection_status_to_error, (struct mailactivesync_get_item_estimate_result * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_move_items_status_to_error, (int a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_resolve_recipients_status_to_error, (int a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_resolve_recipients_response_status_to_error, (int a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_resolve_recipients_certificates_status_to_error, (int a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_item_operations_status_to_error, (int a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_airsyncbase_body_needs_fetch, (const struct mailactivesync_airsyncbase_body * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_body_part_needs_fetch, (const struct mailactivesync_body_part * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_message_needs_body_fetch, (const struct mailactivesync_message * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_item_needs_body_fetch, (const struct mailactivesync_item * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_ping_status_to_error, (int a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_provision_status_to_error, (int a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_provision_policy_status_to_error, (int a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_provision_result_status_to_error, (struct mailactivesync_provision_result * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_settings_status_to_error, (int a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_settings_result_status_to_error, (struct mailactivesync_settings_result * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_validate_cert_status_to_error, (int a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_validate_cert_certificate_status_to_error, (int a0), (a0), 0)
LIBETPAN2_WRAP_VOID(mailactivesync_provision_result_free, (struct mailactivesync_provision_result * a0), (a0))
LIBETPAN2_WRAP_VOID(mailactivesync_settings_result_free, (struct mailactivesync_settings_result * a0), (a0))
LIBETPAN2_WRAP_VOID(mailactivesync_settings_account_free, (struct mailactivesync_settings_account * a0), (a0))
LIBETPAN2_WRAP_VOID(mailactivesync_get_item_estimate_result_free, (struct mailactivesync_get_item_estimate_result * a0), (a0))
LIBETPAN2_WRAP_VOID(mailactivesync_message_free, (struct mailactivesync_message * a0), (a0))
LIBETPAN2_WRAP_VOID(mailactivesync_airsyncbase_body_free, (struct mailactivesync_airsyncbase_body * a0), (a0))
LIBETPAN2_WRAP_VOID(mailactivesync_body_part_free, (struct mailactivesync_body_part * a0), (a0))
LIBETPAN2_WRAP_VOID(mailactivesync_attachment_free, (struct mailactivesync_attachment * a0), (a0))
LIBETPAN2_WRAP_VOID(mailactivesync_sync_result_free, (struct mailactivesync_sync_result * a0), (a0))
LIBETPAN2_WRAP_VOID(mailactivesync_item_free, (struct mailactivesync_item * a0), (a0))
LIBETPAN2_WRAP_VOID(mailactivesync_item_operations_fetch_result_free, (struct mailactivesync_item_operations_fetch_result * a0), (a0))
LIBETPAN2_WRAP_VOID(mailactivesync_attachment_data_free, (struct mailactivesync_attachment_data * a0), (a0))
LIBETPAN2_WRAP_VOID(mailactivesync_mail_search_item_free, (struct mailactivesync_mail_search_item * a0), (a0))
LIBETPAN2_WRAP_VOID(mailactivesync_mail_search_result_free, (struct mailactivesync_mail_search_result * a0), (a0))
LIBETPAN2_WRAP_VOID(mailactivesync_mail_find_item_free, (struct mailactivesync_mail_find_item * a0), (a0))
LIBETPAN2_WRAP_VOID(mailactivesync_mail_find_result_free, (struct mailactivesync_mail_find_result * a0), (a0))
LIBETPAN2_WRAP_VOID(mailactivesync_resolved_recipient_free, (struct mailactivesync_resolved_recipient * a0), (a0))
LIBETPAN2_WRAP_VOID(mailactivesync_resolve_recipients_response_free, (struct mailactivesync_resolve_recipients_response * a0), (a0))
LIBETPAN2_WRAP_VOID(mailactivesync_resolve_recipients_result_free, (struct mailactivesync_resolve_recipients_result * a0), (a0))
LIBETPAN2_WRAP_VOID(mailactivesync_validate_cert_certificate_free, (struct mailactivesync_validate_cert_certificate * a0), (a0))
LIBETPAN2_WRAP_VOID(mailactivesync_validate_cert_result_free, (struct mailactivesync_validate_cert_result * a0), (a0))
LIBETPAN2_WRAP_VOID(mailactivesync_move_response_free, (struct mailactivesync_move_response * a0), (a0))
LIBETPAN2_WRAP_VOID(mailactivesync_move_items_result_free, (struct mailactivesync_move_items_result * a0), (a0))
LIBETPAN2_WRAP_VOID(mailactivesync_ping_result_free, (struct mailactivesync_ping_result * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailactivesync_http_header *, mailactivesync_http_header_new, (const char * a0, const char * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailactivesync_http_header_free, (struct mailactivesync_http_header * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailactivesync_http_request *, mailactivesync_http_request_new, (const char * a0, const char * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailactivesync_http_request_free, (struct mailactivesync_http_request * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailactivesync_http_request_add_header, (struct mailactivesync_http_request * a0, const char * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_http_request_set_body, (struct mailactivesync_http_request * a0, const unsigned char * a1, size_t a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(struct mailactivesync_http_response *, mailactivesync_http_response_new, (int a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailactivesync_http_response_free, (struct mailactivesync_http_response * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailactivesync_http_response_add_header, (struct mailactivesync_http_response * a0, const char * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(const char *, mailactivesync_http_response_header_value, (struct mailactivesync_http_response * a0, const char * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_RET(int, mailactivesync_http_transport_new_curl, (struct mailactivesync_http_transport ** a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_http_transport_new_default, (struct mailactivesync_http_transport ** a0), (a0), 0)
LIBETPAN2_WRAP_VOID(mailactivesync_http_transport_free, (struct mailactivesync_http_transport * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailactivesync_http_perform, (struct mailactivesync_http_transport * a0, struct mailactivesync_http_request * a1, struct mailactivesync_http_response ** a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(mailactivesync *, mailactivesync_new, (), (), NULL)
LIBETPAN2_WRAP_VOID(mailactivesync_free, (mailactivesync * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailactivesync_connect, (mailactivesync * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_set_device, (mailactivesync * a0, const char * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_set_protocol_version, (mailactivesync * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_set_policy_key, (mailactivesync * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_set_user_agent, (mailactivesync * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(const char *, mailactivesync_get_last_redirect_url, (mailactivesync * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(const char *, mailactivesync_get_last_authenticate_header, (mailactivesync * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(int, mailactivesync_set_http_transport, (mailactivesync * a0, struct mailactivesync_http_transport * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_login, (mailactivesync * a0, const char * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_login_oauth2, (mailactivesync * a0, const char * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_set_oauth2_token, (mailactivesync * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_options, (mailactivesync * a0, struct mailactivesync_options ** a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_folder_sync, (mailactivesync * a0, const char * a1, struct mailactivesync_folder_sync_result ** a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_folder_resync, (mailactivesync * a0, struct mailactivesync_folder_sync_result ** a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_folder_create, (mailactivesync * a0, const char * a1, const char * a2, const char * a3, int a4, struct mailactivesync_folder_mutation_result ** a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_folder_update, (mailactivesync * a0, const char * a1, const char * a2, const char * a3, const char * a4, struct mailactivesync_folder_mutation_result ** a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_folder_delete, (mailactivesync * a0, const char * a1, const char * a2, struct mailactivesync_folder_mutation_result ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_sync, (mailactivesync * a0, struct mailactivesync_sync_request * a1, struct mailactivesync_sync_result ** a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_sync_multi, (mailactivesync * a0, clist * a1, struct mailactivesync_sync_result ** a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_provision, (mailactivesync * a0, struct mailactivesync_provision_result ** a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_settings_set_device_information, (mailactivesync * a0, const struct mailactivesync_device_information * a1, struct mailactivesync_settings_result ** a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_settings_get_user_information, (mailactivesync * a0, struct mailactivesync_settings_result ** a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_get_item_estimate, (mailactivesync * a0, const char * a1, const char * a2, struct mailactivesync_get_item_estimate_result ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_get_item_estimate_multi, (mailactivesync * a0, clist * a1, struct mailactivesync_get_item_estimate_result ** a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_item_operations_fetch, (mailactivesync * a0, const char * a1, const char * a2, struct mailactivesync_item ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_item_operations_fetch_body_part, (mailactivesync * a0, const char * a1, const char * a2, int a3, uint32_t a4, struct mailactivesync_item ** a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_item_operations_fetch_multi, (mailactivesync * a0, clist * a1, struct mailactivesync_item_operations_fetch_result ** a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_item_operations_fetch_attachment, (mailactivesync * a0, const char * a1, const char * a2, struct mailactivesync_attachment_data ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_mail_search, (mailactivesync * a0, const struct mailactivesync_mail_search_request * a1, struct mailactivesync_mail_search_result ** a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_mail_find, (mailactivesync * a0, const struct mailactivesync_mail_find_request * a1, struct mailactivesync_mail_find_result ** a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_resolve_recipients, (mailactivesync * a0, clist * a1, uint32_t a2, struct mailactivesync_resolve_recipients_result ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_resolve_recipients_ext, (mailactivesync * a0, const struct mailactivesync_resolve_recipients_request * a1, struct mailactivesync_resolve_recipients_result ** a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_validate_cert, (mailactivesync * a0, const struct mailactivesync_validate_cert_request * a1, struct mailactivesync_validate_cert_result ** a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_mark_messages_read, (mailactivesync * a0, const char * a1, const char * a2, clist * a3, int a4, struct mailactivesync_sync_result ** a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_set_messages_flagged, (mailactivesync * a0, const char * a1, const char * a2, clist * a3, int a4, struct mailactivesync_sync_result ** a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_delete_messages, (mailactivesync * a0, const char * a1, const char * a2, clist * a3, int a4, struct mailactivesync_sync_result ** a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_add_draft, (mailactivesync * a0, const char * a1, const char * a2, const char * a3, const struct mailactivesync_draft * a4, struct mailactivesync_sync_result ** a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_update_draft, (mailactivesync * a0, const char * a1, const char * a2, const char * a3, const struct mailactivesync_draft * a4, struct mailactivesync_sync_result ** a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_send_mail, (mailactivesync * a0, const char * a1, size_t a2, int a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_send_mail_ext, (mailactivesync * a0, const struct mailactivesync_composemail_request * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_smart_reply, (mailactivesync * a0, const char * a1, const char * a2, const char * a3, size_t a4, int a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_smart_reply_ext, (mailactivesync * a0, const struct mailactivesync_composemail_request * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_smart_forward, (mailactivesync * a0, const char * a1, const char * a2, const char * a3, size_t a4, int a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_smart_forward_ext, (mailactivesync * a0, const struct mailactivesync_composemail_request * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_move_items, (mailactivesync * a0, clist * a1, struct mailactivesync_move_items_result ** a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailactivesync_ping, (mailactivesync * a0, struct mailactivesync_ping_request * a1, struct mailactivesync_ping_result ** a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(struct mailgmail_profile *, mailgmail_profile_new, (), (), NULL)
LIBETPAN2_WRAP_VOID(mailgmail_profile_free, (struct mailgmail_profile * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailgmail_label *, mailgmail_label_new, (), (), NULL)
LIBETPAN2_WRAP_VOID(mailgmail_label_free, (struct mailgmail_label * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailgmail_label_list *, mailgmail_label_list_new, (), (), NULL)
LIBETPAN2_WRAP_VOID(mailgmail_label_list_free, (struct mailgmail_label_list * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailgmail_message_list_request *, mailgmail_message_list_request_new, (), (), NULL)
LIBETPAN2_WRAP_VOID(mailgmail_message_list_request_free, (struct mailgmail_message_list_request * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailgmail_message_list_request_set_page_token, (struct mailgmail_message_list_request * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailgmail_message_list_request_set_query, (struct mailgmail_message_list_request * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailgmail_message_list_request_add_label_id, (struct mailgmail_message_list_request * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(struct mailgmail_message_summary *, mailgmail_message_summary_new, (const char * a0, const char * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailgmail_message_summary_free, (struct mailgmail_message_summary * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailgmail_message_list *, mailgmail_message_list_new, (), (), NULL)
LIBETPAN2_WRAP_VOID(mailgmail_message_list_free, (struct mailgmail_message_list * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailgmail_message_get_request *, mailgmail_message_get_request_new, (enum mailgmail_message_format a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailgmail_message_get_request_free, (struct mailgmail_message_get_request * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailgmail_message_get_request_add_metadata_header, (struct mailgmail_message_get_request * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(struct mailgmail_message_header *, mailgmail_message_header_new, (const char * a0, const char * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailgmail_message_header_free, (struct mailgmail_message_header * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailgmail_message_part_body *, mailgmail_message_part_body_new, (), (), NULL)
LIBETPAN2_WRAP_VOID(mailgmail_message_part_body_free, (struct mailgmail_message_part_body * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailgmail_message_part *, mailgmail_message_part_new, (), (), NULL)
LIBETPAN2_WRAP_VOID(mailgmail_message_part_free, (struct mailgmail_message_part * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailgmail_message *, mailgmail_message_new, (), (), NULL)
LIBETPAN2_WRAP_VOID(mailgmail_message_free, (struct mailgmail_message * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailgmail_attachment *, mailgmail_attachment_new, (), (), NULL)
LIBETPAN2_WRAP_VOID(mailgmail_attachment_free, (struct mailgmail_attachment * a0), (a0))
LIBETPAN2_WRAP_RET(mailgmail *, mailgmail_new, (), (), NULL)
LIBETPAN2_WRAP_VOID(mailgmail_free, (mailgmail * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailgmail_set_http_transport, (mailgmail * a0, struct mailhttp_transport * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailgmail_set_user, (mailgmail * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailgmail_set_oauth2_token, (mailgmail * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailgmail_set_user_agent, (mailgmail * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailgmail_set_timeout, (mailgmail * a0, time_t a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailgmail_get_last_http_status, (mailgmail * a0), (a0), 0)
LIBETPAN2_WRAP_RET(const char *, mailgmail_get_last_error_message, (mailgmail * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(int, mailgmail_get_profile, (mailgmail * a0, struct mailgmail_profile ** a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailgmail_list_labels, (mailgmail * a0, struct mailgmail_label_list ** a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailgmail_get_label, (mailgmail * a0, const char * a1, struct mailgmail_label ** a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailgmail_list_messages, (mailgmail * a0, struct mailgmail_message_list_request * a1, struct mailgmail_message_list ** a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailgmail_get_message, (mailgmail * a0, const char * a1, struct mailgmail_message_get_request * a2, struct mailgmail_message ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailgmail_get_attachment, (mailgmail * a0, const char * a1, const char * a2, struct mailgmail_attachment ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(struct mailimap_address *, mailimap_address_new, (char * a0, char * a1, char * a2, char * a3), (a0, a1, a2, a3), NULL)
LIBETPAN2_WRAP_VOID(mailimap_address_free, (struct mailimap_address * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_body *, mailimap_body_new, (int a0, struct mailimap_body_type_1part * a1, struct mailimap_body_type_mpart * a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_VOID(mailimap_body_free, (struct mailimap_body * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_body_extension *, mailimap_body_extension_new, (int a0, char * a1, uint32_t a2, clist * a3), (a0, a1, a2, a3), NULL)
LIBETPAN2_WRAP_VOID(mailimap_body_extension_free, (struct mailimap_body_extension * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_body_ext_1part *, mailimap_body_ext_1part_new, (char * a0, struct mailimap_body_fld_dsp * a1, struct mailimap_body_fld_lang * a2, char * a3, clist * a4), (a0, a1, a2, a3, a4), NULL)
LIBETPAN2_WRAP_VOID(mailimap_body_ext_1part_free, (struct mailimap_body_ext_1part * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_body_ext_mpart *, mailimap_body_ext_mpart_new, (struct mailimap_body_fld_param * a0, struct mailimap_body_fld_dsp * a1, struct mailimap_body_fld_lang * a2, char * a3, clist * a4), (a0, a1, a2, a3, a4), NULL)
LIBETPAN2_WRAP_VOID(mailimap_body_ext_mpart_free, (struct mailimap_body_ext_mpart * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_body_fields *, mailimap_body_fields_new, (struct mailimap_body_fld_param * a0, char * a1, char * a2, struct mailimap_body_fld_enc * a3, uint32_t a4), (a0, a1, a2, a3, a4), NULL)
LIBETPAN2_WRAP_VOID(mailimap_body_fields_free, (struct mailimap_body_fields * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_body_fld_dsp *, mailimap_body_fld_dsp_new, (char * a0, struct mailimap_body_fld_param * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailimap_body_fld_dsp_free, (struct mailimap_body_fld_dsp * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_body_fld_enc *, mailimap_body_fld_enc_new, (int a0, char * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailimap_body_fld_enc_free, (struct mailimap_body_fld_enc * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_body_fld_lang *, mailimap_body_fld_lang_new, (int a0, char * a1, clist * a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_VOID(mailimap_body_fld_lang_free, (struct mailimap_body_fld_lang * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_single_body_fld_param *, mailimap_single_body_fld_param_new, (char * a0, char * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailimap_single_body_fld_param_free, (struct mailimap_single_body_fld_param * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_body_fld_param *, mailimap_body_fld_param_new, (clist * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailimap_body_fld_param_free, (struct mailimap_body_fld_param * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_body_type_1part *, mailimap_body_type_1part_new, (int a0, struct mailimap_body_type_basic * a1, struct mailimap_body_type_msg * a2, struct mailimap_body_type_text * a3, struct mailimap_body_ext_1part * a4), (a0, a1, a2, a3, a4), NULL)
LIBETPAN2_WRAP_VOID(mailimap_body_type_1part_free, (struct mailimap_body_type_1part * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_body_type_basic *, mailimap_body_type_basic_new, (struct mailimap_media_basic * a0, struct mailimap_body_fields * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailimap_body_type_basic_free, (struct mailimap_body_type_basic * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_body_type_mpart *, mailimap_body_type_mpart_new, (clist * a0, char * a1, struct mailimap_body_ext_mpart * a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_VOID(mailimap_body_type_mpart_free, (struct mailimap_body_type_mpart * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_body_type_msg *, mailimap_body_type_msg_new, (struct mailimap_body_fields * a0, struct mailimap_envelope * a1, struct mailimap_body * a2, uint32_t a3), (a0, a1, a2, a3), NULL)
LIBETPAN2_WRAP_VOID(mailimap_body_type_msg_free, (struct mailimap_body_type_msg * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_body_type_text *, mailimap_body_type_text_new, (char * a0, struct mailimap_body_fields * a1, uint32_t a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_VOID(mailimap_body_type_text_free, (struct mailimap_body_type_text * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_capability *, mailimap_capability_new, (int a0, char * a1, char * a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_VOID(mailimap_capability_free, (struct mailimap_capability * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_capability_data *, mailimap_capability_data_new, (clist * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailimap_capability_data_free, (struct mailimap_capability_data * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_continue_req *, mailimap_continue_req_new, (int a0, struct mailimap_resp_text * a1, char * a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_VOID(mailimap_continue_req_free, (struct mailimap_continue_req * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_date_time *, mailimap_date_time_new, (int a0, int a1, int a2, int a3, int a4, int a5, int a6), (a0, a1, a2, a3, a4, a5, a6), NULL)
LIBETPAN2_WRAP_VOID(mailimap_date_time_free, (struct mailimap_date_time * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_envelope *, mailimap_envelope_new, (char * a0, char * a1, struct mailimap_env_from * a2, struct mailimap_env_sender * a3, struct mailimap_env_reply_to * a4, struct mailimap_env_to * a5, struct mailimap_env_cc * a6, struct mailimap_env_bcc * a7, char * a8, char * a9), (a0, a1, a2, a3, a4, a5, a6, a7, a8, a9), NULL)
LIBETPAN2_WRAP_VOID(mailimap_envelope_free, (struct mailimap_envelope * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_env_bcc *, mailimap_env_bcc_new, (clist * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailimap_env_bcc_free, (struct mailimap_env_bcc * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_env_cc *, mailimap_env_cc_new, (clist * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailimap_env_cc_free, (struct mailimap_env_cc * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_env_from *, mailimap_env_from_new, (clist * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailimap_env_from_free, (struct mailimap_env_from * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_env_reply_to *, mailimap_env_reply_to_new, (clist * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailimap_env_reply_to_free, (struct mailimap_env_reply_to * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_env_sender *, mailimap_env_sender_new, (clist * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailimap_env_sender_free, (struct mailimap_env_sender * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_env_to *, mailimap_env_to_new, (clist * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailimap_env_to_free, (struct mailimap_env_to * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_flag *, mailimap_flag_new, (int a0, char * a1, char * a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_VOID(mailimap_flag_free, (struct mailimap_flag * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_flag_fetch *, mailimap_flag_fetch_new, (int a0, struct mailimap_flag * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailimap_flag_fetch_free, (struct mailimap_flag_fetch * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_flag_perm *, mailimap_flag_perm_new, (int a0, struct mailimap_flag * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailimap_flag_perm_free, (struct mailimap_flag_perm * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_flag_list *, mailimap_flag_list_new, (clist * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailimap_flag_list_free, (struct mailimap_flag_list * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_greeting *, mailimap_greeting_new, (int a0, struct mailimap_resp_cond_auth * a1, struct mailimap_resp_cond_bye * a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_VOID(mailimap_greeting_free, (struct mailimap_greeting * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_header_list *, mailimap_header_list_new, (clist * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailimap_header_list_free, (struct mailimap_header_list * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_status_info *, mailimap_status_info_new, (int a0, uint32_t a1, struct mailimap_extension_data * a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_VOID(mailimap_status_info_free, (struct mailimap_status_info * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_mailbox_data_status *, mailimap_mailbox_data_status_new, (char * a0, clist * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailimap_mailbox_data_status_free, (struct mailimap_mailbox_data_status * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_mailbox_data *, mailimap_mailbox_data_new, (int a0, struct mailimap_flag_list * a1, struct mailimap_mailbox_list * a2, struct mailimap_mailbox_list * a3, clist * a4, struct mailimap_mailbox_data_status * a5, uint32_t a6, uint32_t a7, struct mailimap_extension_data * a8), (a0, a1, a2, a3, a4, a5, a6, a7, a8), NULL)
LIBETPAN2_WRAP_VOID(mailimap_mailbox_data_free, (struct mailimap_mailbox_data * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_mbx_list_flags *, mailimap_mbx_list_flags_new, (int a0, clist * a1, int a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_VOID(mailimap_mbx_list_flags_free, (struct mailimap_mbx_list_flags * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_mbx_list_oflag *, mailimap_mbx_list_oflag_new, (int a0, char * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailimap_mbx_list_oflag_free, (struct mailimap_mbx_list_oflag * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_mailbox_list *, mailimap_mailbox_list_new, (struct mailimap_mbx_list_flags * a0, char a1, char * a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_VOID(mailimap_mailbox_list_free, (struct mailimap_mailbox_list * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_media_basic *, mailimap_media_basic_new, (int a0, char * a1, char * a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_VOID(mailimap_media_basic_free, (struct mailimap_media_basic * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_message_data *, mailimap_message_data_new, (uint32_t a0, int a1, struct mailimap_msg_att * a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_VOID(mailimap_message_data_free, (struct mailimap_message_data * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_msg_att_item *, mailimap_msg_att_item_new, (int a0, struct mailimap_msg_att_dynamic * a1, struct mailimap_msg_att_static * a2, struct mailimap_extension_data * a3), (a0, a1, a2, a3), NULL)
LIBETPAN2_WRAP_VOID(mailimap_msg_att_item_free, (struct mailimap_msg_att_item * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_msg_att *, mailimap_msg_att_new, (clist * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailimap_msg_att_free, (struct mailimap_msg_att * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_msg_att_dynamic *, mailimap_msg_att_dynamic_new, (clist * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailimap_msg_att_dynamic_free, (struct mailimap_msg_att_dynamic * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_msg_att_body_section *, mailimap_msg_att_body_section_new, (struct mailimap_section * a0, uint32_t a1, char * a2, size_t a3), (a0, a1, a2, a3), NULL)
LIBETPAN2_WRAP_VOID(mailimap_msg_att_body_section_free, (struct mailimap_msg_att_body_section * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_msg_att_static *, mailimap_msg_att_static_new, (int a0, struct mailimap_envelope * a1, struct mailimap_date_time * a2, char * a3, char * a4, char * a5, size_t a6, uint32_t a7, struct mailimap_body * a8, struct mailimap_body * a9, struct mailimap_msg_att_body_section * a10, uint32_t a11), (a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11), NULL)
LIBETPAN2_WRAP_VOID(mailimap_msg_att_static_free, (struct mailimap_msg_att_static * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_cont_req_or_resp_data *, mailimap_cont_req_or_resp_data_new, (int a0, struct mailimap_continue_req * a1, struct mailimap_response_data * a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_VOID(mailimap_cont_req_or_resp_data_free, (struct mailimap_cont_req_or_resp_data * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_response *, mailimap_response_new, (clist * a0, struct mailimap_response_done * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailimap_response_free, (struct mailimap_response * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_response_data *, mailimap_response_data_new, (int a0, struct mailimap_resp_cond_state * a1, struct mailimap_resp_cond_bye * a2, struct mailimap_mailbox_data * a3, struct mailimap_message_data * a4, struct mailimap_capability_data * a5, struct mailimap_extension_data * a6), (a0, a1, a2, a3, a4, a5, a6), NULL)
LIBETPAN2_WRAP_VOID(mailimap_response_data_free, (struct mailimap_response_data * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_response_done *, mailimap_response_done_new, (int a0, struct mailimap_response_tagged * a1, struct mailimap_response_fatal * a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_VOID(mailimap_response_done_free, (struct mailimap_response_done * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_response_fatal *, mailimap_response_fatal_new, (struct mailimap_resp_cond_bye * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailimap_response_fatal_free, (struct mailimap_response_fatal * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_response_tagged *, mailimap_response_tagged_new, (char * a0, struct mailimap_resp_cond_state * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailimap_response_tagged_free, (struct mailimap_response_tagged * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_resp_cond_auth *, mailimap_resp_cond_auth_new, (int a0, struct mailimap_resp_text * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailimap_resp_cond_auth_free, (struct mailimap_resp_cond_auth * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_resp_cond_bye *, mailimap_resp_cond_bye_new, (struct mailimap_resp_text * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailimap_resp_cond_bye_free, (struct mailimap_resp_cond_bye * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_resp_cond_state *, mailimap_resp_cond_state_new, (int a0, struct mailimap_resp_text * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailimap_resp_cond_state_free, (struct mailimap_resp_cond_state * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_resp_text *, mailimap_resp_text_new, (struct mailimap_resp_text_code * a0, char * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailimap_resp_text_free, (struct mailimap_resp_text * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_resp_text_code *, mailimap_resp_text_code_new, (int a0, clist * a1, struct mailimap_capability_data * a2, clist * a3, uint32_t a4, uint32_t a5, uint32_t a6, char * a7, char * a8, struct mailimap_extension_data * a9), (a0, a1, a2, a3, a4, a5, a6, a7, a8, a9), NULL)
LIBETPAN2_WRAP_VOID(mailimap_resp_text_code_free, (struct mailimap_resp_text_code * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_section *, mailimap_section_new, (struct mailimap_section_spec * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailimap_section_free, (struct mailimap_section * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_section_msgtext *, mailimap_section_msgtext_new, (int a0, struct mailimap_header_list * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailimap_section_msgtext_free, (struct mailimap_section_msgtext * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_section_part *, mailimap_section_part_new, (clist * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailimap_section_part_free, (struct mailimap_section_part * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_section_spec *, mailimap_section_spec_new, (int a0, struct mailimap_section_msgtext * a1, struct mailimap_section_part * a2, struct mailimap_section_text * a3), (a0, a1, a2, a3), NULL)
LIBETPAN2_WRAP_VOID(mailimap_section_spec_free, (struct mailimap_section_spec * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_section_text *, mailimap_section_text_new, (int a0, struct mailimap_section_msgtext * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailimap_section_text_free, (struct mailimap_section_text * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_set_item *, mailimap_set_item_new, (uint32_t a0, uint32_t a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailimap_set_item_free, (struct mailimap_set_item * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_set *, mailimap_set_new, (clist * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailimap_set_free, (struct mailimap_set * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_date *, mailimap_date_new, (int a0, int a1, int a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_VOID(mailimap_date_free, (struct mailimap_date * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_fetch_att *, mailimap_fetch_att_new, (int a0, struct mailimap_section * a1, uint32_t a2, uint32_t a3, char * a4), (a0, a1, a2, a3, a4), NULL)
LIBETPAN2_WRAP_VOID(mailimap_fetch_att_free, (struct mailimap_fetch_att * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_fetch_type *, mailimap_fetch_type_new, (int a0, struct mailimap_fetch_att * a1, clist * a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_VOID(mailimap_fetch_type_free, (struct mailimap_fetch_type * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_store_att_flags *, mailimap_store_att_flags_new, (int a0, int a1, struct mailimap_flag_list * a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_VOID(mailimap_store_att_flags_free, (struct mailimap_store_att_flags * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new, (int a0, char * a1, struct mailimap_date * a2, char * a3, char * a4, char * a5, char * a6, struct mailimap_date * a7, struct mailimap_date * a8, char * a9, char * a10, char * a11, char * a12, char * a13, char * a14, uint32_t a15, struct mailimap_search_key * a16, struct mailimap_search_key * a17, struct mailimap_search_key * a18, struct mailimap_date * a19, struct mailimap_date * a20, struct mailimap_date * a21, uint32_t a22, struct mailimap_set * a23, struct mailimap_set * a24, clist * a25), (a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15, a16, a17, a18, a19, a20, a21, a22, a23, a24, a25), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_xgmthrid, (uint64_t a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_xgmmsgid, (uint64_t a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_xgmraw, (char * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailimap_search_key_free, (struct mailimap_search_key * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_status_att_list *, mailimap_status_att_list_new, (clist * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailimap_status_att_list_free, (struct mailimap_status_att_list * a0), (a0))
LIBETPAN2_WRAP_RET(uint32_t *, mailimap_number_alloc_new, (uint32_t a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailimap_number_alloc_free, (uint32_t * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimap_addr_host_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimap_addr_mailbox_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimap_addr_adl_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimap_addr_name_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimap_astring_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimap_atom_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimap_auth_type_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimap_base64_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimap_body_fld_desc_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimap_body_fld_id_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimap_body_fld_md5_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimap_body_fld_loc_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimap_env_date_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimap_env_in_reply_to_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimap_env_message_id_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimap_env_subject_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimap_flag_extension_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimap_flag_keyword_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimap_header_fld_name_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimap_literal_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimap_mailbox_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimap_mailbox_data_search_free, (clist * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimap_media_subtype_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimap_media_text_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimap_msg_att_envelope_free, (struct mailimap_envelope * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimap_msg_att_internaldate_free, (struct mailimap_date_time * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimap_msg_att_rfc822_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimap_msg_att_rfc822_header_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimap_msg_att_rfc822_text_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimap_msg_att_body_free, (struct mailimap_body * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimap_msg_att_bodystructure_free, (struct mailimap_body * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimap_nstring_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimap_string_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimap_tag_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimap_text_free, (char * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_connection_info *, mailimap_connection_info_new, (), (), NULL)
LIBETPAN2_WRAP_VOID(mailimap_connection_info_free, (struct mailimap_connection_info * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_selection_info *, mailimap_selection_info_new, (), (), NULL)
LIBETPAN2_WRAP_VOID(mailimap_selection_info_free, (struct mailimap_selection_info * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_response_info *, mailimap_response_info_new, (), (), NULL)
LIBETPAN2_WRAP_VOID(mailimap_response_info_free, (struct mailimap_response_info * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_parser_context *, mailimap_parser_context_new, (mailimap * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailimap_parser_context_free, (struct mailimap_parser_context * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailimap_parser_context_is_rambler_workaround_enabled, (struct mailimap_parser_context * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailimap_parser_context_is_qip_workaround_enabled, (struct mailimap_parser_context * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailimap_parser_context_is_skip_malformed_fetch_response_enabled, (struct mailimap_parser_context * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailimap_extension_register, (struct mailimap_extension_api * a0), (a0), 0)
LIBETPAN2_WRAP_VOID(mailimap_extension_unregister_all, (), ())
LIBETPAN2_WRAP_RET(int, mailimap_extension_data_parse, (int a0, mailstream * a1, MMAPString * a2, struct mailimap_parser_context * a3, size_t * a4, struct mailimap_extension_data ** a5, size_t a6, progress_function (*a7)), (a0, a1, a2, a3, a4, a5, a6, a7), 0)
LIBETPAN2_WRAP_RET(struct mailimap_extension_data *, mailimap_extension_data_new, (struct mailimap_extension_api * a0, int a1, void * a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_VOID(mailimap_extension_data_free, (struct mailimap_extension_data * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimap_extension_data_store, (mailimap * a0, struct mailimap_extension_data ** a1), (a0, a1))
LIBETPAN2_WRAP_RET(int, mailimap_has_extension, (mailimap * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailimap_has_authentication, (mailimap * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_VOID(mailimap_acl_identifier_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimap_acl_rights_free, (char * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_acl_identifier_rights *, mailimap_acl_identifier_rights_new, (char * a0, char * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailimap_acl_identifier_rights_free, (struct mailimap_acl_identifier_rights * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_acl_acl_data *, mailimap_acl_acl_data_new, (char * a0, clist * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailimap_acl_acl_data_free, (struct mailimap_acl_acl_data * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_acl_listrights_data *, mailimap_acl_listrights_data_new, (char * a0, char * a1, clist * a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_VOID(mailimap_acl_listrights_data_free, (struct mailimap_acl_listrights_data * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_acl_myrights_data *, mailimap_acl_myrights_data_new, (char * a0, char * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailimap_acl_myrights_data_free, (struct mailimap_acl_myrights_data * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimap_acl_free, (struct mailimap_extension_data * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailimap_acl_setacl, (mailimap * a0, const char * a1, const char * a2, const char * a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimap_acl_deleteacl, (mailimap * a0, const char * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailimap_acl_getacl, (mailimap * a0, const char * a1, clist ** a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailimap_acl_listrights, (mailimap * a0, const char * a1, const char * a2, struct mailimap_acl_listrights_data ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimap_acl_myrights, (mailimap * a0, const char * a1, struct mailimap_acl_myrights_data ** a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailimap_has_acl, (mailimap * a0), (a0), 0)
LIBETPAN2_WRAP_VOID(mailimap_annotatemore_attrib_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimap_annotatemore_value_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimap_annotatemore_entry_free, (char * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_annotatemore_att_value *, mailimap_annotatemore_att_value_new, (char * a0, char * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailimap_annotatemore_att_value_free, (struct mailimap_annotatemore_att_value * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_annotatemore_entry_att *, mailimap_annotatemore_entry_att_new, (char * a0, clist * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailimap_annotatemore_entry_att_free, (struct mailimap_annotatemore_entry_att * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_annotatemore_entry_att *, mailimap_annotatemore_entry_att_new_empty, (char * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(int, mailimap_annotatemore_entry_att_add, (struct mailimap_annotatemore_entry_att * a0, struct mailimap_annotatemore_att_value * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(struct mailimap_annotatemore_entry_list *, mailimap_annotatemore_entry_list_new, (int a0, clist * a1, clist * a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_VOID(mailimap_annotatemore_entry_list_free, (struct mailimap_annotatemore_entry_list * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_annotatemore_annotate_data *, mailimap_annotatemore_annotate_data_new, (char * a0, struct mailimap_annotatemore_entry_list * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailimap_annotatemore_annotate_data_free, (struct mailimap_annotatemore_annotate_data * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_annotatemore_entry_match_list *, mailimap_annotatemore_entry_match_list_new, (clist * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailimap_annotatemore_entry_match_list_free, (struct mailimap_annotatemore_entry_match_list * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_annotatemore_attrib_match_list *, mailimap_annotatemore_attrib_match_list_new, (clist * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailimap_annotatemore_attrib_match_list_free, (struct mailimap_annotatemore_attrib_match_list * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_annotatemore_entry_match_list *, mailimap_annotatemore_entry_match_list_new_empty, (), (), NULL)
LIBETPAN2_WRAP_RET(int, mailimap_annotatemore_entry_match_list_add, (struct mailimap_annotatemore_entry_match_list * a0, char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(struct mailimap_annotatemore_attrib_match_list *, mailimap_annotatemore_attrib_match_list_new_empty, (), (), NULL)
LIBETPAN2_WRAP_RET(int, mailimap_annotatemore_attrib_match_list_add, (struct mailimap_annotatemore_attrib_match_list * a0, char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(struct mailimap_annotatemore_entry_att_list *, mailimap_annotatemore_entry_att_list_new, (clist * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailimap_annotatemore_entry_att_list_free, (struct mailimap_annotatemore_entry_att_list * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_annotatemore_entry_att_list *, mailimap_annotatemore_entry_att_list_new_empty, (), (), NULL)
LIBETPAN2_WRAP_RET(int, mailimap_annotatemore_entry_att_list_add, (struct mailimap_annotatemore_entry_att_list * a0, struct mailimap_annotatemore_entry_att * a1), (a0, a1), 0)
LIBETPAN2_WRAP_VOID(mailimap_annotatemore_free, (struct mailimap_extension_data * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailimap_annotatemore_getannotation, (mailimap * a0, const char * a1, struct mailimap_annotatemore_entry_match_list * a2, struct mailimap_annotatemore_attrib_match_list * a3, clist ** a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailimap_annotatemore_setannotation, (mailimap * a0, const char * a1, struct mailimap_annotatemore_entry_att_list * a2, int * a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimap_has_annotatemore, (mailimap * a0), (a0), 0)
LIBETPAN2_WRAP_RET(struct mailimap_set_item *, mailimap_set_item_new_single, (uint32_t a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_set *, mailimap_set_new_single_item, (struct mailimap_set_item * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_set *, mailimap_set_new_interval, (uint32_t a0, uint32_t a1), (a0, a1), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_set *, mailimap_set_new_single, (uint32_t a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_set *, mailimap_set_new_empty, (), (), NULL)
LIBETPAN2_WRAP_RET(int, mailimap_set_add, (struct mailimap_set * a0, struct mailimap_set_item * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailimap_set_add_interval, (struct mailimap_set * a0, uint32_t a1, uint32_t a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailimap_set_add_single, (struct mailimap_set * a0, uint32_t a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(struct mailimap_section *, mailimap_section_new_header, (), (), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_section *, mailimap_section_new_header_fields, (struct mailimap_header_list * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_section *, mailimap_section_new_header_fields_not, (struct mailimap_header_list * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_section *, mailimap_section_new_text, (), (), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_section *, mailimap_section_new_part, (struct mailimap_section_part * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_section *, mailimap_section_new_part_mime, (struct mailimap_section_part * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_section *, mailimap_section_new_part_header, (struct mailimap_section_part * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_section *, mailimap_section_new_part_header_fields, (struct mailimap_section_part * a0, struct mailimap_header_list * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_section *, mailimap_section_new_part_header_fields_not, (struct mailimap_section_part * a0, struct mailimap_header_list * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_section *, mailimap_section_new_part_text, (struct mailimap_section_part * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_fetch_att *, mailimap_fetch_att_new_envelope, (), (), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_fetch_att *, mailimap_fetch_att_new_flags, (), (), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_fetch_att *, mailimap_fetch_att_new_internaldate, (), (), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_fetch_att *, mailimap_fetch_att_new_rfc822, (), (), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_fetch_att *, mailimap_fetch_att_new_rfc822_header, (), (), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_fetch_att *, mailimap_fetch_att_new_rfc822_size, (), (), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_fetch_att *, mailimap_fetch_att_new_rfc822_text, (), (), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_fetch_att *, mailimap_fetch_att_new_body, (), (), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_fetch_att *, mailimap_fetch_att_new_bodystructure, (), (), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_fetch_att *, mailimap_fetch_att_new_uid, (), (), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_fetch_att *, mailimap_fetch_att_new_body_section, (struct mailimap_section * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_fetch_att *, mailimap_fetch_att_new_body_peek_section, (struct mailimap_section * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_fetch_att *, mailimap_fetch_att_new_body_section_partial, (struct mailimap_section * a0, uint32_t a1, uint32_t a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_fetch_att *, mailimap_fetch_att_new_body_peek_section_partial, (struct mailimap_section * a0, uint32_t a1, uint32_t a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_fetch_att *, mailimap_fetch_att_new_extension, (char * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_fetch_type *, mailimap_fetch_type_new_all, (), (), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_fetch_type *, mailimap_fetch_type_new_full, (), (), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_fetch_type *, mailimap_fetch_type_new_fast, (), (), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_fetch_type *, mailimap_fetch_type_new_fetch_att, (struct mailimap_fetch_att * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_fetch_type *, mailimap_fetch_type_new_fetch_att_list, (clist * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_fetch_type *, mailimap_fetch_type_new_fetch_att_list_empty, (), (), NULL)
LIBETPAN2_WRAP_RET(int, mailimap_fetch_type_new_fetch_att_list_add, (struct mailimap_fetch_type * a0, struct mailimap_fetch_att * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(struct mailimap_store_att_flags *, mailimap_store_att_flags_new_set_flags, (struct mailimap_flag_list * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_store_att_flags *, mailimap_store_att_flags_new_set_flags_silent, (struct mailimap_flag_list * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_store_att_flags *, mailimap_store_att_flags_new_add_flags, (struct mailimap_flag_list * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_store_att_flags *, mailimap_store_att_flags_new_add_flags_silent, (struct mailimap_flag_list * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_store_att_flags *, mailimap_store_att_flags_new_remove_flags, (struct mailimap_flag_list * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_store_att_flags *, mailimap_store_att_flags_new_remove_flags_silent, (struct mailimap_flag_list * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_all, (), (), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_bcc, (char * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_before, (struct mailimap_date * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_body, (char * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_cc, (char * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_from, (char * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_keyword, (char * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_on, (struct mailimap_date * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_since, (struct mailimap_date * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_subject, (char * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_text, (char * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_to, (char * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_unkeyword, (char * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_header, (char * a0, char * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_larger, (uint32_t a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_not, (struct mailimap_search_key * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_or, (struct mailimap_search_key * a0, struct mailimap_search_key * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_sentbefore, (struct mailimap_date * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_senton, (struct mailimap_date * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_sentsince, (struct mailimap_date * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_smaller, (uint32_t a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_uid, (struct mailimap_set * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_set, (struct mailimap_set * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_multiple, (clist * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_search_key *, mailimap_search_key_new_multiple_empty, (), (), NULL)
LIBETPAN2_WRAP_RET(int, mailimap_search_key_multiple_add, (struct mailimap_search_key * a0, struct mailimap_search_key * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(struct mailimap_flag_list *, mailimap_flag_list_new_empty, (), (), NULL)
LIBETPAN2_WRAP_RET(int, mailimap_flag_list_add, (struct mailimap_flag_list * a0, struct mailimap_flag * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(struct mailimap_flag *, mailimap_flag_new_answered, (), (), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_flag *, mailimap_flag_new_flagged, (), (), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_flag *, mailimap_flag_new_deleted, (), (), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_flag *, mailimap_flag_new_seen, (), (), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_flag *, mailimap_flag_new_draft, (), (), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_flag *, mailimap_flag_new_flag_keyword, (char * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_flag *, mailimap_flag_new_flag_extension, (char * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_status_att_list *, mailimap_status_att_list_new_empty, (), (), NULL)
LIBETPAN2_WRAP_RET(int, mailimap_status_att_list_add, (struct mailimap_status_att_list * a0, int a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailimap_get_section_part_from_body, (struct mailimap_body * a0, struct mailimap_body * a1, struct mailimap_section_part ** a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailimap_fetch_rfc822, (mailimap * a0, uint32_t a1, char ** a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailimap_fetch_rfc822_header, (mailimap * a0, uint32_t a1, char ** a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailimap_fetch_envelope, (mailimap * a0, uint32_t a1, uint32_t a2, clist ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimap_append_simple, (mailimap * a0, const char * a1, const char * a2, size_t a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimap_login_simple, (mailimap * a0, const char * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailimap_socket_connect_voip, (mailimap * a0, const char * a1, uint16_t a2, int a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimap_socket_connect, (mailimap * a0, const char * a1, uint16_t a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailimap_socket_starttls, (mailimap * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailimap_socket_starttls_with_callback, (mailimap * a0, void (*a1) (struct mailstream_ssl_context *, void *), void * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailimap_socket_starttls_with_server_name, (mailimap * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailimap_socket_starttls_with_server_name_callback, (mailimap * a0, const char * a1, void (*a2) (struct mailstream_ssl_context *, void *), void * a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimap_ssl_connect, (mailimap * a0, const char * a1, uint16_t a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailimap_ssl_connect_voip, (mailimap * a0, const char * a1, uint16_t a2, int a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimap_ssl_connect_with_callback, (mailimap * a0, const char * a1, uint16_t a2, void (*a3) (struct mailstream_ssl_context *, void *), void * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailimap_ssl_connect_voip_with_callback, (mailimap * a0, const char * a1, uint16_t a2, int a3, void (*a4) (struct mailstream_ssl_context *, void *), void * a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN2_WRAP_RET(struct mailimap_uidplus_resp_code_apnd *, mailimap_uidplus_resp_code_apnd_new, (uint32_t a0, struct mailimap_set * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailimap_uidplus_resp_code_apnd_free, (struct mailimap_uidplus_resp_code_apnd * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_uidplus_resp_code_copy *, mailimap_uidplus_resp_code_copy_new, (uint32_t a0, struct mailimap_set * a1, struct mailimap_set * a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_VOID(mailimap_uidplus_resp_code_copy_free, (struct mailimap_uidplus_resp_code_copy * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimap_uidplus_free, (struct mailimap_extension_data * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailimap_uid_expunge, (mailimap * a0, struct mailimap_set * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailimap_uidplus_copy, (mailimap * a0, struct mailimap_set * a1, const char * a2, uint32_t * a3, struct mailimap_set ** a4, struct mailimap_set ** a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN2_WRAP_RET(int, mailimap_uidplus_uid_copy, (mailimap * a0, struct mailimap_set * a1, const char * a2, uint32_t * a3, struct mailimap_set ** a4, struct mailimap_set ** a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN2_WRAP_RET(int, mailimap_uidplus_move, (mailimap * a0, struct mailimap_set * a1, const char * a2, uint32_t * a3, struct mailimap_set ** a4, struct mailimap_set ** a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN2_WRAP_RET(int, mailimap_uidplus_uid_move, (mailimap * a0, struct mailimap_set * a1, const char * a2, uint32_t * a3, struct mailimap_set ** a4, struct mailimap_set ** a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN2_WRAP_RET(int, mailimap_uidplus_append, (mailimap * a0, const char * a1, struct mailimap_flag_list * a2, struct mailimap_date_time * a3, const char * a4, size_t a5, uint32_t * a6, uint32_t * a7), (a0, a1, a2, a3, a4, a5, a6, a7), 0)
LIBETPAN2_WRAP_RET(int, mailimap_uidplus_append_simple, (mailimap * a0, const char * a1, const char * a2, size_t a3, uint32_t * a4, uint32_t * a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN2_WRAP_RET(int, mailimap_has_uidplus, (mailimap * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailimap_idle, (mailimap * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailimap_idle_done, (mailimap * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailimap_idle_get_fd, (mailimap * a0), (a0), 0)
LIBETPAN2_WRAP_VOID(mailimap_idle_set_delay, (mailimap * a0, long int a1), (a0, a1))
LIBETPAN2_WRAP_RET(long int, mailimap_idle_get_done_delay, (mailimap * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailimap_has_idle, (mailimap * a0), (a0), 0)
LIBETPAN2_WRAP_RET(struct mailimap_quota_quota_resource *, mailimap_quota_quota_resource_new, (char * a0, uint32_t a1, uint32_t a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_VOID(mailimap_quota_quota_resource_free, (struct mailimap_quota_quota_resource * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_quota_quota_data *, mailimap_quota_quota_data_new, (char * a0, clist * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailimap_quota_quota_data_free, (struct mailimap_quota_quota_data * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_quota_quotaroot_data *, mailimap_quota_quotaroot_data_new, (char * a0, clist * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailimap_quota_quotaroot_data_free, (struct mailimap_quota_quotaroot_data * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_quota_complete_data *, mailimap_quota_complete_data_new, (struct mailimap_quota_quotaroot_data * a0, clist * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailimap_quota_complete_data_free, (struct mailimap_quota_complete_data * a0), (a0))
LIBETPAN2_WRAP_VOID(mailimap_quota_free, (struct mailimap_extension_data * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailimap_quota_getquotaroot, (mailimap * a0, const char * a1, struct mailimap_quota_complete_data ** a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailimap_has_quota, (mailimap * a0), (a0), 0)
LIBETPAN2_WRAP_RET(struct mailimap_namespace_response_extension *, mailimap_namespace_response_extension_new, (char * a0, clist * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailimap_namespace_response_extension_free, (struct mailimap_namespace_response_extension * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_namespace_info *, mailimap_namespace_info_new, (char * a0, char a1, clist * a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_VOID(mailimap_namespace_info_free, (struct mailimap_namespace_info * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_namespace_item *, mailimap_namespace_item_new, (clist * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailimap_namespace_item_free, (struct mailimap_namespace_item * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_namespace_data *, mailimap_namespace_data_new, (struct mailimap_namespace_item * a0, struct mailimap_namespace_item * a1, struct mailimap_namespace_item * a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_VOID(mailimap_namespace_data_free, (struct mailimap_namespace_data * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailimap_namespace, (mailimap * a0, struct mailimap_namespace_data ** a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailimap_has_namespace, (mailimap * a0), (a0), 0)
LIBETPAN2_WRAP_RET(struct mailimap_id_params_list *, mailimap_id_params_list_new, (clist * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailimap_id_params_list_free, (struct mailimap_id_params_list * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_id_param *, mailimap_id_param_new, (char * a0, char * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailimap_id_param_free, (struct mailimap_id_param * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_id_params_list *, mailimap_id_params_list_new_empty, (), (), NULL)
LIBETPAN2_WRAP_RET(int, mailimap_id_params_list_add_name_value, (struct mailimap_id_params_list * a0, char * a1, char * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailimap_has_id, (mailimap * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailimap_id, (mailimap * a0, struct mailimap_id_params_list * a1, struct mailimap_id_params_list ** a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailimap_id_basic, (mailimap * a0, const char * a1, const char * a2, char ** a3, char ** a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailimap_enable, (mailimap * a0, struct mailimap_capability_data * a1, struct mailimap_capability_data ** a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailimap_has_enable, (mailimap * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailimap_xlist, (mailimap * a0, const char * a1, const char * a2, clist ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimap_has_xlist, (mailimap * a0), (a0), 0)
LIBETPAN2_WRAP_RET(struct mailimap_fetch_att *, mailimap_fetch_att_new_xgmlabels, (), (), NULL)
LIBETPAN2_WRAP_RET(int, mailimap_has_xgmlabels, (mailimap * a0), (a0), 0)
LIBETPAN2_WRAP_RET(struct mailimap_msg_att_xgmlabels *, mailimap_msg_att_xgmlabels_new, (clist * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_msg_att_xgmlabels *, mailimap_msg_att_xgmlabels_new_empty, (), (), NULL)
LIBETPAN2_WRAP_RET(int, mailimap_msg_att_xgmlabels_add, (struct mailimap_msg_att_xgmlabels * a0, char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_VOID(mailimap_msg_att_xgmlabels_free, (struct mailimap_msg_att_xgmlabels * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailimap_store_xgmlabels, (mailimap * a0, struct mailimap_set * a1, int a2, int a3, struct mailimap_msg_att_xgmlabels * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailimap_uid_store_xgmlabels, (mailimap * a0, struct mailimap_set * a1, int a2, int a3, struct mailimap_msg_att_xgmlabels * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(struct mailimap_fetch_att *, mailimap_fetch_att_new_xgmmsgid, (), (), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_fetch_att *, mailimap_fetch_att_new_xgmthrid, (), (), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_condstore_fetch_mod_resp *, mailimap_condstore_fetch_mod_resp_new, (uint64_t a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailimap_condstore_fetch_mod_resp_free, (struct mailimap_condstore_fetch_mod_resp * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_condstore_resptextcode *, mailimap_condstore_resptextcode_new, (int a0, uint64_t a1, struct mailimap_set * a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_VOID(mailimap_condstore_resptextcode_free, (struct mailimap_condstore_resptextcode * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_condstore_search *, mailimap_condstore_search_new, (clist * a0, uint64_t a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailimap_condstore_search_free, (struct mailimap_condstore_search * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_condstore_status_info *, mailimap_condstore_status_info_new, (uint64_t a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailimap_condstore_status_info_free, (struct mailimap_condstore_status_info * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailimap_store_unchangedsince, (mailimap * a0, struct mailimap_set * a1, uint64_t a2, struct mailimap_store_att_flags * a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimap_uid_store_unchangedsince, (mailimap * a0, struct mailimap_set * a1, uint64_t a2, struct mailimap_store_att_flags * a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimap_fetch_changedsince, (mailimap * a0, struct mailimap_set * a1, struct mailimap_fetch_type * a2, uint64_t a3, clist ** a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailimap_uid_fetch_changedsince, (mailimap * a0, struct mailimap_set * a1, struct mailimap_fetch_type * a2, uint64_t a3, clist ** a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(struct mailimap_fetch_att *, mailimap_fetch_att_new_modseq, (), (), NULL)
LIBETPAN2_WRAP_RET(int, mailimap_search_modseq, (mailimap * a0, const char * a1, struct mailimap_search_key * a2, clist ** a3, uint64_t * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailimap_uid_search_modseq, (mailimap * a0, const char * a1, struct mailimap_search_key * a2, clist ** a3, uint64_t * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailimap_search_literalplus_modseq, (mailimap * a0, const char * a1, struct mailimap_search_key * a2, clist ** a3, uint64_t * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailimap_uid_search_literalplus_modseq, (mailimap * a0, const char * a1, struct mailimap_search_key * a2, clist ** a3, uint64_t * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailimap_select_condstore, (mailimap * a0, const char * a1, uint64_t * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailimap_examine_condstore, (mailimap * a0, const char * a1, uint64_t * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailimap_has_condstore, (mailimap * a0), (a0), 0)
LIBETPAN2_WRAP_RET(struct mailimap_qresync_vanished *, mailimap_qresync_vanished_new, (int a0, struct mailimap_set * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailimap_qresync_vanished_free, (struct mailimap_qresync_vanished * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_qresync_resptextcode *, mailimap_qresync_resptextcode_new, (int a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailimap_qresync_resptextcode_free, (struct mailimap_qresync_resptextcode * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailimap_select_qresync, (mailimap * a0, const char * a1, uint32_t a2, uint64_t a3, struct mailimap_set * a4, struct mailimap_set * a5, struct mailimap_set * a6, clist ** a7, struct mailimap_qresync_vanished ** a8, uint64_t * a9), (a0, a1, a2, a3, a4, a5, a6, a7, a8, a9), 0)
LIBETPAN2_WRAP_RET(int, mailimap_fetch_qresync, (mailimap * a0, struct mailimap_set * a1, struct mailimap_fetch_type * a2, uint64_t a3, clist ** a4, struct mailimap_qresync_vanished ** a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN2_WRAP_RET(int, mailimap_uid_fetch_qresync, (mailimap * a0, struct mailimap_set * a1, struct mailimap_fetch_type * a2, uint64_t a3, clist ** a4, struct mailimap_qresync_vanished ** a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN2_WRAP_RET(int, mailimap_has_qresync, (mailimap * a0), (a0), 0)
LIBETPAN2_WRAP_RET(struct mailimap_sort_key *, mailimap_sort_key_new, (int a0, int a1, clist * a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_VOID(mailimap_sort_key_free, (struct mailimap_sort_key * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailimap_sort_key *, mailimap_sort_key_new_arrival, (int a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_sort_key *, mailimap_sort_key_new_cc, (int a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_sort_key *, mailimap_sort_key_new_date, (int a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_sort_key *, mailimap_sort_key_new_from, (int a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_sort_key *, mailimap_sort_key_new_size, (int a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_sort_key *, mailimap_sort_key_new_subject, (int a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_sort_key *, mailimap_sort_key_new_to, (int a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_sort_key *, mailimap_sort_key_new_multiple, (clist * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(struct mailimap_sort_key *, mailimap_sort_key_new_multiple_empty, (), (), NULL)
LIBETPAN2_WRAP_RET(int, mailimap_sort_key_multiple_add, (struct mailimap_sort_key * a0, struct mailimap_sort_key * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailimap_sort, (mailimap * a0, const char * a1, struct mailimap_sort_key * a2, struct mailimap_search_key * a3, clist ** a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailimap_uid_sort, (mailimap * a0, const char * a1, struct mailimap_sort_key * a2, struct mailimap_search_key * a3, clist ** a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_VOID(mailimap_sort_result_free, (clist * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailimap_has_sort, (mailimap * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailimap_compress, (mailimap * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailimap_has_compress_deflate, (mailimap * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailimap_oauth2_authenticate, (mailimap * a0, const char * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailimap_has_xoauth2, (mailimap * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailimap_connect, (mailimap * a0, mailstream * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailimap_append, (mailimap * a0, const char * a1, struct mailimap_flag_list * a2, struct mailimap_date_time * a3, const char * a4, size_t a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN2_WRAP_RET(int, mailimap_noop, (mailimap * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailimap_logout, (mailimap * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailimap_capability, (mailimap * a0, struct mailimap_capability_data ** a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailimap_check, (mailimap * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailimap_close, (mailimap * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailimap_expunge, (mailimap * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailimap_copy, (mailimap * a0, struct mailimap_set * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailimap_uid_copy, (mailimap * a0, struct mailimap_set * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailimap_move, (mailimap * a0, struct mailimap_set * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailimap_uid_move, (mailimap * a0, struct mailimap_set * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailimap_create, (mailimap * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailimap_delete, (mailimap * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailimap_examine, (mailimap * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailimap_fetch, (mailimap * a0, struct mailimap_set * a1, struct mailimap_fetch_type * a2, clist ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimap_uid_fetch, (mailimap * a0, struct mailimap_set * a1, struct mailimap_fetch_type * a2, clist ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_VOID(mailimap_fetch_list_free, (clist * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailimap_list, (mailimap * a0, const char * a1, const char * a2, clist ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimap_login, (mailimap * a0, const char * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailimap_authenticate, (mailimap * a0, const char * a1, const char * a2, const char * a3, const char * a4, const char * a5, const char * a6, const char * a7, const char * a8), (a0, a1, a2, a3, a4, a5, a6, a7, a8), 0)
LIBETPAN2_WRAP_RET(int, mailimap_lsub, (mailimap * a0, const char * a1, const char * a2, clist ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_VOID(mailimap_list_result_free, (clist * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailimap_rename, (mailimap * a0, const char * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailimap_search, (mailimap * a0, const char * a1, struct mailimap_search_key * a2, clist ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimap_uid_search, (mailimap * a0, const char * a1, struct mailimap_search_key * a2, clist ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimap_search_literalplus, (mailimap * a0, const char * a1, struct mailimap_search_key * a2, clist ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimap_uid_search_literalplus, (mailimap * a0, const char * a1, struct mailimap_search_key * a2, clist ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_VOID(mailimap_search_result_free, (clist * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailimap_select, (mailimap * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailimap_custom_command, (mailimap * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailimap_status, (mailimap * a0, const char * a1, struct mailimap_status_att_list * a2, struct mailimap_mailbox_data_status ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailimap_store, (mailimap * a0, struct mailimap_set * a1, struct mailimap_store_att_flags * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailimap_uid_store, (mailimap * a0, struct mailimap_set * a1, struct mailimap_store_att_flags * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailimap_subscribe, (mailimap * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailimap_unsubscribe, (mailimap * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailimap_starttls, (mailimap * a0), (a0), 0)
LIBETPAN2_WRAP_RET(mailimap *, mailimap_new, (size_t a0, progress_function (*a1)), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailimap_free, (mailimap * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailimap_send_current_tag, (mailimap * a0), (a0), 0)
LIBETPAN2_WRAP_RET(char *, mailimap_read_line, (mailimap * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(int, mailimap_parse_response, (mailimap * a0, struct mailimap_response ** a1), (a0, a1), 0)
LIBETPAN2_WRAP_VOID(mailimap_set_progress_callback, (mailimap * a0, mailprogress_function (*a1), mailprogress_function (*a2), void * a3), (a0, a1, a2, a3))
LIBETPAN2_WRAP_VOID(mailimap_set_msg_att_handler, (mailimap * a0, mailimap_msg_att_handler (*a1), void * a2), (a0, a1, a2))
LIBETPAN2_WRAP_VOID(mailimap_set_msg_body_handler, (mailimap * a0, mailimap_msg_body_handler (*a1), void * a2), (a0, a1, a2))
LIBETPAN2_WRAP_VOID(mailimap_set_timeout, (mailimap * a0, time_t a1), (a0, a1))
LIBETPAN2_WRAP_RET(time_t, mailimap_get_timeout, (mailimap * a0), (a0), 0)
LIBETPAN2_WRAP_VOID(mailimap_set_logger, (mailimap * a0, void (*a1) (mailimap *, int, const char *, size_t, void *), void * a2), (a0, a1, a2))
LIBETPAN2_WRAP_RET(int, mailimap_is_163_workaround_enabled, (mailimap * a0), (a0), 0)
LIBETPAN2_WRAP_VOID(mailimap_set_163_workaround_enabled, (mailimap * a0, int a1), (a0, a1))
LIBETPAN2_WRAP_RET(int, mailimap_is_rambler_workaround_enabled, (mailimap * a0), (a0), 0)
LIBETPAN2_WRAP_VOID(mailimap_set_rambler_workaround_enabled, (mailimap * a0, int a1), (a0, a1))
LIBETPAN2_WRAP_RET(int, mailimap_is_qip_workaround_enabled, (mailimap * a0), (a0), 0)
LIBETPAN2_WRAP_VOID(mailimap_set_qip_workaround_enabled, (mailimap * a0, int a1), (a0, a1))
LIBETPAN2_WRAP_RET(int, mailimap_is_skip_malformed_fetch_response_enabled, (mailimap * a0), (a0), 0)
LIBETPAN2_WRAP_VOID(mailimap_set_skip_malformed_fetch_response_enabled, (mailimap * a0, int a1), (a0, a1))
LIBETPAN2_WRAP_RET(int, mailimap_clientid, (mailimap * a0, const char * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailimap_has_clientid, (mailimap * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailimap_hack_date_time_parse, (char * a0, struct mailimap_date_time ** a1, size_t a2, progress_function (*a3)), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(struct mailjmap_session_capability *, mailjmap_session_capability_new, (const char * a0, const char * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailjmap_session_capability_free, (struct mailjmap_session_capability * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailjmap_session_account *, mailjmap_session_account_new, (const char * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailjmap_session_account_free, (struct mailjmap_session_account * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailjmap_session_primary_account *, mailjmap_session_primary_account_new, (const char * a0, const char * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailjmap_session_primary_account_free, (struct mailjmap_session_primary_account * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailjmap_session *, mailjmap_session_new, (), (), NULL)
LIBETPAN2_WRAP_VOID(mailjmap_session_free, (struct mailjmap_session * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailjmap_blob_upload *, mailjmap_blob_upload_new, (), (), NULL)
LIBETPAN2_WRAP_VOID(mailjmap_blob_upload_free, (struct mailjmap_blob_upload * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailjmap_http_header *, mailjmap_http_header_new, (const char * a0, const char * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailjmap_http_header_free, (struct mailjmap_http_header * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailjmap_http_request *, mailjmap_http_request_new, (const char * a0, const char * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailjmap_http_request_free, (struct mailjmap_http_request * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailjmap_http_request_add_header, (struct mailjmap_http_request * a0, const char * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_http_request_set_body, (struct mailjmap_http_request * a0, const unsigned char * a1, size_t a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_http_request_set_content_type, (struct mailjmap_http_request * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_http_request_set_accept_type, (struct mailjmap_http_request * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(struct mailjmap_http_response *, mailjmap_http_response_new, (int a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailjmap_http_response_free, (struct mailjmap_http_response * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailjmap_http_response_add_header, (struct mailjmap_http_response * a0, const char * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(const char *, mailjmap_http_response_header_value, (struct mailjmap_http_response * a0, const char * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_RET(int, mailjmap_http_response_set_final_url, (struct mailjmap_http_response * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_http_transport_new_default, (struct mailjmap_http_transport ** a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_http_transport_new_curl, (struct mailjmap_http_transport ** a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_http_transport_new_nsurlsession, (struct mailjmap_http_transport ** a0), (a0), 0)
LIBETPAN2_WRAP_VOID(mailjmap_http_transport_free, (struct mailjmap_http_transport * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailjmap_http_perform, (struct mailjmap_http_transport * a0, struct mailjmap_http_request * a1, struct mailjmap_http_response ** a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(struct mailjmap_request *, mailjmap_request_new, (), (), NULL)
LIBETPAN2_WRAP_VOID(mailjmap_request_free, (struct mailjmap_request * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailjmap_request_add_capability, (struct mailjmap_request * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_request_add_call_json, (struct mailjmap_request * a0, const char * a1, mailjson_value * a2, const char * a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_request_add_call_empty, (struct mailjmap_request * a0, const char * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_request_add_string_argument, (mailjson_value * a0, const char * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_request_arguments_set_result_reference, (mailjson_value * a0, const char * a1, const char * a2, const char * a3, const char * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(const char *, mailjmap_request_method_name_for_call_id, (struct mailjmap_request * a0, const char * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_RET(int, mailjmap_request_serialize, (struct mailjmap_request * a0, mailjson_value ** a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(struct mailjmap_method_response *, mailjmap_method_response_new, (const char * a0, mailjson_value * a1, const char * a2), (a0, a1, a2), NULL)
LIBETPAN2_WRAP_VOID(mailjmap_method_response_free, (struct mailjmap_method_response * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailjmap_response *, mailjmap_response_new, (), (), NULL)
LIBETPAN2_WRAP_VOID(mailjmap_response_free, (struct mailjmap_response * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailjmap_response_parse, (const char * a0, size_t a1, struct mailjmap_response ** a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(struct mailjmap_mailbox *, mailjmap_mailbox_new, (), (), NULL)
LIBETPAN2_WRAP_VOID(mailjmap_mailbox_free, (struct mailjmap_mailbox * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailjmap_thread *, mailjmap_thread_new, (), (), NULL)
LIBETPAN2_WRAP_VOID(mailjmap_thread_free, (struct mailjmap_thread * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailjmap_email_header *, mailjmap_email_header_new, (), (), NULL)
LIBETPAN2_WRAP_VOID(mailjmap_email_header_free, (struct mailjmap_email_header * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailjmap_email_address *, mailjmap_email_address_new, (), (), NULL)
LIBETPAN2_WRAP_VOID(mailjmap_email_address_free, (struct mailjmap_email_address * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailjmap_email_body_part *, mailjmap_email_body_part_new, (), (), NULL)
LIBETPAN2_WRAP_VOID(mailjmap_email_body_part_free, (struct mailjmap_email_body_part * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailjmap_email_body_value *, mailjmap_email_body_value_new, (), (), NULL)
LIBETPAN2_WRAP_VOID(mailjmap_email_body_value_free, (struct mailjmap_email_body_value * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailjmap_email *, mailjmap_email_new, (), (), NULL)
LIBETPAN2_WRAP_VOID(mailjmap_email_free, (struct mailjmap_email * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailjmap_identity *, mailjmap_identity_new, (), (), NULL)
LIBETPAN2_WRAP_VOID(mailjmap_identity_free, (struct mailjmap_identity * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailjmap_mailbox_get_result *, mailjmap_mailbox_get_result_new, (), (), NULL)
LIBETPAN2_WRAP_VOID(mailjmap_mailbox_get_result_free, (struct mailjmap_mailbox_get_result * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailjmap_thread_get_result *, mailjmap_thread_get_result_new, (), (), NULL)
LIBETPAN2_WRAP_VOID(mailjmap_thread_get_result_free, (struct mailjmap_thread_get_result * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailjmap_email_get_result *, mailjmap_email_get_result_new, (), (), NULL)
LIBETPAN2_WRAP_VOID(mailjmap_email_get_result_free, (struct mailjmap_email_get_result * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailjmap_identity_get_result *, mailjmap_identity_get_result_new, (), (), NULL)
LIBETPAN2_WRAP_VOID(mailjmap_identity_get_result_free, (struct mailjmap_identity_get_result * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailjmap_changes_result *, mailjmap_changes_result_new, (), (), NULL)
LIBETPAN2_WRAP_VOID(mailjmap_changes_result_free, (struct mailjmap_changes_result * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailjmap_query_result *, mailjmap_query_result_new, (), (), NULL)
LIBETPAN2_WRAP_VOID(mailjmap_query_result_free, (struct mailjmap_query_result * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailjmap_query_change *, mailjmap_query_change_new, (), (), NULL)
LIBETPAN2_WRAP_VOID(mailjmap_query_change_free, (struct mailjmap_query_change * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailjmap_query_changes_result *, mailjmap_query_changes_result_new, (), (), NULL)
LIBETPAN2_WRAP_VOID(mailjmap_query_changes_result_free, (struct mailjmap_query_changes_result * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailjmap_email_query_sort_comparator *, mailjmap_email_query_sort_comparator_new, (const char * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailjmap_email_query_sort_comparator_free, (struct mailjmap_email_query_sort_comparator * a0), (a0))
LIBETPAN2_WRAP_VOID(mailjmap_email_query_sort_comparator_set_is_ascending, (struct mailjmap_email_query_sort_comparator * a0, int a1), (a0, a1))
LIBETPAN2_WRAP_RET(int, mailjmap_email_query_sort_comparator_set_collation, (struct mailjmap_email_query_sort_comparator * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(struct mailjmap_email_query_filter *, mailjmap_email_query_filter_condition_new, (), (), NULL)
LIBETPAN2_WRAP_RET(struct mailjmap_email_query_filter *, mailjmap_email_query_filter_operator_new, (const char * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailjmap_email_query_filter_free, (struct mailjmap_email_query_filter * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailjmap_email_query_filter_add_condition, (struct mailjmap_email_query_filter * a0, struct mailjmap_email_query_filter * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_email_query_filter_set_in_mailbox, (struct mailjmap_email_query_filter * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_email_query_filter_set_before, (struct mailjmap_email_query_filter * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_email_query_filter_set_after, (struct mailjmap_email_query_filter * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_VOID(mailjmap_email_query_filter_set_min_size, (struct mailjmap_email_query_filter * a0, int a1), (a0, a1))
LIBETPAN2_WRAP_VOID(mailjmap_email_query_filter_set_max_size, (struct mailjmap_email_query_filter * a0, int a1), (a0, a1))
LIBETPAN2_WRAP_RET(int, mailjmap_email_query_filter_set_has_keyword, (struct mailjmap_email_query_filter * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_email_query_filter_set_not_keyword, (struct mailjmap_email_query_filter * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_email_query_filter_set_text, (struct mailjmap_email_query_filter * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_email_query_filter_set_from, (struct mailjmap_email_query_filter * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_email_query_filter_set_to, (struct mailjmap_email_query_filter * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_email_query_filter_set_cc, (struct mailjmap_email_query_filter * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_email_query_filter_set_bcc, (struct mailjmap_email_query_filter * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_email_query_filter_set_subject, (struct mailjmap_email_query_filter * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_email_query_filter_set_body, (struct mailjmap_email_query_filter * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(struct mailjmap_import_created *, mailjmap_import_created_new, (), (), NULL)
LIBETPAN2_WRAP_VOID(mailjmap_import_created_free, (struct mailjmap_import_created * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailjmap_import_not_created *, mailjmap_import_not_created_new, (), (), NULL)
LIBETPAN2_WRAP_VOID(mailjmap_import_not_created_free, (struct mailjmap_import_not_created * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailjmap_import_result *, mailjmap_import_result_new, (), (), NULL)
LIBETPAN2_WRAP_VOID(mailjmap_import_result_free, (struct mailjmap_import_result * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailjmap_email_parse_item *, mailjmap_email_parse_item_new, (), (), NULL)
LIBETPAN2_WRAP_VOID(mailjmap_email_parse_item_free, (struct mailjmap_email_parse_item * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailjmap_email_parse_result *, mailjmap_email_parse_result_new, (), (), NULL)
LIBETPAN2_WRAP_VOID(mailjmap_email_parse_result_free, (struct mailjmap_email_parse_result * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailjmap_search_snippet *, mailjmap_search_snippet_new, (), (), NULL)
LIBETPAN2_WRAP_VOID(mailjmap_search_snippet_free, (struct mailjmap_search_snippet * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailjmap_search_snippet_get_result *, mailjmap_search_snippet_get_result_new, (), (), NULL)
LIBETPAN2_WRAP_VOID(mailjmap_search_snippet_get_result_free, (struct mailjmap_search_snippet_get_result * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailjmap_mailbox_set_item *, mailjmap_mailbox_set_item_new, (const char * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailjmap_mailbox_set_item_free, (struct mailjmap_mailbox_set_item * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailjmap_mailbox_set_item_set_name, (struct mailjmap_mailbox_set_item * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_mailbox_set_item_set_parent_id, (struct mailjmap_mailbox_set_item * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_VOID(mailjmap_mailbox_set_item_set_parent_id_null, (struct mailjmap_mailbox_set_item * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailjmap_mailbox_set_item_set_role, (struct mailjmap_mailbox_set_item * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_VOID(mailjmap_mailbox_set_item_set_role_null, (struct mailjmap_mailbox_set_item * a0), (a0))
LIBETPAN2_WRAP_VOID(mailjmap_mailbox_set_item_set_sort_order, (struct mailjmap_mailbox_set_item * a0, int a1), (a0, a1))
LIBETPAN2_WRAP_VOID(mailjmap_mailbox_set_item_set_is_subscribed, (struct mailjmap_mailbox_set_item * a0, int a1), (a0, a1))
LIBETPAN2_WRAP_RET(struct mailjmap_email_set_item *, mailjmap_email_set_item_new, (const char * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailjmap_email_set_item_free, (struct mailjmap_email_set_item * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailjmap_email_set_item_add_mailbox_id, (struct mailjmap_email_set_item * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_email_set_item_add_keyword, (struct mailjmap_email_set_item * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(struct mailjmap_email_copy_item *, mailjmap_email_copy_item_new, (const char * a0, const char * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailjmap_email_copy_item_free, (struct mailjmap_email_copy_item * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailjmap_email_copy_item_add_mailbox_id, (struct mailjmap_email_copy_item * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_email_copy_item_add_keyword, (struct mailjmap_email_copy_item * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_email_copy_item_set_received_at, (struct mailjmap_email_copy_item * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(struct mailjmap_email_submission_set_item *, mailjmap_email_submission_set_item_new, (const char * a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailjmap_email_submission_set_item_free, (struct mailjmap_email_submission_set_item * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailjmap_email_submission_delivery_status *, mailjmap_email_submission_delivery_status_new, (), (), NULL)
LIBETPAN2_WRAP_VOID(mailjmap_email_submission_delivery_status_free, (struct mailjmap_email_submission_delivery_status * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailjmap_email_submission_set_item_set_email_id, (struct mailjmap_email_submission_set_item * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_email_submission_set_item_set_identity_id, (struct mailjmap_email_submission_set_item * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_email_submission_set_item_set_send_at, (struct mailjmap_email_submission_set_item * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_email_submission_set_item_set_undo_status, (struct mailjmap_email_submission_set_item * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_email_submission_set_item_set_envelope_mail_from, (struct mailjmap_email_submission_set_item * a0, const char * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_email_submission_set_item_add_envelope_rcpt_to, (struct mailjmap_email_submission_set_item * a0, const char * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(struct mailjmap_set_created *, mailjmap_set_created_new, (), (), NULL)
LIBETPAN2_WRAP_VOID(mailjmap_set_created_free, (struct mailjmap_set_created * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailjmap_set_error *, mailjmap_set_error_new, (), (), NULL)
LIBETPAN2_WRAP_VOID(mailjmap_set_error_free, (struct mailjmap_set_error * a0), (a0))
LIBETPAN2_WRAP_RET(struct mailjmap_set_result *, mailjmap_set_result_new, (), (), NULL)
LIBETPAN2_WRAP_VOID(mailjmap_set_result_free, (struct mailjmap_set_result * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailjmap_mailbox_get, (mailjmap * a0, const char * a1, clist * a2, clist * a3, struct mailjmap_mailbox_get_result ** a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_mailbox_changes, (mailjmap * a0, const char * a1, const char * a2, struct mailjmap_changes_result ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_mailbox_query, (mailjmap * a0, const char * a1, int a2, int a3, struct mailjmap_query_result ** a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_mailbox_set, (mailjmap * a0, const char * a1, const char * a2, clist * a3, clist * a4, clist * a5, struct mailjmap_set_result ** a6), (a0, a1, a2, a3, a4, a5, a6), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_thread_get, (mailjmap * a0, const char * a1, clist * a2, struct mailjmap_thread_get_result ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_thread_changes, (mailjmap * a0, const char * a1, const char * a2, struct mailjmap_changes_result ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_email_query, (mailjmap * a0, const char * a1, int a2, int a3, struct mailjmap_query_result ** a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_email_query_with_text_filter, (mailjmap * a0, const char * a1, const char * a2, int a3, int a4, struct mailjmap_query_result ** a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_email_query_with_options, (mailjmap * a0, const char * a1, const char * a2, int a3, const char * a4, int a5, int a6, int a7, int a8, struct mailjmap_query_result ** a9), (a0, a1, a2, a3, a4, a5, a6, a7, a8, a9), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_email_query_with_sort_options, (mailjmap * a0, const char * a1, const char * a2, clist * a3, int a4, const char * a5, int a6, int a7, int a8, int a9, struct mailjmap_query_result ** a10), (a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_email_query_with_filter_options, (mailjmap * a0, const char * a1, struct mailjmap_email_query_filter * a2, clist * a3, int a4, const char * a5, int a6, int a7, int a8, int a9, struct mailjmap_query_result ** a10), (a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_email_query_changes, (mailjmap * a0, const char * a1, const char * a2, struct mailjmap_query_changes_result ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_email_query_changes_with_text_filter, (mailjmap * a0, const char * a1, const char * a2, const char * a3, struct mailjmap_query_changes_result ** a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_email_query_changes_with_options, (mailjmap * a0, const char * a1, const char * a2, const char * a3, int a4, const char * a5, int a6, int a7, struct mailjmap_query_changes_result ** a8), (a0, a1, a2, a3, a4, a5, a6, a7, a8), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_email_query_changes_with_filter_options, (mailjmap * a0, const char * a1, const char * a2, struct mailjmap_email_query_filter * a3, clist * a4, int a5, const char * a6, int a7, int a8, struct mailjmap_query_changes_result ** a9), (a0, a1, a2, a3, a4, a5, a6, a7, a8, a9), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_email_changes, (mailjmap * a0, const char * a1, const char * a2, struct mailjmap_changes_result ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_email_get, (mailjmap * a0, const char * a1, clist * a2, clist * a3, struct mailjmap_email_get_result ** a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_email_set, (mailjmap * a0, const char * a1, const char * a2, clist * a3, clist * a4, clist * a5, struct mailjmap_set_result ** a6), (a0, a1, a2, a3, a4, a5, a6), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_email_copy, (mailjmap * a0, const char * a1, const char * a2, const char * a3, clist * a4, int a5, struct mailjmap_set_result ** a6), (a0, a1, a2, a3, a4, a5, a6), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_email_import, (mailjmap * a0, const char * a1, const char * a2, const char * a3, clist * a4, clist * a5, const char * a6, struct mailjmap_import_result ** a7), (a0, a1, a2, a3, a4, a5, a6, a7), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_email_parse, (mailjmap * a0, const char * a1, clist * a2, clist * a3, clist * a4, struct mailjmap_email_parse_result ** a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_search_snippet_get, (mailjmap * a0, const char * a1, clist * a2, struct mailjmap_search_snippet_get_result ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_search_snippet_get_with_text_filter, (mailjmap * a0, const char * a1, clist * a2, const char * a3, struct mailjmap_search_snippet_get_result ** a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_search_snippet_get_with_filter, (mailjmap * a0, const char * a1, clist * a2, struct mailjmap_email_query_filter * a3, struct mailjmap_search_snippet_get_result ** a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_identity_get, (mailjmap * a0, const char * a1, clist * a2, clist * a3, struct mailjmap_identity_get_result ** a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_email_submission_set, (mailjmap * a0, const char * a1, const char * a2, clist * a3, clist * a4, clist * a5, struct mailjmap_set_result ** a6), (a0, a1, a2, a3, a4, a5, a6), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_upload, (mailjmap * a0, const char * a1, const char * a2, const char * a3, size_t a4, struct mailjmap_blob_upload ** a5), (a0, a1, a2, a3, a4, a5), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_download, (mailjmap * a0, const char * a1, const char * a2, const char * a3, const char * a4, char ** a5, size_t * a6), (a0, a1, a2, a3, a4, a5, a6), 0)
LIBETPAN2_WRAP_RET(mailjmap *, mailjmap_new, (int a0, const char * a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailjmap_free, (mailjmap * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailjmap_set_http_transport, (mailjmap * a0, struct mailjmap_http_transport * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_connect, (mailjmap * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_discover, (mailjmap * a0, const char * a1, struct mailjmap_session ** a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_login_oauth2, (mailjmap * a0, const char * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_set_oauth2_token, (mailjmap * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_set_timeout, (mailjmap * a0, time_t a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_get_last_http_status, (mailjmap * a0), (a0), 0)
LIBETPAN2_WRAP_RET(const char *, mailjmap_get_last_error_message, (mailjmap * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(const char *, mailjmap_get_last_problem_type, (mailjmap * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(const char *, mailjmap_get_last_method_name, (mailjmap * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(const char *, mailjmap_get_last_method_call_id, (mailjmap * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(const char *, mailjmap_get_last_method_error_type, (mailjmap * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(const char *, mailjmap_get_last_method_error_description, (mailjmap * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(int, mailjmap_get_session, (mailjmap * a0, struct mailjmap_session ** a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailjmap_call, (mailjmap * a0, struct mailjmap_request * a1, struct mailjmap_response ** a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, newsnntp_socket_connect, (newsnntp * a0, const char * a1, uint16_t a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, newsnntp_ssl_connect, (newsnntp * a0, const char * a1, uint16_t a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, newsnntp_ssl_connect_with_callback, (newsnntp * a0, const char * a1, uint16_t a2, void (*a3) (struct mailstream_ssl_context *, void *), void * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(newsnntp *, newsnntp_new, (size_t a0, progress_function (*a1)), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(newsnntp_free, (newsnntp * a0), (a0))
LIBETPAN2_WRAP_VOID(newsnntp_set_logger, (newsnntp * a0, void (*a1) (newsnntp *, int, const char *, size_t, void *), void * a2), (a0, a1, a2))
LIBETPAN2_WRAP_VOID(newsnntp_set_progress_callback, (newsnntp * a0, mailprogress_function (*a1), void * a2), (a0, a1, a2))
LIBETPAN2_WRAP_VOID(newsnntp_set_timeout, (newsnntp * a0, time_t a1), (a0, a1))
LIBETPAN2_WRAP_RET(time_t, newsnntp_get_timeout, (newsnntp * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, newsnntp_connect, (newsnntp * a0, mailstream * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, newsnntp_quit, (newsnntp * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, newsnntp_head, (newsnntp * a0, uint32_t a1, char ** a2, size_t * a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_VOID(newsnntp_head_free, (char * a0), (a0))
LIBETPAN2_WRAP_RET(int, newsnntp_article, (newsnntp * a0, uint32_t a1, char ** a2, size_t * a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, newsnntp_article_by_message_id, (newsnntp * a0, char * a1, char ** a2, size_t * a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_VOID(newsnntp_article_free, (char * a0), (a0))
LIBETPAN2_WRAP_RET(int, newsnntp_body, (newsnntp * a0, uint32_t a1, char ** a2, size_t * a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_VOID(newsnntp_body_free, (char * a0), (a0))
LIBETPAN2_WRAP_RET(int, newsnntp_mode_reader, (newsnntp * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, newsnntp_date, (newsnntp * a0, struct tm * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, newsnntp_authinfo_username, (newsnntp * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, newsnntp_authinfo_password, (newsnntp * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, newsnntp_post, (newsnntp * a0, const char * a1, size_t a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, newsnntp_group, (newsnntp * a0, const char * a1, struct newsnntp_group_info ** a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_VOID(newsnntp_group_free, (struct newsnntp_group_info * a0), (a0))
LIBETPAN2_WRAP_RET(int, newsnntp_list, (newsnntp * a0, clist ** a1), (a0, a1), 0)
LIBETPAN2_WRAP_VOID(newsnntp_list_free, (clist * a0), (a0))
LIBETPAN2_WRAP_RET(int, newsnntp_list_overview_fmt, (newsnntp * a0, clist ** a1), (a0, a1), 0)
LIBETPAN2_WRAP_VOID(newsnntp_list_overview_fmt_free, (clist * a0), (a0))
LIBETPAN2_WRAP_RET(int, newsnntp_list_active, (newsnntp * a0, const char * a1, clist ** a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_VOID(newsnntp_list_active_free, (clist * a0), (a0))
LIBETPAN2_WRAP_RET(int, newsnntp_list_active_times, (newsnntp * a0, clist ** a1), (a0, a1), 0)
LIBETPAN2_WRAP_VOID(newsnntp_list_active_times_free, (clist * a0), (a0))
LIBETPAN2_WRAP_RET(int, newsnntp_list_distribution, (newsnntp * a0, clist ** a1), (a0, a1), 0)
LIBETPAN2_WRAP_VOID(newsnntp_list_distribution_free, (clist * a0), (a0))
LIBETPAN2_WRAP_RET(int, newsnntp_list_distrib_pats, (newsnntp * a0, clist ** a1), (a0, a1), 0)
LIBETPAN2_WRAP_VOID(newsnntp_list_distrib_pats_free, (clist * a0), (a0))
LIBETPAN2_WRAP_RET(int, newsnntp_list_newsgroups, (newsnntp * a0, const char * a1, clist ** a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_VOID(newsnntp_list_newsgroups_free, (clist * a0), (a0))
LIBETPAN2_WRAP_RET(int, newsnntp_list_subscriptions, (newsnntp * a0, clist ** a1), (a0, a1), 0)
LIBETPAN2_WRAP_VOID(newsnntp_list_subscriptions_free, (clist * a0), (a0))
LIBETPAN2_WRAP_RET(int, newsnntp_listgroup, (newsnntp * a0, const char * a1, clist ** a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_VOID(newsnntp_listgroup_free, (clist * a0), (a0))
LIBETPAN2_WRAP_RET(int, newsnntp_xhdr_single, (newsnntp * a0, const char * a1, uint32_t a2, clist ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, newsnntp_xhdr_range, (newsnntp * a0, const char * a1, uint32_t a2, uint32_t a3, clist ** a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_VOID(newsnntp_xhdr_free, (clist * a0), (a0))
LIBETPAN2_WRAP_RET(int, newsnntp_xover_single, (newsnntp * a0, uint32_t a1, struct newsnntp_xover_resp_item ** a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, newsnntp_xover_range, (newsnntp * a0, uint32_t a1, uint32_t a2, clist ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_VOID(xover_resp_item_free, (struct newsnntp_xover_resp_item * a0), (a0))
LIBETPAN2_WRAP_VOID(newsnntp_xover_resp_list_free, (clist * a0), (a0))
LIBETPAN2_WRAP_RET(int, newsnntp_authinfo_generic, (newsnntp * a0, const char * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(struct mailpgp *, mailpgp_new, (), (), NULL)
LIBETPAN2_WRAP_VOID(mailpgp_free, (struct mailpgp * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailpgp_set_passphrase_callback, (struct mailpgp * a0, mailpgp_passphrase_callback a1, void * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailpgp_add_public_key_file, (struct mailpgp * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailpgp_add_secret_key_file, (struct mailpgp * a0, const char * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailpgp_add_public_key, (struct mailpgp * a0, const char * a1, size_t a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailpgp_add_secret_key, (struct mailpgp * a0, const char * a1, size_t a2, const char * a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailpgp_is_signed, (struct mailmime * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailpgp_is_encrypted, (struct mailmime * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailpgp_is_key, (struct mailmime * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailpgp_is_pgp, (struct mailmime * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailpgp_message_verify, (struct mailpgp * a0, const char * a1, size_t a2, struct mailpgp_result ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailpgp_verify, (struct mailpgp * a0, const char * a1, size_t a2, struct mailmime * a3, struct mailpgp_result ** a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailpgp_message_decrypt, (struct mailpgp * a0, const char * a1, size_t a2, struct mailmime ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailpgp_decrypt, (struct mailpgp * a0, const char * a1, size_t a2, struct mailmime * a3, struct mailmime ** a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailpgp_sign, (struct mailpgp * a0, struct mailmime * a1, const char * a2, struct mailmime ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailpgp_encrypt, (struct mailpgp * a0, struct mailmime * a1, const char ** a2, unsigned int a3, struct mailmime ** a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailpgp_message_extract_fingerprints, (struct mailpgp * a0, const char * a1, size_t a2, struct mailpgp_fingerprint_result ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailpgp_extract_fingerprints, (struct mailpgp * a0, const char * a1, size_t a2, struct mailmime * a3, struct mailpgp_fingerprint_result ** a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailpgp_message_extract_public_keys, (struct mailpgp * a0, const char * a1, size_t a2, struct mailpgp_key_list ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailpgp_extract_public_keys, (struct mailpgp * a0, const char * a1, size_t a2, struct mailmime * a3, struct mailpgp_key_list ** a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailpgp_result_status, (struct mailpgp_result * a0), (a0), 0)
LIBETPAN2_WRAP_RET(const char *, mailpgp_result_error, (struct mailpgp_result * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(unsigned int, mailpgp_result_signer_count, (struct mailpgp_result * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailpgp_result_signed_by_address, (struct mailpgp_result * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailpgp_result_get_signer, (struct mailpgp_result * a0, unsigned int a1, struct mailpgp_key ** a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_VOID(mailpgp_result_free, (struct mailpgp_result * a0), (a0))
LIBETPAN2_WRAP_RET(unsigned int, mailpgp_fingerprint_count, (struct mailpgp_fingerprint_result * a0), (a0), 0)
LIBETPAN2_WRAP_RET(const char *, mailpgp_fingerprint_value, (struct mailpgp_fingerprint_result * a0, unsigned int a1), (a0, a1), NULL)
LIBETPAN2_WRAP_RET(int, mailpgp_fingerprint_source, (struct mailpgp_fingerprint_result * a0, unsigned int a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailpgp_fingerprint_is_verified, (struct mailpgp_fingerprint_result * a0, unsigned int a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(const char *, mailpgp_fingerprint_key_id, (struct mailpgp_fingerprint_result * a0, unsigned int a1), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailpgp_fingerprint_result_free, (struct mailpgp_fingerprint_result * a0), (a0))
LIBETPAN2_WRAP_RET(unsigned int, mailpgp_key_list_count, (struct mailpgp_key_list * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailpgp_key_list_get, (struct mailpgp_key_list * a0, unsigned int a1, struct mailpgp_key ** a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_VOID(mailpgp_key_list_free, (struct mailpgp_key_list * a0), (a0))
LIBETPAN2_WRAP_RET(const char *, mailpgp_key_email, (struct mailpgp_key * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(const char *, mailpgp_key_name, (struct mailpgp_key * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(const char *, mailpgp_key_user_id, (struct mailpgp_key * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(const char *, mailpgp_key_fingerprint, (struct mailpgp_key * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(const char *, mailpgp_key_key_id, (struct mailpgp_key * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(const char *, mailpgp_key_algorithm, (struct mailpgp_key * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(int, mailpgp_key_is_expired, (struct mailpgp_key * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailpgp_key_is_revoked, (struct mailpgp_key * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailpgp_key_export_armored, (struct mailpgp_key * a0, char ** a1, size_t * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_VOID(mailpgp_key_free, (struct mailpgp_key * a0), (a0))
LIBETPAN2_WRAP_VOID(mailpgp_mime_free, (struct mailmime * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailpop3_login_apop, (mailpop3 * a0, const char * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailpop3_login, (mailpop3 * a0, const char * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailpop3_header, (mailpop3 * a0, uint32_t a1, char ** a2, size_t * a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_VOID(mailpop3_header_free, (char * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailpop3_socket_connect, (mailpop3 * a0, const char * a1, uint16_t a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailpop3_socket_starttls, (mailpop3 * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailpop3_socket_starttls_with_callback, (mailpop3 * a0, void (*a1) (struct mailstream_ssl_context *, void *), void * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailpop3_socket_starttls_with_server_name, (mailpop3 * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailpop3_socket_starttls_with_server_name_callback, (mailpop3 * a0, const char * a1, void (*a2) (struct mailstream_ssl_context *, void *), void * a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailpop3_ssl_connect, (mailpop3 * a0, const char * a1, uint16_t a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailpop3_ssl_connect_with_callback, (mailpop3 * a0, const char * a1, uint16_t a2, void (*a3) (struct mailstream_ssl_context *, void *), void * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(mailpop3 *, mailpop3_new, (size_t a0, progress_function (*a1)), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailpop3_free, (mailpop3 * a0), (a0))
LIBETPAN2_WRAP_VOID(mailpop3_set_timeout, (mailpop3 * a0, time_t a1), (a0, a1))
LIBETPAN2_WRAP_RET(time_t, mailpop3_get_timeout, (mailpop3 * a0), (a0), 0)
LIBETPAN2_WRAP_VOID(mailpop3_set_progress_callback, (mailpop3 * a0, mailprogress_function (*a1), void * a2), (a0, a1, a2))
LIBETPAN2_WRAP_RET(int, mailpop3_connect, (mailpop3 * a0, mailstream * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailpop3_quit, (mailpop3 * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailpop3_apop, (mailpop3 * a0, const char * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailpop3_user, (mailpop3 * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailpop3_pass, (mailpop3 * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailpop3_list, (mailpop3 * a0, carray ** a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailpop3_retr, (mailpop3 * a0, unsigned int a1, char ** a2, size_t * a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailpop3_top, (mailpop3 * a0, unsigned int a1, unsigned int a2, char ** a3, size_t * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailpop3_dele, (mailpop3 * a0, unsigned int a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailpop3_noop, (mailpop3 * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailpop3_rset, (mailpop3 * a0), (a0), 0)
LIBETPAN2_WRAP_VOID(mailpop3_top_free, (char * a0), (a0))
LIBETPAN2_WRAP_VOID(mailpop3_retr_free, (char * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailpop3_get_msg_info, (mailpop3 * a0, unsigned int a1, struct mailpop3_msg_info ** a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailpop3_capa, (mailpop3 * a0, clist ** a1), (a0, a1), 0)
LIBETPAN2_WRAP_VOID(mailpop3_capa_resp_free, (clist * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailpop3_stat, (mailpop3 * a0, struct mailpop3_stat_response ** a1), (a0, a1), 0)
LIBETPAN2_WRAP_VOID(mailpop3_stat_resp_free, (struct mailpop3_stat_response * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailpop3_stls, (mailpop3 * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailpop3_auth, (mailpop3 * a0, const char * a1, const char * a2, const char * a3, const char * a4, const char * a5, const char * a6, const char * a7, const char * a8), (a0, a1, a2, a3, a4, a5, a6, a7, a8), 0)
LIBETPAN2_WRAP_VOID(mailpop3_set_logger, (mailpop3 * a0, void (*a1) (mailpop3 *, int, const char *, size_t, void *), void * a2), (a0, a1, a2))
LIBETPAN2_WRAP_RET(struct mailsmime *, mailsmime_new, (), (), NULL)
LIBETPAN2_WRAP_RET(struct mailsmime *, mailsmime_new_with_backend, (enum mailsmime_backend a0), (a0), NULL)
LIBETPAN2_WRAP_VOID(mailsmime_free, (struct mailsmime * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailsmime_add_trusted_cert_file, (struct mailsmime * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailsmime_add_cert_file, (struct mailsmime * a0, const char * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailsmime_set_private_key_file, (struct mailsmime * a0, const char * a1, const char * a2, const char * a3, const char * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailsmime_set_passphrase_callback, (struct mailsmime * a0, mailsmime_passphrase_callback a1, void * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailsmime_is_signed, (struct mailmime * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailsmime_is_encrypted, (struct mailmime * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailsmime_is_smime, (struct mailmime * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailsmime_sign, (struct mailsmime * a0, struct mailmime * a1, const char * a2, struct mailmime ** a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailsmime_verify, (struct mailsmime * a0, struct mailmime * a1, struct mailsmime_result ** a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailsmime_encrypt, (struct mailsmime * a0, struct mailmime * a1, const char ** a2, unsigned int a3, struct mailmime ** a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailsmime_decrypt, (struct mailsmime * a0, struct mailmime * a1, struct mailmime ** a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_VOID(mailsmime_mime_free, (struct mailmime * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailsmime_result_status, (struct mailsmime_result * a0), (a0), 0)
LIBETPAN2_WRAP_RET(const char *, mailsmime_result_error, (struct mailsmime_result * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(unsigned int, mailsmime_result_signer_count, (struct mailsmime_result * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailsmime_result_signed_by_address, (struct mailsmime_result * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailsmime_result_signed_by_from, (struct mailsmime_result * a0, struct mailimf_fields * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(struct mailmime *, mailsmime_result_get_signed_mime, (struct mailsmime_result * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(int, mailsmime_result_get_signer, (struct mailsmime_result * a0, unsigned int a1, struct mailsmime_certificate ** a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_VOID(mailsmime_result_free, (struct mailsmime_result * a0), (a0))
LIBETPAN2_WRAP_RET(const char *, mailsmime_certificate_email, (struct mailsmime_certificate * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(const char *, mailsmime_certificate_name, (struct mailsmime_certificate * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(const char *, mailsmime_certificate_subject, (struct mailsmime_certificate * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(const char *, mailsmime_certificate_issuer, (struct mailsmime_certificate * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(const char *, mailsmime_certificate_not_before, (struct mailsmime_certificate * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(const char *, mailsmime_certificate_not_after, (struct mailsmime_certificate * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(const char *, mailsmime_certificate_fingerprint_sha256, (struct mailsmime_certificate * a0), (a0), NULL)
LIBETPAN2_WRAP_RET(int, mailsmime_certificate_export_pem, (struct mailsmime_certificate * a0, char ** a1, size_t * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_VOID(mailsmime_certificate_free, (struct mailsmime_certificate * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailsmtp_init, (mailsmtp * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailsmtp_init_with_ip, (mailsmtp * a0, int a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailesmtp_send, (mailsmtp * a0, const char * a1, int a2, const char * a3, clist * a4, const char * a5, size_t a6), (a0, a1, a2, a3, a4, a5, a6), 0)
LIBETPAN2_WRAP_RET(int, mailesmtp_send_quit, (mailsmtp * a0, const char * a1, int a2, const char * a3, clist * a4, const char * a5, size_t a6), (a0, a1, a2, a3, a4, a5, a6), 0)
LIBETPAN2_WRAP_RET(int, mailesmtp_send_quit_no_disconnect, (mailsmtp * a0, const char * a1, int a2, const char * a3, clist * a4, const char * a5, size_t a6), (a0, a1, a2, a3, a4, a5, a6), 0)
LIBETPAN2_WRAP_RET(int, mailsmtp_send, (mailsmtp * a0, const char * a1, clist * a2, const char * a3, size_t a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(clist *, esmtp_address_list_new, (), (), NULL)
LIBETPAN2_WRAP_RET(int, esmtp_address_list_add, (clist * a0, char * a1, int a2, char * a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_VOID(esmtp_address_list_free, (clist * a0), (a0))
LIBETPAN2_WRAP_RET(clist *, smtp_address_list_new, (), (), NULL)
LIBETPAN2_WRAP_RET(int, smtp_address_list_add, (clist * a0, char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_VOID(smtp_address_list_free, (clist * a0), (a0))
LIBETPAN2_WRAP_RET(int, mailsmtp_socket_connect, (mailsmtp * a0, const char * a1, uint16_t a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailsmtp_socket_starttls, (mailsmtp * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailsmtp_socket_starttls_with_callback, (mailsmtp * a0, void (*a1) (struct mailstream_ssl_context *, void *), void * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailsmtp_socket_starttls_with_server_name, (mailsmtp * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailsmtp_socket_starttls_with_server_name_callback, (mailsmtp * a0, const char * a1, void (*a2) (struct mailstream_ssl_context *, void *), void * a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailsmtp_ssl_connect, (mailsmtp * a0, const char * a1, uint16_t a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailsmtp_ssl_connect_with_callback, (mailsmtp * a0, const char * a1, uint16_t a2, void (*a3) (struct mailstream_ssl_context *, void *), void * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailsmtp_oauth2_authenticate, (mailsmtp * a0, const char * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailsmtp_oauth2_outlook_authenticate, (mailsmtp * a0, const char * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(mailsmtp *, mailsmtp_new, (size_t a0, progress_function (*a1)), (a0, a1), NULL)
LIBETPAN2_WRAP_VOID(mailsmtp_free, (mailsmtp * a0), (a0))
LIBETPAN2_WRAP_VOID(mailsmtp_set_timeout, (mailsmtp * a0, time_t a1), (a0, a1))
LIBETPAN2_WRAP_RET(time_t, mailsmtp_get_timeout, (mailsmtp * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailsmtp_connect, (mailsmtp * a0, mailstream * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailsmtp_quit, (mailsmtp * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailsmtp_auth, (mailsmtp * a0, const char * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailsmtp_auth_type, (mailsmtp * a0, const char * a1, const char * a2, int a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailsmtp_helo, (mailsmtp * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailsmtp_helo_with_ip, (mailsmtp * a0, int a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailsmtp_mail, (mailsmtp * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailsmtp_rcpt, (mailsmtp * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailsmtp_data, (mailsmtp * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailsmtp_data_message, (mailsmtp * a0, const char * a1, size_t a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, maillmtp_data_message, (mailsmtp * a0, const char * a1, size_t a2, clist * a3, int * a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailsmtp_data_message_quit, (mailsmtp * a0, const char * a1, size_t a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailsmtp_data_message_quit_no_disconnect, (mailsmtp * a0, const char * a1, size_t a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailesmtp_lhlo, (mailsmtp * a0, const char * a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailesmtp_ehlo, (mailsmtp * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailesmtp_ehlo_with_ip, (mailsmtp * a0, int a1), (a0, a1), 0)
LIBETPAN2_WRAP_RET(int, mailesmtp_mail, (mailsmtp * a0, const char * a1, int a2, const char * a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailesmtp_mail_size, (mailsmtp * a0, const char * a1, int a2, const char * a3, size_t a4), (a0, a1, a2, a3, a4), 0)
LIBETPAN2_WRAP_RET(int, mailesmtp_rcpt, (mailsmtp * a0, const char * a1, int a2, const char * a3), (a0, a1, a2, a3), 0)
LIBETPAN2_WRAP_RET(int, mailesmtp_clientid, (mailsmtp * a0, const char * a1, const char * a2), (a0, a1, a2), 0)
LIBETPAN2_WRAP_RET(int, mailesmtp_starttls, (mailsmtp * a0), (a0), 0)
LIBETPAN2_WRAP_RET(const char *, mailsmtp_strerror, (int a0), (a0), NULL)
LIBETPAN2_WRAP_RET(int, mailesmtp_auth_sasl, (mailsmtp * a0, const char * a1, const char * a2, const char * a3, const char * a4, const char * a5, const char * a6, const char * a7, const char * a8), (a0, a1, a2, a3, a4, a5, a6, a7, a8), 0)
LIBETPAN2_WRAP_RET(int, mailsmtp_noop, (mailsmtp * a0), (a0), 0)
LIBETPAN2_WRAP_RET(int, mailsmtp_reset, (mailsmtp * a0), (a0), 0)
LIBETPAN2_WRAP_VOID(mailsmtp_set_progress_callback, (mailsmtp * a0, mailprogress_function (*a1), void * a2), (a0, a1, a2))
LIBETPAN2_WRAP_VOID(mailsmtp_set_logger, (mailsmtp * a0, void (*a1) (mailsmtp *, int, const char *, size_t, void *), void * a2), (a0, a1, a2))
LIBETPAN2_WRAP_RET(int, libetpan_get_version_major, (), (), 0)
LIBETPAN2_WRAP_RET(int, libetpan_get_version_minor, (), (), 0)
LIBETPAN2_WRAP_RET(int, libetpan_get_version_micro, (), (), 0)

/* ============================================================================
 * libetpan2_dyn.c end
 * ========================================================================== */
