#![allow(non_camel_case_types)]

use std::ffi::{CStr, CString};
use std::os::raw::c_char;
use std::ptr;
use std::sync::{Mutex, OnceLock};

use serde::Serialize;
use teloxide::prelude::*;
use teloxide::types::{AllowedUpdate, CallbackQueryId, ChatId, FileId, MessageId, ParseMode};
use tokio::runtime::Runtime;
use url::Url;

pub struct tg_bot {
    bot: Bot,
    last_error: Mutex<CString>,
}

fn runtime() -> &'static Runtime {
    static RUNTIME: OnceLock<Runtime> = OnceLock::new();
    RUNTIME.get_or_init(|| Runtime::new().expect("failed to create Tokio runtime"))
}

unsafe fn arg<'a>(p: *const c_char) -> Option<&'a str> {
    if p.is_null() {
        None
    } else {
        CStr::from_ptr(p).to_str().ok()
    }
}

fn to_c_string(value: String) -> *mut c_char {
    match CString::new(value) {
        Ok(value) => value.into_raw(),
        Err(_) => ptr::null_mut(),
    }
}

fn parse_mode_arg(p: *const c_char) -> Option<ParseMode> {
    let value = unsafe { arg(p) }?;
    match value.to_ascii_lowercase().as_str() {
        "" => None,
        "html" => Some(ParseMode::Html),
        "markdown" => Some(ParseMode::Markdown),
        "markdownv2" => Some(ParseMode::MarkdownV2),
        _ => None,
    }
}

fn allowed_updates_arg(p: *const c_char) -> Result<Option<Vec<AllowedUpdate>>, String> {
    match unsafe { arg(p) } {
        None => Ok(None),
        Some("") => Ok(None),
        Some(value) => serde_json::from_str(value)
            .map(Some)
            .map_err(|err| err.to_string()),
    }
}

impl tg_bot {
    fn clear_error(&self) {
        if let Ok(mut message) = self.last_error.lock() {
            *message = CString::new("").unwrap();
        }
    }

    fn set_error(&self, message: &str) {
        if let Ok(mut slot) = self.last_error.lock() {
            *slot = CString::new(message.replace('\0', " ")).unwrap();
        }
    }

    fn fail(&self, error: impl std::fmt::Display) -> *mut c_char {
        self.set_error(&error.to_string());
        ptr::null_mut()
    }

    fn ok_json<T: Serialize>(&self, value: &T) -> *mut c_char {
        match serde_json::to_string(value) {
            Ok(json) => {
                self.clear_error();
                to_c_string(json)
            }
            Err(error) => self.fail(error),
        }
    }

    fn ok_true(&self) -> *mut c_char {
        self.clear_error();
        to_c_string("true".to_owned())
    }
}

#[no_mangle]
pub extern "C" fn tg_bot_new(token: *const c_char) -> *mut tg_bot {
    let token = match unsafe { arg(token) } {
        Some(token) if !token.is_empty() => token,
        _ => return ptr::null_mut(),
    };
    Box::into_raw(Box::new(tg_bot {
        bot: Bot::new(token),
        last_error: Mutex::new(CString::new("").unwrap()),
    }))
}

#[no_mangle]
pub extern "C" fn tg_bot_free(bot: *mut tg_bot) {
    if !bot.is_null() {
        unsafe {
            drop(Box::from_raw(bot));
        }
    }
}

#[no_mangle]
pub extern "C" fn tg_get_me(bot: *mut tg_bot) -> *mut c_char {
    let bot = match unsafe { bot.as_ref() } {
        Some(bot) => bot,
        None => return ptr::null_mut(),
    };
    match runtime().block_on(async { bot.bot.get_me().await }) {
        Ok(value) => bot.ok_json(&value),
        Err(error) => bot.fail(error),
    }
}

#[no_mangle]
pub extern "C" fn tg_send_message(
    bot: *mut tg_bot,
    chat_id: i64,
    text: *const c_char,
    parse_mode: *const c_char,
) -> *mut c_char {
    let bot = match unsafe { bot.as_ref() } {
        Some(bot) => bot,
        None => return ptr::null_mut(),
    };
    let text = match unsafe { arg(text) } {
        Some(text) => text.to_owned(),
        None => return bot.fail("text is NULL"),
    };

    let mut request = bot.bot.send_message(ChatId(chat_id), text);
    if let Some(parse_mode) = parse_mode_arg(parse_mode) {
        request = request.parse_mode(parse_mode);
    }

    match runtime().block_on(async { request.await }) {
        Ok(value) => bot.ok_json(&value),
        Err(error) => bot.fail(error),
    }
}

