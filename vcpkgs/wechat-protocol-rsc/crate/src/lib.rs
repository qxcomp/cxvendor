// Comprehensive C ABI over agent-wechat wechat-protocol.
//
// Design:
//   - stateful lifecycle/login/account calls are typed C functions;
//   - the large account-operation surface goes through `wp_call(client,
//     method, args_json)`, which returns a JSON value (or NULL + last error);
//   - binary inputs are base64 strings; binary outputs are
//     {"bytes_b64": "..."}.
//
// The wrapper owns one multi-thread Tokio runtime per client and drives every
// async call with `block_on`. Calls must not be made from inside that runtime.

#![allow(non_camel_case_types)]

use std::ffi::{CStr, CString};
use std::os::raw::{c_char, c_uint};
use std::ptr;
use std::sync::{Arc, Mutex};
use std::time::Duration;

use anyhow::{anyhow, bail, Result};
use base64::engine::general_purpose::STANDARD as B64;
use base64::Engine;
use serde::de::DeserializeOwned;
use serde_json::{json, Value};

use wechat_protocol::contact_sync::ContactSyncBatch;
use wechat_protocol::custom_stickers::{CustomStickerMutation, CustomStickerPage};
use wechat_protocol::file_upload::FileUploadReservation;
use wechat_protocol::forward::AppMsgSendParams;
use wechat_protocol::media::{
    CdnConfig, LargeCdnRoute, UploadedImage, UploadedMedia, UploadedVideo,
};
use wechat_protocol::media_send::MediaSendResult;
use wechat_protocol::sticker_packs::{
    StickerPackCaptions, StickerPackDetail, StickerPackFeed, StickerPackPage,
};
use wechat_protocol::sticker_send::StickerSendChunk;
use wechat_protocol::transport::{ProtocolTransport, TokioSpawner};
use wechat_protocol::{
    AcceptContactRequest, AccountIdentity, AccountState, AppAttachChunk, AppAttachRequest,
    AsyncPushConnection, AvatarBytes, ContactLookup, ContactRequestReply, ContactSearchResult,
    DeviceProfile, GroupMetadataPage, GroupMutationReply, GroupRpc, Heartbeat, InitContactPage,
    LoginAttempt, MessageRecall, NativeClient, NativeOptions, OpenImContact, RoomRoster,
    SendContactRequest, SessionReadNotification, SyncBatch, TextSendOptions, TextSendResult,
    VoiceChunk,
};

// ---------------------------------------------------------------------------
// client handle
// ---------------------------------------------------------------------------

struct wp_client {
    // Declared before `client`/`rt` so the push connection and client drop
    // before the runtime they borrow.
    push: Mutex<Option<AsyncPushConnection>>,
    client: NativeClient,
    rt: tokio::runtime::Runtime,
    last_error: Mutex<CString>,
}

static INIT_ERROR: Mutex<String> = Mutex::new(String::new());

fn set_global_error(message: &str) {
    if let Ok(mut slot) = INIT_ERROR.lock() {
        *slot = message.replace('\0', " ");
    }
}

impl wp_client {
    fn new(rt: tokio::runtime::Runtime, client: NativeClient) -> Self {
        Self {
            push: Mutex::new(None),
            client,
            rt,
            last_error: Mutex::new(CString::new("").unwrap()),
        }
    }

    fn clear_error(&self) {
        if let Ok(mut slot) = self.last_error.lock() {
            *slot = CString::new("").unwrap();
        }
    }

    fn set_error(&self, message: &str) {
        if let Ok(mut slot) = self.last_error.lock() {
            *slot = CString::new(message.replace('\0', " ")).unwrap();
        }
    }

    fn fail(&self, message: &str) -> *mut c_char {
        self.set_error(message);
        ptr::null_mut()
    }

    fn ok_value(&self, value: Value) -> *mut c_char {
        self.clear_error();
        to_c_string(&value.to_string())
    }
}

// ---------------------------------------------------------------------------
// construction helpers
// ---------------------------------------------------------------------------

fn make_transport(rt: &tokio::runtime::Runtime) -> Result<ProtocolTransport> {
    Ok(ProtocolTransport::native()?.with_spawner(Arc::new(TokioSpawner::new(rt.handle().clone()))))
}

fn parse_options(value: &Value) -> NativeOptions {
    let mut options = NativeOptions::default();
    if let Value::Object(map) = value {
        if let Some(v) = map.get("long_host").and_then(Value::as_str) {
            options.long_host = v.to_string();
        }
        if let Some(v) = map.get("short_host").and_then(Value::as_str) {
            options.short_host = v.to_string();
        }
        if let Some(v) = map.get("timeout_secs").and_then(Value::as_u64) {
            options.timeout = Duration::from_secs(v);
        }
        if let Some(v) = map.get("receive_budget").and_then(Value::as_u64) {
            options.receive_budget = v as usize;
        }
    }
    options
}

fn build_login_client(options: &Value) -> Result<wp_client> {
    let rt = tokio::runtime::Runtime::new().map_err(|e| anyhow!("tokio runtime: {e}"))?;
    let transport = make_transport(&rt)?;
    let client = NativeClient::with_transport(parse_options(options), transport)?;
    Ok(wp_client::new(rt, client))
}

