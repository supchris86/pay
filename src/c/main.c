/*
 * Pay — payment QR codes on the Pebble (built for the Pebble Steel).
 *
 * Shows up to 8 payment QR codes (Lightning, Venmo, Cash App or any payment link) that are set up once in the
 * Pebble phone app. The first code shows when Pay opens; UP and DOWN move through the rest; SELECT switches between
 * the QR code and its text (to read it out or check it). The codes are kept on the watch, so Pay works without the
 * phone nearby. The QR codes are drawn on the watch itself (Project Nayuki's QR Code generator, MIT licence).
 *
 * Copyright (C) 2026 supchris86. GPL-3.0-or-later (see LICENSE).
 */
#include <pebble.h>
#include "qrcodegen.h"

#define MAX_CODES     8
#define LABEL_LEN     32    // shown on the watch, under the code
#define PAYLOAD_LEN   251   // what the QR code holds (a persist value is at most 256 bytes)
#define QR_MAX_VER    13    // 69 x 69 modules: 2 px each still fits the Steel's 144 px screen with a quiet zone
#define BAR_H         28    // the label bar at the bottom

// Where the codes are kept on the watch.
#define KEY_COUNT     1
#define KEY_LABEL     100   // + index
#define KEY_PAYLOAD   200   // + index

static Window *s_window;
static Layer *s_layer;

static int s_count;
static int s_current;
static bool s_show_text;            // SELECT: the code's text instead of its QR code
static char s_labels[MAX_CODES][LABEL_LEN];
static char s_payloads[MAX_CODES][PAYLOAD_LEN];

// The QR code for the code on screen (encoded only when it changes).
static uint8_t s_qr[qrcodegen_BUFFER_LEN_FOR_VERSION(QR_MAX_VER)];
static uint8_t s_qr_tmp[qrcodegen_BUFFER_LEN_FOR_VERSION(QR_MAX_VER)];
static int s_qr_for = -1;           // index the QR buffer holds, -1 for none
static bool s_qr_ok;

// ---------------------------------------------------------------------------------------------------------------
// Codes
// ---------------------------------------------------------------------------------------------------------------

static void __attribute__((unused)) load_codes(void) {
  s_count = persist_exists(KEY_COUNT) ? persist_read_int(KEY_COUNT) : 0;
  if (s_count < 0 || s_count > MAX_CODES) s_count = 0;
  for (int i = 0; i < s_count; i++) {
    s_labels[i][0] = s_payloads[i][0] = '\0';
    persist_read_string(KEY_LABEL + i, s_labels[i], LABEL_LEN);
    persist_read_string(KEY_PAYLOAD + i, s_payloads[i], PAYLOAD_LEN);
  }
}

#ifdef PAY_DEMO
// Sample codes for the store screenshots (PAY_DEMO=1 pebble build).
static void load_demo(void) {
  static const char *labels[] = { "Lightning", "Venmo", "Cash App", "Tip jar" };
  static const char *payloads[] = {
    "lightning:pay@example.com",
    "https://venmo.com/u/Pay-Demo",
    "https://cash.app/$PayDemo",
    "LIGHTNING:LNURL1DP68GURN8GHJ7MRWW4EXCTNXD9SHG6NPVCHXXMMD9AKXUATJDSKHQCTE8AEK2UMND9HKU0TZXSCRVVE5XGUNQDPHX5CNWVPCXGEJ7"
  };
  s_count = 4;
  for (int i = 0; i < s_count; i++) {
    strncpy(s_labels[i], labels[i], LABEL_LEN - 1);
    strncpy(s_payloads[i], payloads[i], PAYLOAD_LEN - 1);
  }
}
#endif

static bool ensure_qr(void) {
  if (s_count == 0) return false;
  if (s_qr_for != s_current) {
    s_qr_for = s_current;
    s_qr_ok = qrcodegen_encodeText(s_payloads[s_current], s_qr_tmp, s_qr, qrcodegen_Ecc_LOW,
                                   qrcodegen_VERSION_MIN, QR_MAX_VER, qrcodegen_Mask_AUTO, true);
  }
  return s_qr_ok;
}

// ---------------------------------------------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------------------------------------------

static void draw_text(GContext *ctx, const char *text, const char *font_key, GRect box, GTextAlignment align) {
  graphics_draw_text(ctx, text, fonts_get_system_font(font_key), box, GTextOverflowModeWordWrap, align, NULL);
}

static void draw_bar(GContext *ctx, GRect b) {
  GRect bar = GRect(0, b.size.h - BAR_H, b.size.w, BAR_H);
  graphics_context_set_fill_color(ctx, GColorBlack);
  graphics_fill_rect(ctx, bar, 0, GCornerNone);
  graphics_context_set_text_color(ctx, GColorWhite);
  char pos[24] = "";
  if (s_count > 1) snprintf(pos, sizeof(pos), "%d/%d", s_current + 1, s_count);
  int pos_w = s_count > 1 ? 34 : 0;
  const char *label = s_labels[s_current][0] ? s_labels[s_current] : "Pay";
  graphics_draw_text(ctx, label, fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD),
                     GRect(6, bar.origin.y + 2, b.size.w - 12 - pos_w, 22), GTextOverflowModeTrailingEllipsis,
                     GTextAlignmentLeft, NULL);
  if (pos_w) {
    draw_text(ctx, pos, FONT_KEY_GOTHIC_18, GRect(b.size.w - pos_w - 6, bar.origin.y + 2, pos_w, 22), GTextAlignmentRight);
  }
}