#[no_mangle]
pub extern "C" fn tg_get_updates(
    bot: *mut tg_bot,
    offset: i64,
    limit: i32,
    timeout: i32,
    allowed_updates_json: *const c_char,
) -> *mut c_char {
    let bot = match unsafe { bot.as_ref() } {
        Some(bot) => bot,
        None => return ptr::null_mut(),
    };
    let allowed_updates = match allowed_updates_arg(allowed_updates_json) {
        Ok(value) => value,
        Err(error) => return bot.fail(error),
    };

    let mut request = bot.bot.get_updates();
    if offset != 0 {
        request = request.offset(offset.clamp(i32::MIN as i64, i32::MAX as i64) as i32);
    }
    if limit > 0 {
        request = request.limit(limit.clamp(1, 100) as u8);
    }
    if timeout > 0 {
        request = request.timeout(timeout as u32);
    }
    if let Some(allowed_updates) = allowed_updates {
        request = request.allowed_updates(allowed_updates);
    }

    match runtime().block_on(async { request.await }) {
        Ok(value) => bot.ok_json(&value),
        Err(error) => bot.fail(error),
    }
}

#[no_mangle]
pub extern "C" fn tg_set_webhook(
    bot: *mut tg_bot,
    url: *const c_char,
    secret_token: *const c_char,
    drop_pending_updates: i32,
    max_connections: i32,
    allowed_updates_json: *const c_char,
) -> *mut c_char {
    let bot = match unsafe { bot.as_ref() } {
        Some(bot) => bot,
        None => return ptr::null_mut(),
    };
    let url = match unsafe { arg(url) } {
        Some(url) if !url.is_empty() => match Url::parse(url) {
            Ok(url) => url,
            Err(error) => return bot.fail(error),
        },
        _ => return bot.fail("url is NULL or empty"),
    };
    let allowed_updates = match allowed_updates_arg(allowed_updates_json) {
        Ok(value) => value,
        Err(error) => return bot.fail(error),
    };

    let mut request = bot.bot.set_webhook(url);
    if let Some(secret_token) = unsafe { arg(secret_token) } {
        if !secret_token.is_empty() {
            request = request.secret_token(secret_token.to_owned());
        }
    }
    if drop_pending_updates != 0 {
        request = request.drop_pending_updates(true);
    }
    if max_connections > 0 {
        request = request.max_connections(max_connections.clamp(1, 100) as u8);
    }
    if let Some(allowed_updates) = allowed_updates {
        request = request.allowed_updates(allowed_updates);
    }

    match runtime().block_on(async { request.await }) {
        Ok(_) => bot.ok_true(),
        Err(error) => bot.fail(error),
    }
}

#[no_mangle]
pub extern "C" fn tg_delete_webhook(bot: *mut tg_bot, drop_pending_updates: i32) -> *mut c_char {
    let bot = match unsafe { bot.as_ref() } {
        Some(bot) => bot,
        None => return ptr::null_mut(),
    };

    let mut request = bot.bot.delete_webhook();
    if drop_pending_updates != 0 {
        request = request.drop_pending_updates(true);
    }

    match runtime().block_on(async { request.await }) {
        Ok(_) => bot.ok_true(),
        Err(error) => bot.fail(error),
    }
}

#[no_mangle]
pub extern "C" fn tg_get_webhook_info(bot: *mut tg_bot) -> *mut c_char {
    let bot = match unsafe { bot.as_ref() } {
        Some(bot) => bot,
        None => return ptr::null_mut(),
    };
    match runtime().block_on(async { bot.bot.get_webhook_info().await }) {
        Ok(value) => bot.ok_json(&value),
        Err(error) => bot.fail(error),
    }
}