fn build_account_client(state: AccountState, options: &Value) -> Result<wp_client> {
    let rt = tokio::runtime::Runtime::new().map_err(|e| anyhow!("tokio runtime: {e}"))?;
    let transport = make_transport(&rt)?;
    let client =
        NativeClient::from_account_with_transport(state, parse_options(options), transport)?;
    Ok(wp_client::new(rt, client))
}

// ---------------------------------------------------------------------------
// C string / JSON helpers
// ---------------------------------------------------------------------------

fn to_c_string(value: &str) -> *mut c_char {
    match CString::new(value) {
        Ok(value) => value.into_raw(),
        Err(_) => ptr::null_mut(),
    }
}

unsafe fn cstr<'a>(value: *const c_char) -> Option<&'a str> {
    if value.is_null() {
        None
    } else {
        CStr::from_ptr(value).to_str().ok()
    }
}

unsafe fn json_arg(value: *const c_char) -> Result<Value> {
    match cstr(value) {
        None => Ok(Value::Object(Default::default())),
        Some(text) if text.trim().is_empty() => Ok(Value::Object(Default::default())),
        Some(text) => Ok(serde_json::from_str(text)?),
    }
}

unsafe fn b64_cstr(value: *const c_char) -> Result<Vec<u8>> {
    match cstr(value) {
        None => Ok(Vec::new()),
        Some(text) if text.is_empty() => Ok(Vec::new()),
        Some(text) => Ok(B64
            .decode(text)
            .map_err(|e| anyhow!("cursor is not valid base64: {e}"))?),
    }
}

fn field<'a>(value: &'a Value, key: &str) -> Result<&'a Value> {
    value
        .get(key)
        .ok_or_else(|| anyhow!("missing field `{key}`"))
}

fn str_arg<'a>(value: &'a Value, key: &str) -> Result<&'a str> {
    field(value, key)?
        .as_str()
        .ok_or_else(|| anyhow!("field `{key}` must be a string"))
}

fn u32_arg(value: &Value, key: &str) -> Result<u32> {
    field(value, key)?
        .as_u64()
        .and_then(|n| u32::try_from(n).ok())
        .ok_or_else(|| anyhow!("field `{key}` must be a u32"))
}

fn u64_arg(value: &Value, key: &str) -> Result<u64> {
    field(value, key)?
        .as_u64()
        .ok_or_else(|| anyhow!("field `{key}` must be a u64"))
}

fn usize_arg(value: &Value, key: &str) -> Result<usize> {
    field(value, key)?
        .as_u64()
        .and_then(|n| usize::try_from(n).ok())
        .ok_or_else(|| anyhow!("field `{key}` must be a usize"))
}

fn bool_arg(value: &Value, key: &str) -> Result<bool> {
    field(value, key)?
        .as_bool()
        .ok_or_else(|| anyhow!("field `{key}` must be a bool"))
}

fn string_list_arg(value: &Value, key: &str) -> Result<Vec<String>> {
    let array = field(value, key)?
        .as_array()
        .ok_or_else(|| anyhow!("field `{key}` must be an array"))?;
    array
        .iter()
        .map(|item| {
            item.as_str()
                .map(str::to_string)
                .ok_or_else(|| anyhow!("field `{key}` must be an array of strings"))
        })
        .collect()
}

fn bytes_arg(value: &Value, key: &str) -> Result<Vec<u8>> {
    let encoded = str_arg(value, key)?;
    B64.decode(encoded)
        .map_err(|e| anyhow!("field `{key}` is not valid base64: {e}"))
}

fn obj_arg<T: DeserializeOwned>(value: &Value, key: &str) -> Result<T> {
    serde_json::from_value(field(value, key)?.clone()).map_err(|e| anyhow!("field `{key}`: {e}"))
}

fn optional_obj_arg<T: DeserializeOwned>(value: &Value, key: &str) -> Result<Option<T>> {
    match value.get(key) {
        None | Some(Value::Null) => Ok(None),
        Some(_) => Ok(Some(obj_arg(value, key)?)),
    }
}

fn bytes_result(raw: Vec<u8>) -> Value {
    json!({ "bytes_b64": B64.encode(raw) })
}

fn large_route(value: &str) -> Result<LargeCdnRoute> {
    match value.replace('-', "_").as_str() {
        "upload" => Ok(LargeCdnRoute::Upload),
        "download" => Ok(LargeCdnRoute::Download),
        "video_download" => Ok(LargeCdnRoute::VideoDownload),
        _ => bail!("unknown large CDN route `{value}`"),
    }
}

fn sticker_feed(value: &str) -> Result<StickerPackFeed> {
    match value {
        "catalog" => Ok(StickerPackFeed::Catalog),
        "added" => Ok(StickerPackFeed::Added),
        _ => bail!("unknown sticker pack feed `{value}`"),
    }
}

fn run_value<F>(client: &wp_client, call: F) -> *mut c_char
where
    F: FnOnce() -> Result<Value>,
{
    match call() {
        Ok(value) => client.ok_value(value),
        Err(error) => client.fail(&error.to_string()),
    }
}

// ---------------------------------------------------------------------------
// helpers: version / wire
// ---------------------------------------------------------------------------

#[no_mangle]
pub extern "C" fn wp_version() -> *mut c_char {
    to_c_string(env!("CARGO_PKG_VERSION"))
}

