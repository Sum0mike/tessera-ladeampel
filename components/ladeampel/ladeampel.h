#pragma once

#include "esphome/core/component.h"
#include "esphome/components/smart_display/plugin_api.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace esphome::ladeampel {

using tessera::Font;
using tessera::Tone;
namespace ui = tessera::ui;

// MDI-Codepoints aus Tesseras festem Icon-Set (packages/core.yaml)
constexpr uint32_t ICON_PLUG = 0xF06A5;          // power-plug
constexpr uint32_t ICON_FLASH = 0xF0241;         // flash
constexpr uint32_t ICON_SOLAR = 0xF0A72;         // solar-power
constexpr uint32_t ICON_HOME_BATTERY = 0xF1901;  // home-battery
constexpr uint32_t ICON_CAR_ELECTRIC = 0xF0B6C;  // car-electric

class LadeampelTile : public tessera::Tile {
 public:
  void create(const tessera::TileContext &ctx) override {
    lv_obj_t *root = ctx.parent;

    // Optionen kopieren (ctx.options ist nur während create() gültig)
    const char *tile_name = (ctx.name && *ctx.name) ? ctx.name : "Ladeampel";
    copy_str_(title_text_, sizeof(title_text_), tile_name, "Ladeampel");
    copy_str_(label_pv_text_, sizeof(label_pv_text_), ctx.options["label_pv"] | "", "PV-Prognose");
    copy_str_(label_haus_text_, sizeof(label_haus_text_), ctx.options["label_haus"] | "", "Hausverbrauch");
    copy_str_(label_auto_text_, sizeof(label_auto_text_), ctx.options["label_auto"] | "", "Autobedarf");

    // ---- 1. Ampel skaliert immer über die volle Kachelhöhe ----
    const int housing_h = std::max(ui::px(36), ctx.height);
    int dot_size = std::max(ui::px(8), (housing_h * 10) / 44);  // 3 Lampen ≈ 68 % der Gesamthöhe
    int halo_extra = std::max(ui::px(4), dot_size / 3);
    int housing_pad = std::max(ui::px(4), halo_extra / 2 + ui::px(2));
    int housing_w = dot_size + 2 * housing_pad;

    // Auf sehr schmalen Kacheln (z. B. 1x2) Breite begrenzen, damit Platz für die Chips bleibt
    const int max_housing_w = std::max(ui::px(24), (ctx.width * 55) / 100);
    if (housing_w > max_housing_w) {
      housing_w = max_housing_w;
      housing_pad = std::max(ui::px(3), housing_w / 6);
      dot_size = std::max(ui::px(8), housing_w - 2 * housing_pad);
      halo_extra = std::max(ui::px(3), std::min(dot_size / 3, housing_pad * 2 - ui::px(2)));
    }
    const int halo_size = dot_size + halo_extra;
    const int lamp_gap = std::max(ui::px(3), (housing_h - 3 * dot_size - 2 * housing_pad) / 2);

    // Prüfen, ob wir im Kompakt-Modus sind (1 Spalte, z. B. 1x1 / 1x2 -> nur Ampel + Stecker/Laden-Chips)
    const int col_gap = std::max(ui::px(6), std::min(ui::mm(4), ctx.width / 22));
    const int min_text_area = ui::text_width("99.9 kWh", Font::BODY) + ui::px(48);
    const bool compact_only = (ctx.columns <= 1) || (ctx.width - housing_w - col_gap < min_text_area);

    // ---- 2. Ampel-Gehäuse erstellen ----
    const int housing_x = compact_only ? std::max(0, (ctx.width - housing_w - col_gap - std::max(ui::px(24), housing_w * 7 / 10)) / 2) : 0;
    housing_ = ui::block(root, theme::TRACK);
    lv_obj_set_pos(housing_, housing_x, 0);
    lv_obj_set_size(housing_, housing_w, housing_h);
    lv_obj_set_style_radius(housing_, housing_w / 2, 0);
    lv_obj_set_style_pad_all(housing_, 0, 0);
    lv_obj_set_style_border_width(housing_, 1, 0);
    lv_obj_set_style_border_color(housing_, ui::color(theme::LINE), 0);

    const int inner_lamps_h = 3 * dot_size + 2 * lamp_gap;
    const int first_lamp_y = std::max(0, (housing_h - inner_lamps_h) / 2);
    const int dot_x = (housing_w - dot_size) / 2;

    make_lamp_(housing_, dot_x, first_lamp_y, dot_size, halo_size, halo_red_, dot_red_);
    make_lamp_(housing_, dot_x, first_lamp_y + dot_size + lamp_gap, dot_size, halo_size, halo_yellow_, dot_yellow_);
    make_lamp_(housing_, dot_x, first_lamp_y + 2 * (dot_size + lamp_gap), dot_size, halo_size, halo_green_, dot_green_);

    // ---- 3. Kompakt-Modus (1x1 / 1x2): große Ampel + 2 gestapelte Status-Chips ----
    if (compact_only) {
      const int rem_w = std::max(1, ctx.width - (housing_x + housing_w + col_gap));
      const int chip_gap = std::max(ui::px(6), ctx.height / 14);
      const int chip_size = std::max(ui::px(22), std::min(rem_w, (ctx.height - chip_gap) / 2));
      const Font chip_font = (chip_size >= ui::line_height(Font::ICON) + ui::px(8)) ? Font::ICON : Font::ICON_SMALL;
      const int chip_x = housing_x + housing_w + col_gap + std::max(0, (rem_w - chip_size) / 2);
      const int stack_h = 2 * chip_size + chip_gap;
      const int stack_y = std::max(0, (ctx.height - stack_h) / 2);

      make_chip_(root, chip_x, stack_y, chip_size, chip_font, ICON_PLUG, plug_chip_, plug_icon_);
      make_chip_(root, chip_x, stack_y + chip_size + chip_gap, chip_size, chip_font, ICON_FLASH, charge_chip_,
                 charge_icon_);
      apply_visuals_();
      return;
    }

    // ---- 4. Standard-/Groß-Modus (ab 2x1 bis 4x4): skalierende Schriften & Layout ----
    const int info_x = housing_w + col_gap;
    const int info_w = std::max(1, ctx.width - info_x);

    // Dynamische Schriftgrößen passend zur Kachelgröße
    const bool large_tile = (ctx.height >= ui::px(195) && info_w >= ui::px(220));
    const bool xlarge_tile = (ctx.height >= ui::px(260) && info_w >= ui::px(280));
    const Font title_font = xlarge_tile ? Font::HEADLINE : Font::TITLE;
    const Font row_font = large_tile ? Font::BODY_LARGE : Font::BODY;
    const Font chip_icon_font = xlarge_tile ? Font::ICON : Font::ICON_SMALL;
    const Font row_icon_font = large_tile ? Font::ICON_SMALL : Font::ICON_SMALL;

    const int title_h = ui::line_height(title_font);
    const int row_text_h = ui::line_height(row_font);
    const int chip_icon_h = ui::line_height(chip_icon_font);
    const int row_icon_h = ui::line_height(row_icon_font);

    const int chip_size = std::max(title_h, chip_icon_h + ui::px(8));
    const int chip_gap = ui::px(6);
    const int header_h = std::max(title_h, chip_size);

    // Prüfen, ob Header + 3 Zeilen untereinander passen (bei sehr flacher 2x1-Kachel ggf. kompakter)
    const bool show_header = ctx.height >= header_h + 3 * row_text_h + ui::px(6);
    const int avail_for_rows = show_header ? (ctx.height - header_h - ui::px(6)) : ctx.height;
    const int min_pill_h = std::max(row_text_h, row_icon_h) + ui::px(8);
    const bool use_pills = avail_for_rows >= 3 * min_pill_h + ui::px(10);

    int rows_x = info_x;
    int rows_w = info_w;
    int rows_y = 0;
    int row_h = row_text_h;
    int row_gap = ui::px(3);

    if (show_header) {
      const int header_gap = use_pills ? std::max(ui::px(6), std::min(ui::px(14), avail_for_rows / 14))
                                       : std::max(ui::px(3), (avail_for_rows - 3 * row_text_h) / 4);
      const int rows_area_h = std::max(3 * row_text_h, ctx.height - header_h - header_gap);
      row_gap = use_pills ? std::max(ui::px(4), std::min(ui::px(10), rows_area_h / 18))
                          : std::max(ui::px(2), std::min(ui::px(6), (rows_area_h - 3 * row_text_h) / 2));
      row_h = use_pills ? std::max(min_pill_h, (rows_area_h - 2 * row_gap) / 3) : row_text_h;

      const int total_h = header_h + header_gap + 3 * row_h + 2 * row_gap;
      const int top_y = std::max(0, (ctx.height - total_h) / 2);

      // Titel links
      const int chips_total_w = 2 * chip_size + chip_gap;
      const int title_w = std::max(1, info_w - chips_total_w - ui::px(6));
      title_ = ui::label(root, title_font, theme::INK);
      lv_obj_set_pos(title_, info_x, top_y + (header_h - title_h) / 2);
      lv_obj_set_width(title_, title_w);
      ui::set_text(title_, title_text_);

      // Stecker- & Lade-Chip rechts
      const int plug_x = info_x + info_w - chips_total_w;
      const int charge_x = plug_x + chip_size + chip_gap;
      const int chip_y = top_y + (header_h - chip_size) / 2;
      make_chip_(root, plug_x, chip_y, chip_size, chip_icon_font, ICON_PLUG, plug_chip_, plug_icon_);
      make_chip_(root, charge_x, chip_y, chip_size, chip_icon_font, ICON_FLASH, charge_chip_, charge_icon_);

      rows_y = top_y + header_h + header_gap;
    } else {
      // Ultra-flache 2x1-Kachel: 3 Zeilen links, 2 kleine Chips rechts vertikal gestapelt
      const int small_chip = std::max(ui::px(20), std::min(ui::px(28), (ctx.height - ui::px(4)) / 2));
      const int chip_x = info_x + info_w - small_chip;
      const int stack_gap = ui::px(4);
      const int stack_y = std::max(0, (ctx.height - (2 * small_chip + stack_gap)) / 2);
      make_chip_(root, chip_x, stack_y, small_chip, Font::ICON_SMALL, ICON_PLUG, plug_chip_, plug_icon_);
      make_chip_(root, chip_x, stack_y + small_chip + stack_gap, small_chip, Font::ICON_SMALL, ICON_FLASH,
                 charge_chip_, charge_icon_);

      rows_w = std::max(1, info_w - small_chip - ui::px(6));
      row_h = row_text_h;
      row_gap = std::max(ui::px(1), std::min(ui::px(4), (ctx.height - 3 * row_h) / 2));
      rows_y = std::max(0, (ctx.height - (3 * row_h + 2 * row_gap)) / 2);
    }

    const int val_w = std::min(rows_w / 2, ui::text_width("999.9 kWh", row_font) + ui::px(4));

    make_row_(root, rows_x, rows_y, rows_w, row_h, val_w, use_pills, row_font, row_icon_font, ICON_SOLAR,
              label_pv_text_, row_pv_bg_, row_pv_icon_, row_pv_lbl_, row_pv_val_);
    make_row_(root, rows_x, rows_y + row_h + row_gap, rows_w, row_h, val_w, use_pills, row_font, row_icon_font,
              ICON_HOME_BATTERY, label_haus_text_, row_haus_bg_, row_haus_icon_, row_haus_lbl_, row_haus_val_);
    make_row_(root, rows_x, rows_y + 2 * (row_h + row_gap), rows_w, row_h, val_w, use_pills, row_font, row_icon_font,
              ICON_CAR_ELECTRIC, label_auto_text_, row_auto_bg_, row_auto_icon_, row_auto_lbl_, row_auto_val_);

    apply_visuals_();
  }