#[no_mangle]
pub extern "C" fn tg_delete_message(
    bot: *mut tg_bot,
    chat_id: i64,
    message_id: i64,
) -> *mut c_char {
    let bot = match unsafe { bot.as_ref() } {
        Some(bot) => bot,
        None => return ptr::null_mut(),
    };
    let message_id = match i32::try_from(message_id) {
        Ok(value) => value,
        Err(_) => return bot.fail("message_id out of range"),
    };

    match runtime().block_on(async {
        bot.bot
            .delete_message(ChatId(chat_id), MessageId(message_id))
            .await
    }) {
        Ok(_) => bot.ok_true(),
        Err(error) => bot.fail(error),
    }
}

#[no_mangle]
pub extern "C" fn tg_edit_message_text(
    bot: *mut tg_bot,
    chat_id: i64,
    message_id: i64,
    text: *const c_char,
    parse_mode: *const c_char,
) -> *mut c_char {
    let bot = match unsafe { bot.as_ref() } {
        Some(bot) => bot,
        None => return ptr::null_mut(),
    };
    let text = match unsafe { arg(text) } {
        Some(text) => text.to_owned(),
        None => return bot.fail("text is NULL"),
    };
    let message_id = match i32::try_from(message_id) {
        Ok(value) => value,
        Err(_) => return bot.fail("message_id out of range"),
    };

    let mut request = bot
        .bot
        .edit_message_text(ChatId(chat_id), MessageId(message_id), text);
    if let Some(parse_mode) = parse_mode_arg(parse_mode) {
        request = request.parse_mode(parse_mode);
    }

    match runtime().block_on(async { request.await }) {
        Ok(value) => bot.ok_json(&value),
        Err(error) => bot.fail(error),
    }
}

#[no_mangle]
pub extern "C" fn tg_answer_callback_query(
    bot: *mut tg_bot,
    callback_query_id: *const c_char,
    text: *const c_char,
    show_alert: i32,
    url: *const c_char,
    cache_time: i32,
) -> *mut c_char {
    let bot = match unsafe { bot.as_ref() } {
        Some(bot) => bot,
        None => return ptr::null_mut(),
    };
    let callback_query_id = match unsafe { arg(callback_query_id) } {
        Some(value) if !value.is_empty() => value.to_owned(),
        _ => return bot.fail("callback_query_id is NULL or empty"),
    };

    let mut request = bot
        .bot
        .answer_callback_query(CallbackQueryId(callback_query_id));
    if let Some(text) = unsafe { arg(text) } {
        if !text.is_empty() {
            request = request.text(text.to_owned());
        }
    }
    if show_alert != 0 {
        request = request.show_alert(true);
    }
    if let Some(url) = unsafe { arg(url) } {
        if !url.is_empty() {
            match Url::parse(url) {
                Ok(url) => request = request.url(url),
                Err(error) => return bot.fail(error),
            }
        }
    }
    if cache_time > 0 {
        request = request.cache_time(cache_time as u32);
    }

    match runtime().block_on(async { request.await }) {
        Ok(_) => bot.ok_true(),
        Err(error) => bot.fail(error),
    }
}

#[no_mangle]
pub extern "C" fn tg_get_file(bot: *mut tg_bot, file_id: *const c_char) -> *mut c_char {
    let bot = match unsafe { bot.as_ref() } {
        Some(bot) => bot,
        None => return ptr::null_mut(),
    };
    let file_id = match unsafe { arg(file_id) } {
        Some(value) if !value.is_empty() => value.to_owned(),
        _ => return bot.fail("file_id is NULL or empty"),
    };

    match runtime().block_on(async { bot.bot.get_file(FileId(file_id)).await }) {
        Ok(value) => bot.ok_json(&value),
        Err(error) => bot.fail(error),
    }
}

#[no_mangle]
pub extern "C" fn tg_free_string(s: *mut c_char) {
    if !s.is_null() {
        unsafe {
            drop(CString::from_raw(s));
        }
    }
}

#[no_mangle]
pub extern "C" fn tg_last_error(bot: *const tg_bot) -> *const c_char {
    let bot = match unsafe { bot.as_ref() } {
        Some(bot) => bot,
        None => return ptr::null(),
    };
    match bot.last_error.lock() {
        Ok(message) => message.as_ptr(),
        Err(_) => ptr::null(),
    }
}

#[no_mangle]
pub extern "C" fn tg_version() -> *const c_char {
    static VERSION: &[u8] = b"0.17.0\0";
    VERSION.as_ptr() as *const c_char
}