#[no_mangle]
pub extern "C" fn wp_engine_name() -> *mut c_char {
    to_c_string("wechat-protocol")
}

#[no_mangle]
pub extern "C" fn wp_max_message_bytes() -> usize {
    wechat_protocol::MAX_MESSAGE_BYTES
}

/// # Safety
/// `task_id` must point to at least `len` readable bytes, or be NULL with len 0.
#[no_mangle]
pub unsafe extern "C" fn wp_client_message_id(task_id: *const c_char, len: usize) -> c_uint {
    let bytes: &[u8] = if task_id.is_null() || len == 0 {
        &[]
    } else {
        std::slice::from_raw_parts(task_id as *const u8, len)
    };
    wechat_protocol::wire::client_message_id(bytes)
}

#[no_mangle]
pub extern "C" fn wp_free_string(value: *mut c_char) {
    if !value.is_null() {
        unsafe {
            drop(CString::from_raw(value));
        }
    }
}

#[no_mangle]
pub extern "C" fn wp_last_init_error() -> *mut c_char {
    let message = INIT_ERROR
        .lock()
        .map(|slot| slot.clone())
        .unwrap_or_default();
    to_c_string(&message)
}

#[no_mangle]
pub unsafe extern "C" fn wp_last_error(client: *const wp_client) -> *const c_char {
    match client.as_ref() {
        Some(client) => match client.last_error.lock() {
            Ok(slot) => slot.as_ptr(),
            Err(_) => ptr::null(),
        },
        None => ptr::null(),
    }
}

// ---------------------------------------------------------------------------
// lifecycle / account
// ---------------------------------------------------------------------------

#[no_mangle]
pub unsafe extern "C" fn wp_client_new(options_json: *const c_char) -> *mut wp_client {
    let options = match json_arg(options_json) {
        Ok(value) => value,
        Err(error) => {
            set_global_error(&error.to_string());
            return ptr::null_mut();
        }
    };
    match build_login_client(&options) {
        Ok(client) => Box::into_raw(Box::new(client)),
        Err(error) => {
            set_global_error(&error.to_string());
            ptr::null_mut()
        }
    }
}

#[no_mangle]
pub unsafe extern "C" fn wp_client_from_account(
    state_json: *const c_char,
    options_json: *const c_char,
) -> *mut wp_client {
    let state = match json_arg(state_json)
        .and_then(|value| serde_json::from_value::<AccountState>(value).map_err(Into::into))
    {
        Ok(state) => state,
        Err(error) => {
            set_global_error(&error.to_string());
            return ptr::null_mut();
        }
    };
    let options = match json_arg(options_json) {
        Ok(value) => value,
        Err(error) => {
            set_global_error(&error.to_string());
            return ptr::null_mut();
        }
    };
    match build_account_client(state, &options) {
        Ok(client) => Box::into_raw(Box::new(client)),
        Err(error) => {
            set_global_error(&error.to_string());
            ptr::null_mut()
        }
    }
}

#[no_mangle]
pub unsafe extern "C" fn wp_client_free(client: *mut wp_client) {
    if !client.is_null() {
        drop(Box::from_raw(client));
    }
}

#[no_mangle]
pub unsafe extern "C" fn wp_client_export_account(client: *mut wp_client) -> *mut c_char {
    let client = match client.as_ref() {
        Some(client) => client,
        None => return ptr::null_mut(),
    };
    run_value(client, || {
        Ok(serde_json::to_value(client.client.export_account_state()?)?)
    })
}

#[no_mangle]
pub unsafe extern "C" fn wp_client_account_status(client: *mut wp_client) -> *mut c_char {
    let client = match client.as_ref() {
        Some(client) => client,
        None => return ptr::null_mut(),
    };
    run_value(client, || {
        Ok(serde_json::to_value(client.client.account_status()?)?)
    })
}

#[no_mangle]
pub unsafe extern "C" fn wp_client_account_identity(client: *mut wp_client) -> *mut c_char {
    let client = match client.as_ref() {
        Some(client) => client,
        None => return ptr::null_mut(),
    };
    run_value(client, || {
        let identity: AccountIdentity = client.client.account_identity()?;
        Ok(json!({ "uin": identity.uin, "own_username": identity.own_username }))
    })
}

#[no_mangle]
pub unsafe extern "C" fn wp_client_logout(client: *mut wp_client) -> *mut c_char {
    let client = match client.as_ref() {
        Some(client) => client,
        None => return ptr::null_mut(),
    };
    run_value(client, || {
        let reply = client.rt.block_on(client.client.logout())?;
        Ok(json!({ "service_code": reply.service_code, "accepted": reply.accepted }))
    })
}

#[no_mangle]
pub unsafe extern "C" fn wp_client_renew_session(
    client: *mut wp_client,
    computer_name: *const c_char,
) -> *mut c_char {
    let client = match client.as_ref() {
        Some(client) => client,
        None => return ptr::null_mut(),
    };
    let computer_name = cstr(computer_name).unwrap_or("wechat-protocol-rsc");
    run_value(client, || {
        client
            .rt
            .block_on(client.client.renew_session(computer_name))?;
        Ok(json!({ "ok": true }))
    })
}

#[no_mangle]
pub unsafe extern "C" fn wp_client_shutdown(client: *mut wp_client) -> *mut c_char {
    let client = match client.as_ref() {
        Some(client) => client,
        None => return ptr::null_mut(),
    };
    run_value(client, || {
        client.rt.block_on(client.client.shutdown())?;
        Ok(json!({ "ok": true }))
    })
}