  void on_state(JsonObjectConst data) override {
    JsonObjectConst entities = data["entities"].as<JsonObjectConst>();
    if (entities.isNull()) return;

    const char *state = entities["ampel"]["state"] | "grau";
    plugged_ = is_plugged_(entities["stecker"]["state"] | "");
    charging_ = is_charging_(entities["laden"]["state"] | "");

    const float pv = std::max(read_float_(entities["pv_rest"]["state"] | ""), 0.0f);
    const float haus = read_float_(entities["haus_rest"]["state"] | "") +
                       read_float_(entities["speicher_bedarf"]["state"] | "");
    const float auto_kwh = read_float_(entities["auto_bedarf"]["state"] | "");

    if (strcmp(state, "rot") == 0) {
      light_ = Light::RED;
    } else if (strcmp(state, "gelb") == 0) {
      light_ = Light::YELLOW;
    } else if (strcmp(state, "grün") == 0 || strcmp(state, "gruen") == 0) {
      light_ = Light::GREEN;
    } else {
      light_ = Light::OFF;
    }

    apply_visuals_();

    set_kwh_(row_pv_val_, pv);
    set_kwh_(row_haus_val_, haus);
    set_kwh_(row_auto_val_, auto_kwh);
  }

  void on_theme() override {
    if (housing_) {
      lv_obj_set_style_bg_color(housing_, ui::color(theme::TRACK), 0);
      lv_obj_set_style_border_color(housing_, ui::color(theme::LINE), 0);
    }
    if (title_) ui::set_color(title_, theme::INK);
    retheme_row_(row_pv_bg_, row_pv_icon_, row_pv_lbl_, row_pv_val_);
    retheme_row_(row_haus_bg_, row_haus_icon_, row_haus_lbl_, row_haus_val_);
    retheme_row_(row_auto_bg_, row_auto_icon_, row_auto_lbl_, row_auto_val_);
    apply_visuals_();
  }

