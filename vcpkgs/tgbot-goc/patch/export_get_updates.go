package bot

import (
	"context"
	"encoding/json"
)

// GetUpdatesRaw calls Telegram getUpdates and returns the raw JSON array of
// updates. It is added by the vcpkg tgbot-goc port so the C ABI can expose
// long polling without decoding and re-encoding every update.
func (b *Bot) GetUpdatesRaw(ctx context.Context, offset int64, limit int, timeout int, allowed []string) ([]byte, error) {
	params := &getUpdatesParams{
		Offset:  offset,
		Limit:   limit,
		Timeout: timeout,
	}
	if allowed != nil {
		params.AllowedUpdates = AllowedUpdates(allowed)
	}

	var updates []json.RawMessage
	if err := b.rawRequest(ctx, "getUpdates", params, &updates); err != nil {
		return nil, err
	}
	if updates == nil {
		updates = []json.RawMessage{}
	}
	return json.Marshal(updates)
}