#[no_mangle]
pub unsafe extern "C" fn wp_client_stop(client: *mut wp_client) -> *mut c_char {
    let client = match client.as_ref() {
        Some(client) => client,
        None => return ptr::null_mut(),
    };
    run_value(client, || {
        client.client.stop()?;
        Ok(json!({ "ok": true }))
    })
}

// ---------------------------------------------------------------------------
// push connection
// ---------------------------------------------------------------------------

#[no_mangle]
pub unsafe extern "C" fn wp_push_open(client: *mut wp_client) -> *mut c_char {
    let client = match client.as_ref() {
        Some(client) => client,
        None => return ptr::null_mut(),
    };
    run_value(client, || {
        let connection = client.rt.block_on(client.client.open_push_connection())?;
        let mut slot = client
            .push
            .lock()
            .map_err(|_| anyhow!("push lock poisoned"))?;
        *slot = Some(connection);
        Ok(json!({ "ok": true }))
    })
}

#[no_mangle]
pub unsafe extern "C" fn wp_push_poll(client: *mut wp_client, timeout_ms: u64) -> *mut c_char {
    let client = match client.as_ref() {
        Some(client) => client,
        None => return ptr::null_mut(),
    };
    run_value(client, || {
        let mut slot = client
            .push
            .lock()
            .map_err(|_| anyhow!("push lock poisoned"))?;
        let connection = slot
            .as_mut()
            .ok_or_else(|| anyhow!("push connection is not open"))?;
        let timeout = Duration::from_millis(timeout_ms.max(1));
        let notification = client.rt.block_on(connection.poll(timeout))?;
        match notification {
            Some(notification) => Ok(json!({
                "command": notification.command,
                "selector": notification.selector,
            })),
            None => Ok(Value::Null),
        }
    })
}

#[no_mangle]
pub unsafe extern "C" fn wp_push_heartbeat(
    client: *mut wp_client,
    cursor_b64: *const c_char,
) -> *mut c_char {
    let client = match client.as_ref() {
        Some(client) => client,
        None => return ptr::null_mut(),
    };
    run_value(client, || {
        let cursor = b64_cstr(cursor_b64)?;
        let mut slot = client
            .push
            .lock()
            .map_err(|_| anyhow!("push lock poisoned"))?;
        let connection = slot
            .as_mut()
            .ok_or_else(|| anyhow!("push connection is not open"))?;
        let reply: Heartbeat = client.rt.block_on(connection.heartbeat(&cursor))?;
        Ok(serde_json::to_value(reply)?)
    })
}

#[no_mangle]
pub unsafe extern "C" fn wp_push_sync(
    client: *mut wp_client,
    cursor_b64: *const c_char,
    scene: u32,
) -> *mut c_char {
    let client = match client.as_ref() {
        Some(client) => client,
        None => return ptr::null_mut(),
    };
    run_value(client, || {
        let cursor = b64_cstr(cursor_b64)?;
        let mut slot = client
            .push
            .lock()
            .map_err(|_| anyhow!("push lock poisoned"))?;
        let connection = slot
            .as_mut()
            .ok_or_else(|| anyhow!("push connection is not open"))?;
        let reply: SyncBatch = client.rt.block_on(connection.sync(&cursor, scene))?;
        Ok(serde_json::to_value(reply)?)
    })
}

#[no_mangle]
pub unsafe extern "C" fn wp_push_close(client: *mut wp_client) -> *mut c_char {
    let client = match client.as_ref() {
        Some(client) => client,
        None => return ptr::null_mut(),
    };
    run_value(client, || {
        let connection = client
            .push
            .lock()
            .map_err(|_| anyhow!("push lock poisoned"))?
            .take();
        if let Some(connection) = connection {
            client.rt.block_on(connection.close())?;
        }
        Ok(json!({ "ok": true }))
    })
}

// ---------------------------------------------------------------------------
// QR login
// ---------------------------------------------------------------------------

fn login_start(client: &wp_client, device: DeviceProfile, computer_name: &str) -> Result<Value> {
    let attempt = client
        .rt
        .block_on(client.client.start_qr_login_async(device, computer_name))?;
    Ok(serde_json::to_value(attempt)?)
}

fn login_poll(client: &wp_client, attempt_json: &str) -> Result<Value> {
    let mut attempt: LoginAttempt = serde_json::from_str(attempt_json)?;
    let status = client
        .rt
        .block_on(client.client.poll_login_async(&mut attempt))?;
    let status_json = serde_json::to_value(status)?;
    Ok(json!({
        "status": status_json,
        "attempt": serde_json::to_value(attempt)?,
    }))
}

fn login_complete(client: &wp_client, attempt_json: &str) -> Result<Value> {
    let mut attempt: LoginAttempt = serde_json::from_str(attempt_json)?;
    let account = client
        .rt
        .block_on(client.client.complete_login_async(&mut attempt))?;
    Ok(json!({
        "attempt": serde_json::to_value(attempt)?,
        "account": serde_json::to_value(account)?,
    }))
}