 private:
  enum class Light : uint8_t { OFF, RED, YELLOW, GREEN };

  lv_obj_t *housing_{nullptr};
  lv_obj_t *halo_red_{nullptr};
  lv_obj_t *halo_yellow_{nullptr};
  lv_obj_t *halo_green_{nullptr};
  lv_obj_t *dot_red_{nullptr};
  lv_obj_t *dot_yellow_{nullptr};
  lv_obj_t *dot_green_{nullptr};

  lv_obj_t *title_{nullptr};
  lv_obj_t *plug_chip_{nullptr};
  lv_obj_t *plug_icon_{nullptr};
  lv_obj_t *charge_chip_{nullptr};
  lv_obj_t *charge_icon_{nullptr};

  lv_obj_t *row_pv_bg_{nullptr};
  lv_obj_t *row_pv_icon_{nullptr};
  lv_obj_t *row_pv_lbl_{nullptr};
  lv_obj_t *row_pv_val_{nullptr};

  lv_obj_t *row_haus_bg_{nullptr};
  lv_obj_t *row_haus_icon_{nullptr};
  lv_obj_t *row_haus_lbl_{nullptr};
  lv_obj_t *row_haus_val_{nullptr};

  lv_obj_t *row_auto_bg_{nullptr};
  lv_obj_t *row_auto_icon_{nullptr};
  lv_obj_t *row_auto_lbl_{nullptr};
  lv_obj_t *row_auto_val_{nullptr};