static void draw_qr(GContext *ctx, GRect b) {
  int size = qrcodegen_getSize(s_qr);
  int area_h = b.size.h - BAR_H;
  int avail = (b.size.w < area_h ? b.size.w : area_h) - 2;
  int scale = avail / (size + 2);              // at least one module of white around the code
  if (scale < 1) scale = 1;
  int px = size * scale;
  int x0 = (b.size.w - px) / 2;
  int y0 = (area_h - px) / 2;
  graphics_context_set_fill_color(ctx, GColorBlack);
  for (int y = 0; y < size; y++) {
    int run = -1;                               // start of the current run of dark modules
    for (int x = 0; x <= size; x++) {
      bool dark = x < size && qrcodegen_getModule(s_qr, x, y);
      if (dark && run < 0) run = x;
      if (!dark && run >= 0) {
        graphics_fill_rect(ctx, GRect(x0 + run * scale, y0 + y * scale, (x - run) * scale, scale), 0, GCornerNone);
        run = -1;
      }
    }
  }
}

// Wraps text at any character (links and LNURLs have no spaces, and Pebble's own wrapping would add hyphens that
// aren't part of them). Returns false if it didn't all fit.
static bool draw_wrapped(GContext *ctx, const char *text, GFont font, int line_h, GRect box) {
  char line[64];
  int len = strlen(text), pos = 0, y = box.origin.y;
  while (pos < len) {
    if (y + line_h > box.origin.y + box.size.h) return false;
    int n = 0;
    while (pos + n < len && n < (int)sizeof(line) - 1) {
      memcpy(line, text + pos, n + 1);
      line[n + 1] = '\0';
      GSize sz = graphics_text_layout_get_content_size(line, font, GRect(0, 0, 1000, line_h + 8),
                                                       GTextOverflowModeFill, GTextAlignmentLeft);
      if (sz.w > box.size.w && n > 0) break;
      n++;
    }
    memcpy(line, text + pos, n);
    line[n] = '\0';
    graphics_draw_text(ctx, line, font, GRect(box.origin.x, y - 3, box.size.w, line_h + 6), GTextOverflowModeFill,
                       GTextAlignmentLeft, NULL);
    pos += n;
    y += line_h;
  }
  return true;
}

static void draw_details(GContext *ctx, GRect b, bool too_long) {
  int w = b.size.w - 16;
  graphics_context_set_text_color(ctx, GColorBlack);
  int y = 6;
  if (too_long) {
    draw_text(ctx, "Too long for a QR code on this watch. Shorten it in the Pay settings.", FONT_KEY_GOTHIC_14,
              GRect(8, y, w, 48), GTextAlignmentLeft);
    y += 50;
  }
  GRect box = GRect(8, y, w, b.size.h - BAR_H - y - 4);
  // Large where it fits; smaller for long LNURLs and links.
  if (strlen(s_payloads[s_current]) > 60) {
    draw_wrapped(ctx, s_payloads[s_current], fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD), 15, box);
  } else {
    draw_wrapped(ctx, s_payloads[s_current], fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD), 20, box);
  }
}

static void draw_empty(GContext *ctx, GRect b) {
  graphics_context_set_text_color(ctx, GColorBlack);
  draw_text(ctx, "Pay", FONT_KEY_GOTHIC_28_BOLD, GRect(0, 22, b.size.w, 34), GTextAlignmentCenter);
  draw_text(ctx, "No payment codes yet.\nAdd up to 8 in the Pay settings in the Pebble app.",
            FONT_KEY_GOTHIC_18, GRect(10, 62, b.size.w - 20, 90), GTextAlignmentCenter);
}

static void update_proc(Layer *layer, GContext *ctx) {
  GRect b = layer_get_bounds(layer);
  graphics_context_set_fill_color(ctx, GColorWhite);
  graphics_fill_rect(ctx, b, 0, GCornerNone);
  if (s_count == 0) {
    draw_empty(ctx, b);
    return;
  }
  bool ok = ensure_qr();
  if (ok && !s_show_text) draw_qr(ctx, b);
  else draw_details(ctx, b, !ok);
  draw_bar(ctx, b);
}

static void redraw(void) {
  if (s_layer) layer_mark_dirty(s_layer);
}

// ---------------------------------------------------------------------------------------------------------------
// Buttons
// ---------------------------------------------------------------------------------------------------------------

static void move(int by) {
  if (s_count < 2) return;
  s_current = (s_current + by + s_count) % s_count;
  s_show_text = false;
  redraw();
}