fn login_refresh(client: &wp_client, attempt_json: &str) -> Result<Value> {
    let attempt: LoginAttempt = serde_json::from_str(attempt_json)?;
    let next = client
        .rt
        .block_on(client.client.refresh_qr_login_async(&attempt))?;
    Ok(serde_json::to_value(next)?)
}

#[no_mangle]
pub unsafe extern "C" fn wp_login_start(
    client: *mut wp_client,
    device_type: *const c_char,
    computer_name: *const c_char,
) -> *mut c_char {
    let client = match client.as_ref() {
        Some(client) => client,
        None => return ptr::null_mut(),
    };
    let device_type = match cstr(device_type) {
        Some(value) => value,
        None => return client.fail("device_type is NULL"),
    };
    let computer_name = cstr(computer_name).unwrap_or("wechat-protocol-rsc");
    run_value(client, || {
        let device = DeviceProfile::generate(device_type.to_string())?;
        login_start(client, device, computer_name)
    })
}

#[no_mangle]
pub unsafe extern "C" fn wp_login_start_json(
    client: *mut wp_client,
    device_json: *const c_char,
    computer_name: *const c_char,
) -> *mut c_char {
    let client = match client.as_ref() {
        Some(client) => client,
        None => return ptr::null_mut(),
    };
    let device: DeviceProfile = match json_arg(device_json)
        .and_then(|value| serde_json::from_value(value).map_err(Into::into))
    {
        Ok(device) => device,
        Err(error) => return client.fail(&error.to_string()),
    };
    let computer_name = cstr(computer_name).unwrap_or("wechat-protocol-rsc");
    run_value(client, || login_start(client, device, computer_name))
}

#[no_mangle]
pub unsafe extern "C" fn wp_login_poll(
    client: *mut wp_client,
    attempt_json: *const c_char,
) -> *mut c_char {
    let client = match client.as_ref() {
        Some(client) => client,
        None => return ptr::null_mut(),
    };
    let attempt = match cstr(attempt_json) {
        Some(value) => value,
        None => return client.fail("attempt_json is NULL"),
    };
    run_value(client, || login_poll(client, attempt))
}

#[no_mangle]
pub unsafe extern "C" fn wp_login_complete(
    client: *mut wp_client,
    attempt_json: *const c_char,
) -> *mut c_char {
    let client = match client.as_ref() {
        Some(client) => client,
        None => return ptr::null_mut(),
    };
    let attempt = match cstr(attempt_json) {
        Some(value) => value,
        None => return client.fail("attempt_json is NULL"),
    };
    run_value(client, || login_complete(client, attempt))
}

#[no_mangle]
pub unsafe extern "C" fn wp_login_refresh(
    client: *mut wp_client,
    attempt_json: *const c_char,
) -> *mut c_char {
    let client = match client.as_ref() {
        Some(client) => client,
        None => return ptr::null_mut(),
    };
    let attempt = match cstr(attempt_json) {
        Some(value) => value,
        None => return client.fail("attempt_json is NULL"),
    };
    run_value(client, || login_refresh(client, attempt))
}

#[no_mangle]
pub unsafe extern "C" fn wp_login_qr_svg(
    client: *mut wp_client,
    attempt_json: *const c_char,
) -> *mut c_char {
    let client = match client.as_ref() {
        Some(client) => client,
        None => return ptr::null_mut(),
    };
    let attempt = match cstr(attempt_json) {
        Some(value) => value,
        None => return client.fail("attempt_json is NULL"),
    };
    run_value(client, || {
        let attempt: LoginAttempt = serde_json::from_str(attempt)?;
        Ok(Value::String(attempt.qr_svg()?))
    })
}

// ---------------------------------------------------------------------------
// generic account-operation dispatcher
// ---------------------------------------------------------------------------

#[no_mangle]
pub unsafe extern "C" fn wp_call(
    client: *mut wp_client,
    method: *const c_char,
    args_json: *const c_char,
) -> *mut c_char {
    let client = match client.as_ref() {
        Some(client) => client,
        None => return ptr::null_mut(),
    };
    let method = match cstr(method) {
        Some(value) => value,
        None => return client.fail("method is NULL"),
    };
    let args = match json_arg(args_json) {
        Ok(value) => value,
        Err(error) => return client.fail(&error.to_string()),
    };
    run_value(client, || dispatch(client, method, &args))
}

