package main

/*
#include <stdlib.h>

typedef struct tg_bot tg_bot;
*/
import "C"

import (
	"context"
	"encoding/json"
	"errors"
	"runtime/cgo"
	"sync"
	"unsafe"

	"github.com/go-telegram/bot"
	"github.com/go-telegram/bot/models"
)

// tgBot is kept in the Go heap. The C handle is a small malloc'ed cell that
// stores a cgo.Handle (an integer), which keeps the Go pointer out of C memory.
type tgBot struct {
	bot     *bot.Bot
	mu      sync.Mutex
	lastErr *C.char
}

var versionCString = C.CString("1.31.1")

func newTgBot(b *bot.Bot) *tgBot {
	return &tgBot{bot: b, lastErr: C.CString("")}
}

func storeHandle(handle cgo.Handle) *C.tg_bot {
	memory := C.malloc(C.size_t(unsafe.Sizeof(uintptr(0))))
	if memory == nil {
		handle.Delete()
		return nil
	}
	*(*uintptr)(memory) = uintptr(handle)
	return (*C.tg_bot)(memory)
}

func loadHandle(h *C.tg_bot) (cgo.Handle, unsafe.Pointer) {
	memory := unsafe.Pointer(h)
	return cgo.Handle(*(*uintptr)(memory)), memory
}

func tgHandle(h *C.tg_bot) *tgBot {
	if h == nil {
		return nil
	}
	handle, _ := loadHandle(h)
	return handle.Value().(*tgBot)
}

func (t *tgBot) setError(err error) {
	t.mu.Lock()
	defer t.mu.Unlock()
	if t.lastErr != nil {
		C.free(unsafe.Pointer(t.lastErr))
	}
	if err == nil {
		t.lastErr = C.CString("")
	} else {
		t.lastErr = C.CString(err.Error())
	}
}

func jsonCString(value any) *C.char {
	data, err := json.Marshal(value)
	if err != nil {
		return nil
	}
	return C.CString(string(data))
}

func (t *tgBot) ok(value any) *C.char {
	t.setError(nil)
	return jsonCString(value)
}

func (t *tgBot) okTrue() *C.char {
	t.setError(nil)
	return C.CString("true")
}

func (t *tgBot) fail(err error) *C.char {
	t.setError(err)
	return nil
}

func parseModeArg(p *C.char) models.ParseMode {
	if p == nil {
		return ""
	}
	return models.ParseMode(C.GoString(p))
}

func allowedUpdatesArg(p *C.char) ([]string, error) {
	if p == nil {
		return nil, nil
	}
	value := C.GoString(p)
	if value == "" {
		return nil, nil
	}
	var allowed []string
	if err := json.Unmarshal([]byte(value), &allowed); err != nil {
		return nil, err
	}
	return allowed, nil
}

//export tg_bot_new
func tg_bot_new(token *C.char) *C.tg_bot {
	if token == nil {
		return nil
	}
	tokenValue := C.GoString(token)
	if tokenValue == "" {
		return nil
	}
	// WithSkipGetMe keeps construction off the network: go-telegram/bot would
	// otherwise call getMe (with a 5s timeout) inside New. tg_get_me() still
	// performs the call on demand.
	b, err := bot.New(tokenValue, bot.WithSkipGetMe())
	if err != nil {
		return nil
	}
	handle := cgo.NewHandle(newTgBot(b))
	return storeHandle(handle)
}

//export tg_bot_free
func tg_bot_free(h *C.tg_bot) {
	if h == nil {
		return
	}
	handle, memory := loadHandle(h)
	t := handle.Value().(*tgBot)
	t.mu.Lock()
	if t.lastErr != nil {
		C.free(unsafe.Pointer(t.lastErr))
		t.lastErr = nil
	}
	t.mu.Unlock()
	handle.Delete()
	C.free(memory)
}

//export tg_get_me
func tg_get_me(h *C.tg_bot) *C.char {
	t := tgHandle(h)
	if t == nil {
		return nil
	}
	res, err := t.bot.GetMe(context.Background())
	if err != nil {
		return t.fail(err)
	}
	return t.ok(res)
}

//export tg_send_message
func tg_send_message(h *C.tg_bot, chatID C.longlong, text *C.char, parseMode *C.char) *C.char {
	t := tgHandle(h)
	if t == nil {
		return nil
	}
	if text == nil {
		return t.fail(errors.New("text is NULL"))
	}
	params := &bot.SendMessageParams{
		ChatID:    int64(chatID),
		Text:      C.GoString(text),
		ParseMode: parseModeArg(parseMode),
	}
	res, err := t.bot.SendMessage(context.Background(), params)
	if err != nil {
		return t.fail(err)
	}
	return t.ok(res)
}