static void up_click(ClickRecognizerRef r, void *ctx) { move(-1); }
static void down_click(ClickRecognizerRef r, void *ctx) { move(1); }
static void select_click(ClickRecognizerRef r, void *ctx) {
  if (s_count == 0) return;
  s_show_text = !s_show_text;
  redraw();
}

static void click_config(void *ctx) {
  window_single_click_subscribe(BUTTON_ID_UP, up_click);
  window_single_click_subscribe(BUTTON_ID_DOWN, down_click);
  window_single_click_subscribe(BUTTON_ID_SELECT, select_click);
}

// ---------------------------------------------------------------------------------------------------------------
// From the phone: COUNT first (the new number of codes), then INDEX + LABEL + PAYLOAD for each code.
// ---------------------------------------------------------------------------------------------------------------

static void inbox_received(DictionaryIterator *iter, void *context) {
  Tuple *count = dict_find(iter, MESSAGE_KEY_COUNT);
  if (count) {
    int n = (int)count->value->int32;
    if (n < 0) n = 0;
    if (n > MAX_CODES) n = MAX_CODES;
    for (int i = n; i < MAX_CODES; i++) {
      persist_delete(KEY_LABEL + i);
      persist_delete(KEY_PAYLOAD + i);
    }
    persist_write_int(KEY_COUNT, n);
    s_count = n;
    for (int i = 0; i < n; i++) s_labels[i][0] = s_payloads[i][0] = '\0';
    s_current = 0;
    s_show_text = false;
    s_qr_for = -1;
    redraw();
  }
  Tuple *index = dict_find(iter, MESSAGE_KEY_INDEX);
  Tuple *label = dict_find(iter, MESSAGE_KEY_LABEL);
  Tuple *payload = dict_find(iter, MESSAGE_KEY_PAYLOAD);
  if (index && payload) {
    int i = (int)index->value->int32;
    if (i < 0 || i >= MAX_CODES) return;
    if (i >= s_count) {                         // a code past the count we were told: grow to fit it
      s_count = i + 1;
      persist_write_int(KEY_COUNT, s_count);
    }
    snprintf(s_labels[i], LABEL_LEN, "%s", label ? label->value->cstring : "");
    snprintf(s_payloads[i], PAYLOAD_LEN, "%s", payload->value->cstring);
    persist_write_string(KEY_LABEL + i, s_labels[i]);
    persist_write_string(KEY_PAYLOAD + i, s_payloads[i]);
    if (i == s_current) s_qr_for = -1;
    redraw();
  }
}

static void __attribute__((unused)) ask_for_codes(void *data) {
  DictionaryIterator *out;
  if (app_message_outbox_begin(&out) != APP_MSG_OK) return;
  dict_write_uint8(out, MESSAGE_KEY_NEED_CODES, 1);
  app_message_outbox_send();
}

// ---------------------------------------------------------------------------------------------------------------
// App
// ---------------------------------------------------------------------------------------------------------------

#ifdef PAY_DEMO
// Store screenshots: one screen every 8 s (the CI workflow shoots 4 s into each).
static int s_demo_step;
static void demo_tick(void *data) {
  static const int steps[][2] = { {0, 0}, {1, 0}, {2, 0}, {3, 0}, {1, 1}, {3, 1} };
  int n = (int)ARRAY_LENGTH(steps);
  if (s_demo_step < n) {
    s_current = steps[s_demo_step][0];
    s_show_text = steps[s_demo_step][1];
  } else if (s_demo_step == n) {
    s_count = 0;                                // the empty state, last
  }
  s_demo_step++;
  redraw();
  if (s_demo_step <= n) app_timer_register(8000, demo_tick, NULL);
}
#endif

static void window_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  s_layer = layer_create(layer_get_bounds(root));
  layer_set_update_proc(s_layer, update_proc);
  layer_add_child(root, s_layer);
}

static void window_unload(Window *window) {
  layer_destroy(s_layer);
  s_layer = NULL;
}

static void init(void) {
#ifdef PAY_DEMO
  load_demo();
#else
  load_codes();
#endif
  s_window = window_create();
  window_set_background_color(s_window, GColorWhite);
  window_set_click_config_provider(s_window, click_config);
  window_set_window_handlers(s_window, (WindowHandlers){ .load = window_load, .unload = window_unload });
  window_stack_push(s_window, true);

  // Scanners read a lit screen far better: keep the light on while Pay is open.
  light_enable(true);

  app_message_register_inbox_received(inbox_received);
  app_message_open(512, 64);
#ifdef PAY_DEMO
  app_timer_register(1500, demo_tick, NULL);
#else
  // Nothing on the watch yet (a fresh install): ask the phone for the codes it has.
  if (s_count == 0) app_timer_register(1000, ask_for_codes, NULL);
#endif
}

static void deinit(void) {
  light_enable(false);
  window_destroy(s_window);
}

int main(void) {
  init();
  app_event_loop();
  deinit();
}