fn dispatch(client: &wp_client, method: &str, a: &Value) -> Result<Value> {
    match method {
        // --- version / wire -------------------------------------------------
        "version" => Ok(Value::String(env!("CARGO_PKG_VERSION").to_string())),
        "max_message_bytes" => Ok(json!(wechat_protocol::MAX_MESSAGE_BYTES)),
        "client_message_id" => {
            let bytes = str_arg(a, "task_id")?.as_bytes();
            Ok(json!(wechat_protocol::wire::client_message_id(bytes)))
        }

        // --- sync -----------------------------------------------------------
        "sync" => {
            let cursor = bytes_arg(a, "cursor")?;
            let reply: SyncBatch = client.rt.block_on(client.client.sync(&cursor))?;
            Ok(serde_json::to_value(reply)?)
        }
        "sync_scene" => {
            let cursor = bytes_arg(a, "cursor")?;
            let scene = u32_arg(a, "scene")?;
            let reply: SyncBatch = client
                .rt
                .block_on(client.client.sync_scene(&cursor, scene))?;
            Ok(serde_json::to_value(reply)?)
        }
        "heartbeat" => {
            let cursor = bytes_arg(a, "cursor")?;
            let reply: Heartbeat = client.rt.block_on(client.client.heartbeat(&cursor))?;
            Ok(serde_json::to_value(reply)?)
        }

        // --- contacts / rooms / groups -------------------------------------
        "lookup_contacts" => {
            let usernames = string_list_arg(a, "usernames")?;
            let reply: ContactLookup = client
                .rt
                .block_on(client.client.lookup_contacts(&usernames))?;
            Ok(serde_json::to_value(reply)?)
        }
        "lookup_contacts_raw" => {
            let usernames = string_list_arg(a, "usernames")?;
            let raw = client
                .rt
                .block_on(client.client.lookup_contacts_raw(&usernames))?;
            Ok(bytes_result(raw))
        }
        "lookup_room" => {
            let room_id = str_arg(a, "room_id")?;
            let version = u32_arg(a, "version")?;
            let reply: RoomRoster = client
                .rt
                .block_on(client.client.lookup_room(room_id, version))?;
            Ok(serde_json::to_value(reply)?)
        }
        "lookup_room_raw" => {
            let room_id = str_arg(a, "room_id")?;
            let version = u32_arg(a, "version")?;
            let raw = client
                .rt
                .block_on(client.client.lookup_room_raw(room_id, version))?;
            Ok(bytes_result(raw))
        }
        "init_contacts" => {
            let contact_sequence = u32_arg(a, "contact_sequence")?;
            let room_sequence = u32_arg(a, "room_sequence")?;
            let reply: InitContactPage = client
                .rt
                .block_on(client.client.init_contacts(contact_sequence, room_sequence))?;
            Ok(serde_json::to_value(reply)?)
        }
        "group_inventory" => {
            let cursor = bytes_arg(a, "cursor")?;
            let reply: GroupMetadataPage =
                client.rt.block_on(client.client.group_inventory(&cursor))?;
            Ok(serde_json::to_value(reply)?)
        }
        "group_detail_raw" => {
            let group_id = str_arg(a, "group_id")?;
            let raw = client
                .rt
                .block_on(client.client.group_detail_raw(group_id))?;
            Ok(bytes_result(raw))
        }
        "group_mutation_raw" => {
            let request: GroupRpc = obj_arg(a, "request")?;
            let raw = client
                .rt
                .block_on(client.client.group_mutation_raw(&request))?;
            Ok(bytes_result(raw))
        }

        // --- media / config -------------------------------------------------
        "download_avatars" => {
            let usernames = string_list_arg(a, "usernames")?;
            let reply: Vec<AvatarBytes> = client
                .rt
                .block_on(client.client.download_avatars(&usernames))?;
            Ok(serde_json::to_value(reply)?)
        }
        "download_voice_chunk" => {
            let server_message_id = u64_arg(a, "server_message_id")?;
            let total_length = u32_arg(a, "total_length")?;
            let offset = u32_arg(a, "offset")?;
            let reply: VoiceChunk = client.rt.block_on(client.client.download_voice_chunk(
                server_message_id,
                total_length,
                offset,
            ))?;
            Ok(serde_json::to_value(reply)?)
        }
        "download_app_attach_chunk" => {
            let request: AppAttachRequest = obj_arg(a, "request")?;
            let reply: AppAttachChunk = client
                .rt
                .block_on(client.client.download_app_attach_chunk(&request))?;
            Ok(serde_json::to_value(reply)?)
        }
        "cdn_config" => {
            let reply: CdnConfig = client.rt.block_on(client.client.cdn_config())?;
            Ok(serde_json::to_value(reply)?)
        }
        "large_cdn_config" => {
            let route = large_route(str_arg(a, "route")?)?;
            let reply: CdnConfig = client.rt.block_on(client.client.large_cdn_config(route))?;
            Ok(serde_json::to_value(reply)?)
        }

        // --- recall / read receipt -----------------------------------------
        "recall_message" => {
            let request: MessageRecall = obj_arg(a, "request")?;
            let _ = client.rt.block_on(client.client.recall_message(&request))?;
            Ok(json!({ "ok": true }))
        }
        "notify_read_session" => {
            let notification: SessionReadNotification = obj_arg(a, "notification")?;
            let _ = client
                .rt
                .block_on(client.client.notify_read_session(&notification))?;
            Ok(json!({ "ok": true }))
        }
        "contact_sync" => {
            let cursor = bytes_arg(a, "cursor")?;
            let message_cursor = bytes_arg(a, "message_cursor")?;
            let continuation = bool_arg(a, "continuation")?;
            let reply: ContactSyncBatch = client.rt.block_on(client.client.contact_sync(
                &cursor,
                &message_cursor,
                continuation,
            ))?;
            Ok(serde_json::to_value(reply)?)
        }

        // --- send text / share / quote / etc. ------------------------------
        "send_text" => {
            let destination = str_arg(a, "destination")?;
            let content = str_arg(a, "content")?;
            let options = TextSendOptions {
                created_at: u32_arg(a, "created_at")?,
                client_message_id: u32_arg(a, "client_message_id")?,
                source: a.get("source").and_then(Value::as_str).map(str::to_string),
            };
            let reply: TextSendResult =
                client
                    .rt
                    .block_on(client.client.send_text(destination, content, options))?;
            Ok(serde_json::to_value(reply)?)
        }
        "send_share" => {
            let destination = str_arg(a, "destination")?;
            let client_id = str_arg(a, "client_id")?;
            let created_at = u32_arg(a, "created_at")?;
            let content = str_arg(a, "content")?;
            let reply: MediaSendResult = client.rt.block_on(client.client.send_share(
                destination,
                client_id,
                created_at,
                content,
            ))?;
            Ok(serde_json::to_value(reply)?)
        }
        "send_quote" => {
            let destination = str_arg(a, "destination")?;
            let client_id = str_arg(a, "client_id")?;
            let created_at = u32_arg(a, "created_at")?;
            let content = str_arg(a, "content")?;
            let source = a.get("source").and_then(Value::as_str);
            let reply: MediaSendResult = client.rt.block_on(client.client.send_quote(
                destination,
                client_id,
                created_at,
                content,
                source,
            ))?;
            Ok(serde_json::to_value(reply)?)
        }
        "send_contact_card" => {
            let destination = str_arg(a, "destination")?;
            let content = str_arg(a, "content")?;
            let msg_type = u32_arg(a, "msg_type")?;
            let created_at = u32_arg(a, "created_at")?;
            let client_message_id = u32_arg(a, "client_message_id")?;
            let reply: TextSendResult = client.rt.block_on(client.client.send_contact_card(
                destination,
                content,
                msg_type,
                created_at,
                client_message_id,
            ))?;
            Ok(serde_json::to_value(reply)?)
        }
        "send_location" => {
            let destination = str_arg(a, "destination")?;
            let content_xml = str_arg(a, "content_xml")?;
            let created_at = u32_arg(a, "created_at")?;
            let client_message_id = u32_arg(a, "client_message_id")?;
            let reply: TextSendResult = client.rt.block_on(client.client.send_location(
                destination,
                content_xml,
                created_at,
                client_message_id,
            ))?;
            Ok(serde_json::to_value(reply)?)
        }
        "send_app_msg" => {
            let params: AppMsgSendParams = obj_arg(a, "params")?;
            let reply: MediaSendResult = client.rt.block_on(client.client.send_app_msg(&params))?;
            Ok(serde_json::to_value(reply)?)
        }

        // --- media upload / send -------------------------------------------
        "reserve_file_upload" => {
            let destination = str_arg(a, "destination")?;
            let progress_client_id = str_arg(a, "progress_client_id")?;
            let file_name = str_arg(a, "file_name")?;
            let plaintext_bytes = usize_arg(a, "plaintext_bytes")?;
            let md5 = str_arg(a, "md5")?;
            let reply: FileUploadReservation =
                client.rt.block_on(client.client.reserve_file_upload(
                    destination,
                    progress_client_id,
                    file_name,
                    plaintext_bytes,
                    md5,
                ))?;
            Ok(serde_json::to_value(reply)?)
        }
        "send_file" => {
            let destination = str_arg(a, "destination")?;
            let client_id = str_arg(a, "client_id")?;
            let created_at = u32_arg(a, "created_at")?;
            let upload: UploadedMedia = obj_arg(a, "upload")?;
            let reservation: Option<FileUploadReservation> = optional_obj_arg(a, "reservation")?;
            let reply: MediaSendResult = client.rt.block_on(client.client.send_file(
                destination,
                client_id,
                created_at,
                &upload,
                reservation.as_ref(),
            ))?;
            Ok(serde_json::to_value(reply)?)
        }
        "send_image" => {
            let destination = str_arg(a, "destination")?;
            let client_id = str_arg(a, "client_id")?;
            let upload: UploadedImage = obj_arg(a, "upload")?;
            let reply: MediaSendResult =
                client
                    .rt
                    .block_on(client.client.send_image(destination, client_id, &upload))?;
            Ok(serde_json::to_value(reply)?)
        }
        "send_video" => {
            let destination = str_arg(a, "destination")?;
            let client_id = str_arg(a, "client_id")?;
            let upload: UploadedVideo = obj_arg(a, "upload")?;
            let play_seconds = u32_arg(a, "play_seconds")?;
            let reply: MediaSendResult = client.rt.block_on(client.client.send_video(
                destination,
                client_id,
                &upload,
                play_seconds,
            ))?;
            Ok(serde_json::to_value(reply)?)
        }
        "send_voice" => {
            let destination = str_arg(a, "destination")?;
            let client_id = str_arg(a, "client_id")?;
            let created_at = u32_arg(a, "created_at")?;
            let duration_ms = u32_arg(a, "duration_ms")?;
            let encoded = bytes_arg(a, "encoded")?;
            let reply: MediaSendResult = client.rt.block_on(client.client.send_voice(
                destination,
                client_id,
                created_at,
                duration_ms,
                &encoded,
            ))?;
            Ok(serde_json::to_value(reply)?)
        }

        // --- contact requests ----------------------------------------------
        "search_contact" => {
            let query = str_arg(a, "query")?;
            let reply: ContactSearchResult =
                client.rt.block_on(client.client.search_contact(query))?;
            Ok(serde_json::to_value(reply)?)
        }
        "send_contact_request" => {
            let input: SendContactRequest = obj_arg(a, "input")?;
            let reply: ContactRequestReply = client
                .rt
                .block_on(client.client.send_contact_request(&input))?;
            Ok(serde_json::to_value(reply)?)
        }
        "accept_contact_request" => {
            let input: AcceptContactRequest = obj_arg(a, "input")?;
            let reply: ContactRequestReply = client
                .rt
                .block_on(client.client.accept_contact_request(&input))?;
            Ok(serde_json::to_value(reply)?)
        }
        "remove_contact" => {
            let username = str_arg(a, "username")?;
            let reply: GroupMutationReply =
                client.rt.block_on(client.client.remove_contact(username))?;
            Ok(serde_json::to_value(reply)?)
        }
        "lookup_openim_contact" => {
            let username = str_arg(a, "username")?;
            let room = a.get("room").and_then(Value::as_str);
            let ticket = a.get("ticket").and_then(Value::as_str);
            let reply: OpenImContact = client
                .rt
                .block_on(client.client.lookup_openim_contact(username, room, ticket))?;
            Ok(serde_json::to_value(reply)?)
        }
        "lookup_openim_contact_raw" => {
            let username = str_arg(a, "username")?;
            let room = a.get("room").and_then(Value::as_str);
            let ticket = a.get("ticket").and_then(Value::as_str);
            let raw = client.rt.block_on(
                client
                    .client
                    .lookup_openim_contact_raw(username, room, ticket),
            )?;
            Ok(bytes_result(raw))
        }

        // --- stickers -------------------------------------------------------
        "custom_sticker_page" => {
            let index = u32_arg(a, "index")?;
            let data = bytes_arg(a, "data")?;
            let reply: CustomStickerPage = client
                .rt
                .block_on(client.client.custom_sticker_page(index, &data))?;
            Ok(serde_json::to_value(reply)?)
        }
        "custom_sticker_metadata" => {
            let ids = string_list_arg(a, "ids")?;
            let reply: CustomStickerPage = client
                .rt
                .block_on(client.client.custom_sticker_metadata(&ids))?;
            Ok(serde_json::to_value(reply)?)
        }
        "mutate_custom_sticker" => {
            let id = str_arg(a, "id")?;
            let action: CustomStickerMutation = obj_arg(a, "action")?;
            let raw = client
                .rt
                .block_on(client.client.mutate_custom_sticker(id, &action))?;
            Ok(bytes_result(raw))
        }
        "custom_stickers_raw" => {
            let request = bytes_arg(a, "request")?;
            let raw = client
                .rt
                .block_on(client.client.custom_stickers_raw(&request))?;
            Ok(bytes_result(raw))
        }
        "upload_sticker_chunk" => {
            let source = bytes_arg(a, "source")?;
            let offset = u32_arg(a, "offset")?;
            let reply = client
                .rt
                .block_on(client.client.upload_sticker_chunk(&source, offset))?;
            Ok(json!({
                "next_offset": reply.next_offset,
                "total_bytes": reply.total_bytes,
                "raw_b64": B64.encode(reply.raw),
            }))
        }
        "upload_sticker_chunk_raw" => {
            let source = bytes_arg(a, "source")?;
            let offset = u32_arg(a, "offset")?;
            let raw = client
                .rt
                .block_on(client.client.upload_sticker_chunk_raw(&source, offset))?;
            Ok(bytes_result(raw))
        }
        "send_sticker_chunk_raw" => {
            let id = str_arg(a, "id")?;
            let recipient = str_arg(a, "recipient")?;
            let client_id = str_arg(a, "client_id")?;
            let source = bytes_arg(a, "source")?;
            let offset = u32_arg(a, "offset")?;
            let probe = a.get("probe").and_then(Value::as_bool).unwrap_or(false);
            let chunk = StickerSendChunk {
                id,
                recipient,
                client_id,
                source: source.as_slice(),
                offset,
                probe,
            };
            let raw = client
                .rt
                .block_on(client.client.send_sticker_chunk_raw(&chunk))?;
            Ok(bytes_result(raw))
        }
        "sticker_pack_page" => {
            let feed = sticker_feed(str_arg(a, "feed")?)?;
            let cursor = bytes_arg(a, "cursor")?;
            let reply: StickerPackPage = client
                .rt
                .block_on(client.client.sticker_pack_page(feed, &cursor))?;
            Ok(serde_json::to_value(reply)?)
        }
        "sticker_pack_detail" => {
            let id = str_arg(a, "id")?;
            let reply: StickerPackDetail =
                client.rt.block_on(client.client.sticker_pack_detail(id))?;
            Ok(serde_json::to_value(reply)?)
        }
        "sticker_pack_captions" => {
            let id = str_arg(a, "id")?;
            let reply: StickerPackCaptions = client
                .rt
                .block_on(client.client.sticker_pack_captions(id))?;
            Ok(serde_json::to_value(reply)?)
        }
        "sticker_pack_acquisition_raw" => {
            let id = str_arg(a, "id")?;
            let raw = client
                .rt
                .block_on(client.client.sticker_pack_acquisition_raw(id))?;
            Ok(bytes_result(raw))
        }
        "set_sticker_pack_membership_raw" => {
            let id = str_arg(a, "id")?;
            let added = bool_arg(a, "added")?;
            let raw = client
                .rt
                .block_on(client.client.set_sticker_pack_membership_raw(id, added))?;
            Ok(bytes_result(raw))
        }

        _ => bail!("unknown method `{method}`"),
    }
}