  char title_text_[32]{};
  char label_pv_text_[32]{};
  char label_haus_text_[32]{};
  char label_auto_text_[32]{};
  Light light_{Light::OFF};
  bool plugged_{false};
  bool charging_{false};

  static void copy_str_(char *dst, size_t size, const char *src, const char *fallback) {
    const char *use = (src && *src) ? src : fallback;
    snprintf(dst, size, "%s", use);
  }

  static void make_lamp_(lv_obj_t *parent, int x, int y, int dot_size, int halo_size, lv_obj_t *&halo,
                         lv_obj_t *&dot) {
    const int offset = (halo_size - dot_size) / 2;
    halo = ui::block(parent, theme::TRACK);
    lv_obj_set_pos(halo, x - offset, y - offset);
    lv_obj_set_size(halo, halo_size, halo_size);
    lv_obj_set_style_radius(halo, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_opa(halo, LV_OPA_TRANSP, 0);

    dot = ui::block(parent, theme::TRACK);
    lv_obj_set_pos(dot, x, y);
    lv_obj_set_size(dot, dot_size, dot_size);
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
  }

  static void make_chip_(lv_obj_t *parent, int x, int y, int size, Font icon_font, uint32_t codepoint,
                         lv_obj_t *&chip, lv_obj_t *&icon) {
    chip = ui::block(parent, theme::TRACK);
    lv_obj_set_pos(chip, x, y);
    lv_obj_set_size(chip, size, size);
    lv_obj_set_style_radius(chip, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_pad_all(chip, 0, 0);

    icon = ui::label(chip, icon_font, theme::MUTED);
    ui::set_text(icon, ui::icon(codepoint));
    lv_obj_center(icon);
  }

  static void make_row_(lv_obj_t *parent, int x, int y, int w, int h, int val_w, bool pill, Font text_font,
                        Font icon_font, uint32_t codepoint, const char *label_text, lv_obj_t *&bg, lv_obj_t *&icon,
                        lv_obj_t *&lbl, lv_obj_t *&val) {
    lv_obj_t *host = parent;
    int rx = x;
    int ry = y;
    int inner_w = w;

    if (pill) {
      bg = ui::block(parent, theme::TRACK);
      lv_obj_set_pos(bg, x, y);
      lv_obj_set_size(bg, w, h);
      lv_obj_set_style_radius(bg, std::min(ui::px(10), h / 3), 0);
      lv_obj_set_style_pad_all(bg, 0, 0);
      lv_obj_set_style_bg_opa(bg, LV_OPA_60, 0);
      host = bg;
      const int pad_x = std::max(ui::px(8), h / 4);
      rx = pad_x;
      ry = 0;
      inner_w = std::max(1, w - 2 * pad_x);
    }

    const int text_h = ui::line_height(text_font);
    const int icon_h = ui::line_height(icon_font);
    const int text_y = ry + std::max(0, (h - text_h) / 2);

    int lbl_x = rx;
    if (pill) {
      icon = ui::label(host, icon_font, theme::MUTED);
      ui::set_text(icon, ui::icon(codepoint));
      lv_obj_set_pos(icon, rx, ry + std::max(0, (h - icon_h) / 2));
      lbl_x = rx + icon_h + ui::px(6);
    }

    const int lbl_w = std::max(1, (rx + inner_w) - val_w - ui::px(6) - lbl_x);

    lbl = ui::label(host, text_font, theme::MUTED);
    lv_obj_set_pos(lbl, lbl_x, text_y);
    lv_obj_set_width(lbl, lbl_w);
    ui::set_text(lbl, label_text);

    val = ui::label(host, text_font, theme::INK);
    lv_obj_set_pos(val, rx + inner_w - val_w, text_y);
    lv_obj_set_width(val, val_w);
    lv_obj_set_style_text_align(val, LV_TEXT_ALIGN_RIGHT, 0);
    ui::set_text(val, "–");
  }

  static void retheme_row_(lv_obj_t *bg, lv_obj_t *icon, lv_obj_t *lbl, lv_obj_t *val) {
    if (bg) lv_obj_set_style_bg_color(bg, ui::color(theme::TRACK), 0);
    if (icon) ui::set_color(icon, theme::MUTED);
    if (lbl) ui::set_color(lbl, theme::MUTED);
    if (val) ui::set_color(val, theme::INK);
  }

  void apply_visuals_() {
    set_lamp_(halo_red_, dot_red_, light_ == Light::RED, Tone::ALERT);
    set_lamp_(halo_yellow_, dot_yellow_, light_ == Light::YELLOW, Tone::BUSY);
    set_lamp_(halo_green_, dot_green_, light_ == Light::GREEN, Tone::GOOD);

    set_chip_(plug_chip_, plug_icon_, plugged_, Tone::ACCENT);
    set_chip_(charge_chip_, charge_icon_, charging_, Tone::GOOD);
  }

  static void set_lamp_(lv_obj_t *halo, lv_obj_t *dot, bool active, Tone tone) {
    if (halo) {
      if (active) {
        ui::set_fill(halo, tone, theme::INK);
        lv_obj_set_style_opa(halo, LV_OPA_30, 0);
      } else {
        lv_obj_set_style_opa(halo, LV_OPA_TRANSP, 0);
      }
    }
    if (dot) {
      if (active) {
        ui::set_fill(dot, tone, theme::INK);
        lv_obj_set_style_opa(dot, LV_OPA_COVER, 0);
      } else {
        ui::set_fill(dot, Tone::NORMAL, theme::INK);
        lv_obj_set_style_opa(dot, LV_OPA_20, 0);
      }
    }
  }

  static void set_chip_(lv_obj_t *chip, lv_obj_t *icon, bool active, Tone tone) {
    if (chip) {
      if (active) {
        lv_obj_set_style_bg_color(chip, ui::tone_color(tone, theme::TRACK), 0);
        lv_obj_set_style_bg_opa(chip, LV_OPA_20, 0);
      } else {
        lv_obj_set_style_bg_color(chip, ui::color(theme::TRACK), 0);
        lv_obj_set_style_bg_opa(chip, LV_OPA_60, 0);
      }
    }
    if (icon) {
      if (active) {
        ui::set_tone(icon, tone, theme::MUTED);
        lv_obj_set_style_opa(icon, LV_OPA_COVER, 0);
      } else {
        ui::set_color(icon, theme::MUTED);
        lv_obj_set_style_opa(icon, LV_OPA_40, 0);
      }
    }
  }

  static void set_kwh_(lv_obj_t *label, float val) {
    if (!label) return;
    char buf[24];
    snprintf(buf, sizeof(buf), "%.1f kWh", val);
    ui::set_text(label, buf);
  }

  static std::string to_lower_(const char *s) {
    std::string out;
    if (!s) return out;
    out.reserve(strlen(s));
    for (; *s; ++s) {
      out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(*s))));
    }
    return out;
  }

  static bool is_positive_number_(const char *s) {
    if (!s || !*s) return false;
    char *end = nullptr;
    const float v = strtof(s, &end);
    return (end != s && v > 0.0f);
  }

  static bool is_plugged_(const char *s) {
    if (!s || !*s) return false;
    const std::string low = to_lower_(s);
    if (low == "off" || low == "false" || low == "0" || low == "no" || low == "nein" ||
        low == "none" || low == "unknown" || low == "unavailable" || low == "disconnected" ||
        low == "unplugged" || low == "not connected" || low == "no car connected" ||
        low == "getrennt" || low.find("no car") != std::string::npos ||
        low.find("not connected") != std::string::npos || low.find("disconnected") != std::string::npos ||
        low.find("kein fahrzeug") != std::string::npos || low.find("nicht verbunden") != std::string::npos) {
      return false;
    }
    if (low == "on" || low == "true" || low == "1" || low == "yes" || low == "ja" ||
        low == "lädt" || low == "Lädt" || low == "laedt" ||
        low.find("connect") != std::string::npos || low.find("plug") != std::string::npos ||
        low.find("charg") != std::string::npos || low.find("wait") != std::string::npos ||
        low.find("pv power") != std::string::npos || low.find("gesteckt") != std::string::npos ||
        low.find("ready") != std::string::npos || low.find("bereit") != std::string::npos ||
        low.find("finished") != std::string::npos || low.find("complete") != std::string::npos ||
        low.find("paused") != std::string::npos) {
      return true;
    }
    return is_positive_number_(s);
  }

  static bool is_charging_(const char *s) {
    if (!s || !*s) return false;
    if (strstr(s, "Lädt") != nullptr || strstr(s, "lädt") != nullptr) return true;
    const std::string low = to_lower_(s);
    if (low == "off" || low == "false" || low == "0" || low == "no" || low == "nein" ||
        low == "none" || low == "unknown" || low == "unavailable" || low == "bereit" ||
        low == "ready" || low == "idle" || low == "waiting" || low == "paused" ||
        low == "finished" || low == "complete" || low.find("waiting") != std::string::npos ||
        low.find("no car") != std::string::npos || low.find("disconnected") != std::string::npos) {
      return false;
    }
    if (low == "on" || low == "true" || low == "1" || low == "yes" || low == "ja" ||
        low == "active" || low == "aktiv" || low == "laedt" ||
        low.find("charg") != std::string::npos) {
      return true;
    }
    return is_positive_number_(s);
  }

  static float read_float_(const char *s) {
    if (!s || !*s) return 0.0f;
    return strtof(s, nullptr);
  }
};

class LadeampelPlugin : public esphome::Component, public tessera::Plugin {
 public:
  void setup() override {
    add_tile("status", []() { return new LadeampelTile(); });
  }
};

}  // namespace esphome::ladeampel