//export tg_get_updates
func tg_get_updates(h *C.tg_bot, offset C.longlong, limit C.int, timeout C.int, allowedJSON *C.char) *C.char {
	t := tgHandle(h)
	if t == nil {
		return nil
	}
	allowed, err := allowedUpdatesArg(allowedJSON)
	if err != nil {
		return t.fail(err)
	}
	raw, err := t.bot.GetUpdatesRaw(context.Background(), int64(offset), int(limit), int(timeout), allowed)
	if err != nil {
		return t.fail(err)
	}
	t.setError(nil)
	return C.CString(string(raw))
}

//export tg_set_webhook
func tg_set_webhook(h *C.tg_bot, url *C.char, secretToken *C.char, dropPending C.int, maxConnections C.int, allowedJSON *C.char) *C.char {
	t := tgHandle(h)
	if t == nil {
		return nil
	}
	if url == nil {
		return t.fail(errors.New("url is NULL"))
	}
	allowed, err := allowedUpdatesArg(allowedJSON)
	if err != nil {
		return t.fail(err)
	}
	params := &bot.SetWebhookParams{
		URL:                C.GoString(url),
		DropPendingUpdates: dropPending != 0,
		MaxConnections:     int(maxConnections),
		AllowedUpdates:     allowed,
	}
	if secretToken != nil {
		params.SecretToken = C.GoString(secretToken)
	}
	ok, err := t.bot.SetWebhook(context.Background(), params)
	if err != nil {
		return t.fail(err)
	}
	return t.ok(ok)
}

//export tg_delete_webhook
func tg_delete_webhook(h *C.tg_bot, dropPending C.int) *C.char {
	t := tgHandle(h)
	if t == nil {
		return nil
	}
	params := &bot.DeleteWebhookParams{
		DropPendingUpdates: dropPending != 0,
	}
	ok, err := t.bot.DeleteWebhook(context.Background(), params)
	if err != nil {
		return t.fail(err)
	}
	return t.ok(ok)
}

//export tg_get_webhook_info
func tg_get_webhook_info(h *C.tg_bot) *C.char {
	t := tgHandle(h)
	if t == nil {
		return nil
	}
	res, err := t.bot.GetWebhookInfo(context.Background())
	if err != nil {
		return t.fail(err)
	}
	return t.ok(res)
}

//export tg_delete_message
func tg_delete_message(h *C.tg_bot, chatID C.longlong, messageID C.longlong) *C.char {
	t := tgHandle(h)
	if t == nil {
		return nil
	}
	params := &bot.DeleteMessageParams{
		ChatID:    int64(chatID),
		MessageID: int(messageID),
	}
	ok, err := t.bot.DeleteMessage(context.Background(), params)
	if err != nil {
		return t.fail(err)
	}
	return t.ok(ok)
}

//export tg_edit_message_text
func tg_edit_message_text(h *C.tg_bot, chatID C.longlong, messageID C.longlong, text *C.char, parseMode *C.char) *C.char {
	t := tgHandle(h)
	if t == nil {
		return nil
	}
	if text == nil {
		return t.fail(errors.New("text is NULL"))
	}
	params := &bot.EditMessageTextParams{
		ChatID:    int64(chatID),
		MessageID: int(messageID),
		Text:      C.GoString(text),
		ParseMode: parseModeArg(parseMode),
	}
	res, err := t.bot.EditMessageText(context.Background(), params)
	if err != nil {
		return t.fail(err)
	}
	return t.ok(res)
}

//export tg_answer_callback_query
func tg_answer_callback_query(h *C.tg_bot, callbackQueryID *C.char, text *C.char, showAlert C.int, url *C.char, cacheTime C.int) *C.char {
	t := tgHandle(h)
	if t == nil {
		return nil
	}
	if callbackQueryID == nil {
		return t.fail(errors.New("callback_query_id is NULL"))
	}
	params := &bot.AnswerCallbackQueryParams{
		CallbackQueryID: C.GoString(callbackQueryID),
		ShowAlert:       showAlert != 0,
		CacheTime:       int(cacheTime),
	}
	if text != nil {
		params.Text = C.GoString(text)
	}
	if url != nil {
		params.URL = C.GoString(url)
	}
	ok, err := t.bot.AnswerCallbackQuery(context.Background(), params)
	if err != nil {
		return t.fail(err)
	}
	return t.ok(ok)
}

//export tg_get_file
func tg_get_file(h *C.tg_bot, fileID *C.char) *C.char {
	t := tgHandle(h)
	if t == nil {
		return nil
	}
	if fileID == nil {
		return t.fail(errors.New("file_id is NULL"))
	}
	res, err := t.bot.GetFile(context.Background(), &bot.GetFileParams{
		FileID: C.GoString(fileID),
	})
	if err != nil {
		return t.fail(err)
	}
	return t.ok(res)
}

//export tg_free_string
func tg_free_string(s *C.char) {
	if s != nil {
		C.free(unsafe.Pointer(s))
	}
}

//export tg_last_error
func tg_last_error(h *C.tg_bot) *C.char {
	t := tgHandle(h)
	if t == nil {
		return nil
	}
	t.mu.Lock()
	defer t.mu.Unlock()
	return t.lastErr
}

//export tg_version
func tg_version() *C.char {
	return versionCString
}

func main() {}
