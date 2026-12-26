// SPDX-License-Identifier: GPL-3.0-only
// Frozen Android arithmetic. Host tests only.
final class Reviewed {
    // From 685aa78.

    // Artwork.java.drawSource
    static float port_icon_extent(boolean fills, int edge) { return fills ? edge : 0.73F * edge; }
    static float port_icon_right(int edge, float l) { return edge - l; }
    static float port_icon_bottom(int edge, float t) { return edge - t; }

    // Catalog.java.<init>
    static int port_catalog_counts(int start, int m) {
        final int LABEL = 5;
        return start + LABEL * m;
    }
    static int port_catalog_order(int counts) { return counts + 12; }
    static int port_catalog_members(int order, int m) { return order + m + 3; }
    static int port_catalog_headings(int members, int n) { return members + n; }
    static int port_catalog_offers(int headings, int n) { return headings + n; }
    static int port_catalog_app(int i) {
        final int APP = 8;
        return APP * i;
    }

    // Catalog.java.group
    static int port_catalog_group(int order, int i) { return order + i; }

    // Catalog.java.count
    static int port_catalog_end(int at) { return at + 3; }
    static int port_catalog_start(int at) { return at + 2; }

    // Catalog.java.items
    static boolean port_catalog_suggest(int group) {
        final int SUGGEST = -3;
        return group == SUGGEST;
    }
    static boolean port_catalog_hidden(int group) {
        final int HIDDEN = -2;
        return group == HIDDEN;
    }
    static boolean port_catalog_recent(int group) {
        final int RECENT = -1;
        return group == RECENT;
    }
    static int port_catalog_newest(int counts) { return counts + 4; }
    static int port_catalog_recent_count(int counts) { return counts + 1; }

    // Catalog.java.positions
    static int port_catalog_heading_count(int counts) { return counts + 2; }

    // Catalog.java.offered
    static int port_catalog_offer_count(int counts) { return counts + 3; }

    // Coating.java.prepare
    static boolean port_coating_clay(int mode) {
        final int CLAY = 12;
        return mode == CLAY;
    }
    static float port_coating_quarter(float w) { return w * 0.25F; }
    static float port_coating_span(float w, float x, float h, float y) {
        return (w * Math.abs(x) + h * Math.abs(y)) * 0.5F;
    }
    static float port_coating_center_x(float w) { return w * 0.5F; }
    static float port_coating_center_y(float h) { return h * 0.5F; }
    static float port_coating_start_x(float xx, float x, float span) { return xx - x * span; }
    static float port_coating_start_y(float yy, float y, float span) { return yy - y * span; }
    static float port_coating_end_x(float xx, float x, float span) { return xx + x * span; }
    static float port_coating_end_y(float yy, float y, float span) { return yy + y * span; }

    // Coating.java.draw
    static float port_coating_spacing(float w, float h) { return Math.min(w, h) / 12.0F; }
    static boolean port_coating_layer(int i) { return i < 3; }
    static float port_coating_pad(int i, float step) { return (i + 0.5F) * step; }
    static float port_coating_right(float w, float pad) { return w - pad; }
    static float port_coating_bottom(float h, float pad) { return h - pad; }

    // ControlEditor.java.edit
    static boolean port_edit_failed(int result) { return result < 0; }
    static int port_edit_count(int result) { return result & 15; }
    static boolean port_edit_changed(int result) { return (result & (1 << 16)) != 0; }
    static int port_edit_mask(int result) { return (result >>> 4) & 4095; }

    // ControlEditor.java.refresh
    static boolean port_edit_in_limit(int i) {
        final int LIMIT = 12;
        return i < LIMIT;
    }
    static boolean port_edit_available(int mask, int i) { return (mask & (1 << i)) == 0; }
    static boolean port_edit_selected(int i, int count) { return i < count; }
    static boolean port_edit_separator(int i, int count) { return i == count; }

    // ControlEditor.java.onInitializeAccessibilityNodeInfo
    static boolean port_edit_has_previous(int index) { return index > 0; }
    static boolean port_edit_has_next(int index, int count) { return index + 1 < count; }

    // ControlEditor.java.performAccessibilityAction
    static int port_edit_previous(int index) { return index - 1; }
    static int port_edit_next(int index) { return index + 1; }

    // ControlEditorPreview.java.prepare
    static boolean port_preview_is_control(int id) { return id == 12; }
    static boolean port_preview_is_first_page(int id, int page) { return id == 13 && page == 0; }

    // ControlEditorPreview.java.onDraw
    static int port_preview_left(float x) { return (int)x; }
    static int port_preview_top(float y) { return (int)y; }
    static int port_preview_right(float right) { return (int)right; }
    static int port_preview_bottom(float bottom) { return (int)bottom; }
    static boolean port_preview_title(int op) {
        final int TITLE = 3;
        return op == TITLE;
    }

    // ControlGlyphs.java.selectLevel
    static int port_control_level_angle(int n) { return 3 * n; }
    static float port_control_level_radius(int n) { return 4.6F - 0.04F * n; }
    static float port_control_level_y(int n) { return 3 + 15 * n / 100.0F; }

    // ControlPanel.java.updateMusic
    static int port_control_music_changes(int changed) {
        final int PROGRESS = 2048;
        final int HIDE_CLOCK = 16384;
        final int ELAPSED = 4096;
        final int REMAINING = 8192;
        return changed & (PROGRESS | HIDE_CLOCK | ELAPSED | REMAINING);
    }

    // ControlPanel.java.button
    static boolean port_battery_changed(int changed) {
        final int BATTERY = 256;
        return (changed & BATTERY) != 0;
    }
    static int port_battery_level(int battery) { return Math.max(0, battery); }

    // ControlPanel.java.timeoutTile
    static boolean port_skip_timeout(int changed) {
        final int DELAY = 512;
        return (changed & DELAY) == 0;
    }
    static boolean port_uses_seconds(int sec) { return sec < 60; }
    static int port_timeout_minutes(int sec) { return sec / 60; }

    // ControlPanel.java.onDraw
    static boolean port_valid_signal_bar(int i) { return i < 4; }
    static boolean port_signal_bar_lit(int active, int i, int reception) {
        return (active & 1) == 0 && i < reception;
    }

    // ControlPanel.java.status
    static boolean port_airplane_changed(int changed) { return (changed & 1) != 0; }
    static boolean port_airplane_active(int active) { return (active & 1) != 0; }
    static boolean port_wifi_changed(int changed) { return (changed & 2) != 0; }
    static boolean port_wifi_active(int active) { return (active & 2) != 0; }
    static boolean port_lock_changed(int changed) {
        final int LOCKED = 64;
        return (changed & LOCKED) != 0;
    }
    static boolean port_lock_active(int active) {
        final int LOCKED = 64;
        return (active & LOCKED) != 0;
    }
    static boolean port_mute_changed(int changed) {
        final int MUTED = 128;
        return (changed & MUTED) != 0;
    }
    static boolean port_mute_active(int active) {
        final int MUTED = 128;
        return (active & MUTED) != 0;
    }
    static boolean port_update_battery(int changed, int battery) {
        final int BATTERY = 256;
        return (changed & BATTERY) != 0 && battery >= 0;
    }
    static boolean port_low_battery(int battery) { return battery <= 15; }

    // ControlPanel.java.radio
    static boolean port_skip_radio(int changed, int i) { return (changed & (1 << i)) == 0; }
    static boolean port_radio_active(int active, int i) { return (active & (1 << i)) != 0; }

    // ControlPanel.java.keys
    static boolean port_skip_playback(int changed) {
        final int PLAYING = 1024;
        return (changed & PLAYING) == 0;
    }

    // ControlPanel.java.musicPage
    static boolean port_pending_progress(int pending) {
        final int PROGRESS = 2048;
        return (pending & PROGRESS) != 0;
    }
    static boolean port_pending_clock(int pending) {
        final int HIDE_CLOCK = 16384;
        return (pending & HIDE_CLOCK) != 0;
    }
    static boolean port_pending_elapsed(int pending) {
        final int ELAPSED = 4096;
        return (pending & ELAPSED) != 0;
    }
    static boolean port_pending_remaining(int pending) {
        final int REMAINING = 8192;
        return (pending & REMAINING) != 0;
    }

    // ControlPanel.java.<init>
    static int port_control_slider_tint(boolean sound) { return sound ? -10169601 : -10742; }

    // ControlPanel.java.apply
    static int port_control_brightness(int n) { return n * 255 / 100; }

    // ControlPanel.java.select
    static boolean port_control_has_page(int i) { return i < 3; }
    static float port_control_dot_alpha(int i, int n) { return i == n ? 1 : 0.5F; }
    static float port_control_dot_scale(int i, int n) { return i == n ? 1.5F : 1; }
    static boolean port_control_selected(int i, int n) { return i == n; }
    static int port_control_page_accessibility(int i, int n) {
        final int IMPORTANT_FOR_ACCESSIBILITY_AUTO = 0;
        final int IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS = 4;
        return i == n ? IMPORTANT_FOR_ACCESSIBILITY_AUTO : IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS;
    }

    // Customize.java.active
    static int port_customize_color(boolean selected) {
        final int TILE = -13947076;
        return selected ? -14529464 : TILE;
    }

    // Customize.java.grid
    static int port_customize_index(int start, int i) { return start + i; }
    static int port_customize_gap(int count, int used) { return count - used; }

    // Customize.java.choices
    static boolean port_customize_selected(int i, int selected) { return i == selected; }

    // Customize.java.tiles
    static int port_customize_tile_color(int i, int selected) {
        final int TILE = -13947076;
        return i == selected ? -14529464 : TILE;
    }

    // FolderPages.java.showGap
    static int port_folder_gap_words(int pages, int pageSize) {
        final int GAP_STRIDE = 5;
        return Math.min(pages, 3) * pageSize * GAP_STRIDE;
    }

    // FolderPages.java.<init>
    static int port_folder_panel_background(boolean darkPanel) {
        return darkPanel ? -1489356223 : -839321348;
    }
    static int port_folder_strip_width(int width, int pages) { return width * pages; }
    static boolean port_folder_has_pages(int pages) { return pages > 1; }
    static int port_folder_initial_offset(int initial, int width) { return initial * width; }

    // FolderPages.java.animateFolder
    static int port_folder_visible_page(int current, int firstPage) { return current - firstPage; }
    static boolean port_folder_is_mini(int i) {
        final int MINIS = 9;
        return i < MINIS;
    }
    static int port_folder_mini_index(int i) { return i * 6; }
    static boolean port_folder_after_minis(int i) {
        final int MINIS = 9;
        return i >= MINIS;
    }
    static int port_folder_tile_index(int i) {
        final int TILE = 5;
        return TILE + i * 4;
    }
    static int port_folder_tile_target(boolean open, int offset) {
        final int EXPANDED = 47;
        return open ? EXPANDED : offset;
    }
    static int port_folder_panel_target(boolean open) {
        final int EXPANDED = 47;
        final int PANEL = 0;
        return open ? EXPANDED : PANEL;
    }

    // FolderPages.java.fill
    static int port_folder_items_left(int limit, int index) { return limit - index; }
    static int port_folder_label_shadow(boolean darkPanel) { return darkPanel ? -939524096 : -587202561; }

    // FolderPages.java.preparePoses
    static int port_folder_pose_words(int pageSize) {
        final int POSE_STRIDE = 3;
        final int GEOMETRY_STRIDE = 6;
        return pageSize * (POSE_STRIDE + GEOMETRY_STRIDE);
    }
    static int port_folder_page_start(int current, int pageSize) { return current * pageSize; }

    // FolderPages.java.updatePages
    static int port_folder_next_page(int current) { return current + 1; }

    // FolderPages.java.buildDots
    static int port_folder_dot_color(boolean darkPanel) { return darkPanel ? -1 : -16777216; }

    // FolderPages.java.dispatchTouchEvent
    static int port_folder_scroll_origin(int current, int width) { return current * width; }
    static float port_folder_min_touch(int width) { return -width / 2.0F; }
    static float port_folder_max_touch(int width) { return 1.5F * width; }

    // Gallery.java.decode
    static int port_gallery_decode_size(boolean small, int tile) { return small ? tile : 2048; }
    static boolean port_gallery_thumbnail(boolean small, int SDK_INT) { return small && SDK_INT >= 29; }
    static boolean port_gallery_image_decoder(int SDK_INT) { return SDK_INT >= 28; }

    // GlassOptions.java.sample
    static int port_glass_folder_flag(boolean folder) { return folder ? 2 : 0; }

    // GlassPane.java.captureSource
    static int port_pane_opaque_fill(int fill) { return fill | -16777216; }
    static float port_pane_left(int pad, float k, int x) { return pad - k * x; }
    static float port_pane_top(int pad, float k, int y) { return pad - k * y; }

    // GlassPane.java.run
    static int port_pane_pad(int pad) { return 2 * pad; }
    static float port_pane_width(float k, int fullW) { return k * fullW; }
    static float port_pane_height(float k, int fullH) { return k * fullH; }
    static float port_pane_radius(float k, float radius) { return k * radius; }

    // GlassPane.java.apply
    static float port_pane_dest_width(int w) { return (float)w; }
    static float port_pane_dest_height(int height) { return (float)height; }

    // Home.java.dp
    static int port_dp(float v, float density) { return Math.round(v * density); }

    // Home.java.sheet
    static float port_sheet_dim(boolean floating) { return floating ? 0.42F : 0.26F; }
    static boolean port_sheet_framed(boolean floating) { return !floating; }
    static int port_sheet_height(boolean tall) { return tall ? -1 : -2; }

    // Home.java.menu
    static boolean port_menu_has_owner(int owner) { return owner >= 0; }
    static boolean port_menu_missing(int pos) { return pos < 0; }
    static boolean port_menu_placed(int pos) { return pos >= 0; }

    // Home.java.appearance
    static int port_appearance_scale_index(int percent) { return percent / 10 - 8; }
    static int port_appearance_scale(int i) { return 80 + i * 10; }
    static int port_appearance_column_index(int columns) { return columns == 0 ? 0 : columns - 3; }
    static int port_appearance_columns(int i) { return i == 0 ? 0 : i + 3; }

    // LauncherRim.java.draw
    static boolean port_rim_empty(int w, int h) { return w < 1 || h < 1; }
    static int port_rim_width(int w, float k) { return Math.max(1, Math.round(w * k)); }
    static int port_rim_height(int h, float k) { return Math.max(1, Math.round(h * k)); }
    static float port_rim_radius(float r, float k) { return r * k; }
    static float port_rim_density(float d, float k) { return d * k; }

    // LibraryGlass.java.prepareCoverage
    static int port_library_coverage_words(int slots) { return 16 * slots; }

    // LibraryGlass.java.planBatch
    static boolean port_library_needs_space(int needed, int capacity) { return needed > capacity; }
    static int port_library_float_count(boolean legacy, int capacity) {
        final int FLOATS = 338;
        return (legacy ? 2 : FLOATS) * capacity;
    }
    static int port_library_index_count(int capacity) {
        final int INDICES = 864;
        return INDICES * capacity;
    }

    // LibraryShelf.java.<init>
    static int port_library_rect_words(int size) {
        final int RECTS = 6;
        return RECTS + 4 * size;
    }

    // LibraryShelf.java.group
    static int port_library_group_count(int direct, int minis) { return direct + (minis > 0 ? 1 : 0); }
    static int port_library_group_items(int i, int direct, int minis) { return i == direct ? minis : 1; }
    static boolean port_library_on_right(int i) { return i % 2 == 1; }
    static boolean port_library_lower_row(int i) { return i >= 2; }
    static int port_library_mini_column(int j) {
        final int MINI_START = 2;
        return MINI_START + j % 2;
    }
    static int port_library_mini_row(int j) {
        final int MINI_START = 2;
        return MINI_START + j / 2;
    }
    static int port_library_mini_index(int j, int direct) { return j + direct; }

    // LibraryShelf.java.getView
    static int port_library_row_index(int i, int columns) { return (i - 1) * columns; }

    // LibraryShelf.java.onSizeChanged
    static float port_library_opposite_center(int width, float center) { return width - center; }
    static float port_library_midpoint(int height) { return height * 0.5F; }
    static float port_library_button_inset(float radius) { return radius * 0.36F; }
    static float port_library_button_left(float x, float d) { return x - d; }
    static float port_library_button_top(float y, float d) { return y - d; }
    static float port_library_button_right(float x, float d) { return x + d; }
    static float port_library_button_bottom(float y, float d) { return y + d; }
    static float port_library_button_stroke(float radius) { return radius * 0.2F; }

    // LibraryShelf.java.onMeasure
    static int port_library_index_width(int widest, int gutter) { return widest + gutter; }

    // LibraryShelf.java.onDraw
    static float port_library_index_left_center(int gutter, int widest) { return gutter + widest / 2.0F; }
    static float port_library_index_right_center(int widest) { return widest / 2.0F; }
    static int port_library_index_baseline(int i, int pitch, int ascent) { return i * pitch + ascent; }

    // LockIndicator.java.bind
    static int port_lock_indicator_value(boolean on) { return on ? 1 : 0; }

    // LockIndicator.java.update
    static int port_lock_indicator_alpha(boolean on) { return on ? 255 : 0; }

    // LockIndicator.java.onDraw
    static int port_lock_indicator_ink(boolean on) {
        final int BLUE = -16745729;
        return on ? BLUE : -2138338421;
    }
    static int port_lock_indicator_radius(boolean on) { return on ? 10 : 9; }

    // LockPanel.java.<init>
    static boolean port_lock_first(int i) {
        final int FIRST = 1;
        return (i & FIRST) != 0;
    }
    static boolean port_lock_last(int i) {
        final int LAST = 2;
        return (i & LAST) != 0;
    }

    // LockPanel.java.button
    static int port_lock_button(boolean primary, boolean dark) {
        final int BLUE = -16745729;
        return primary ? BLUE : dark ? 452984831 : 301989888;
    }

    // LockPanel.java.glass
    static int port_lock_glass(boolean dark) { return dark ? 352321535 : -1711276033; }
    static int port_lock_stroke(boolean dark) { return dark ? 872415231 : 1308622847; }

    // LockPanel.java.<init>
    static int port_lock_select_offset(boolean select) { return select ? 0 : 68; }

    // LockPanel.java.bind
    static int port_lock_header(int flags) {
        final int HEADER = 4;
        final int VISIBLE = 0;
        final int GONE = 8;
        return (flags & HEADER) != 0 ? VISIBLE : GONE;
    }
    static boolean port_lock_recommended(int flags) {
        final int RECOMMENDED = 8;
        return (flags & RECOMMENDED) != 0;
    }
    static int port_lock_header_gap(int flags, int radius) {
        final int HEADER_GAP = 16;
        return (flags & HEADER_GAP) == 0 ? 0 : radius;
    }
    static int port_lock_corners(int flags) {
        final int FIRST = 1;
        final int LAST = 2;
        return flags & (FIRST | LAST);
    }
    static int port_lock_divider(int flags) {
        final int LAST = 2;
        final int GONE = 8;
        final int VISIBLE = 0;
        return (flags & LAST) != 0 ? GONE : VISIBLE;
    }

    // LockPanel.java.indicate
    static int port_lock_indication(boolean on, boolean dark, int card) {
        return on ? (dark ? -13158601 : -1184275) : card;
    }

    // LockPanel.java.prompt
    static int port_lock_scrim(boolean confirm) { return confirm ? 1711276032 : 1409286144; }
    static int port_lock_inset(boolean confirm) { return confirm ? 32 : 16; }
    static int port_lock_radius(boolean confirm) { return confirm ? 36 : 24; }
    static int port_lock_fill(boolean dark) { return dark ? -232249304 : -218103809; }
    static int port_lock_outline(boolean dark) { return dark ? 872415231 : 1895825407; }

    // LockPanel.java.navigation
    static int port_lock_nav_ink(boolean current, int ink) {
        final int BLUE = -16745729;
        return current ? BLUE : ink;
    }
    static int port_lock_nav_line(boolean current, int line) { return current ? line : 0; }
    static int port_lock_nav_fill(boolean dark) { return dark ? -1725882079 : -1711276033; }

    // LockPanel.java.mark
    static int port_lock_mark_end(int id) { return id + 1; }

    // LockPanel.java.onDraw
    static boolean port_lock_mark_valid(int i, int end) { return i < end; }
    static int port_lock_mark_arg1(int i) { return i + 1; }
    static int port_lock_mark_arg2(int i) { return i + 2; }
    static int port_lock_mark_arg3(int i) { return i + 3; }
    static int port_lock_mark_arg4(int i) { return i + 4; }
    static int port_lock_mark_arg5(int i) { return i + 5; }
    static boolean port_lock_dot(int op, int i, int start, boolean enlarge) {
        final int DOT = 4;
        return op == DOT && (i == start || enlarge);
    }
    static boolean port_lock_nonrect(int op) {
        final int RECT = 2;
        return op != RECT;
    }
    static boolean port_lock_white_rect(int op) {
        final int WHITE_RECT = 6;
        return op == WHITE_RECT;
    }
    static boolean port_lock_filled(int op) {
        final int FILL = 5;
        return op == FILL;
    }

    // PanelHost.java.mount
    static int port_panel_tint(int kind) {
        final int SEARCH = 2;
        final int SEARCH_TINT = -1728053248;
        return kind == SEARCH ? SEARCH_TINT : 1711276032;
    }

    // PanelHost.java.step
    static boolean port_panel_new_touch(int event) {
        final int DOWN = 0;
        final int SWITCH = 1;
        return event == DOWN || event == SWITCH;
    }
    static boolean port_panel_move(int event) {
        final int MOVE = 2;
        return event == MOVE;
    }
    static boolean port_panel_draw(int action) {
        final int DRAW = 4;
        final int CAPTURE = 3;
        final int SETTLE = 5;
        return action == DRAW || action == CAPTURE || action == SETTLE;
    }

    // PanelHost.java.updateBackdrop
    static boolean port_panel_covered(boolean sampled, int frameFlags) {
        final int COVER = 512;
        return sampled && (frameFlags & COVER) != 0;
    }
    static boolean port_panel_sample(boolean sampled, boolean covered) { return sampled && !covered; }

    // SettingsHub.java.divider
    static int port_settings_divider(boolean icon) { return icon ? 70 : 16; }

    // SettingsHub.java.image
    static float port_settings_image_radius(boolean large) { return (large ? 56 : 34) * 0.23F; }

    // SettingsHub.java.item
    static int port_settings_item_inset(boolean hero) { return hero ? 12 : 20; }
    static int port_settings_item_size(boolean hero) { return hero ? 18 : 16; }

    // Surface.java.backdropBounds
    static float port_sky_inset(float skyExtra, int height) { return skyExtra * height * 0.5F; }
    static float port_sky_start(float skyLeft, int width) { return skyLeft * width; }
    static float port_sky_top(float extra) { return -extra; }
    static float port_sky_end(float skyLeft, float skyExtra, int width) {
        return (1 + skyLeft + skyExtra) * width;
    }
    static float port_sky_bottom(int height, float extra) { return height + extra; }

    // Surface.java.drawDial
    static float port_dial_bold_weight(boolean icon) { return icon ? 0.013F : 0.018F; }
    static float port_dial_light_weight(boolean icon) { return icon ? 0.008F : 0.018F; }
    static int port_dial_number_step(boolean icon) { return icon ? 3 : 1; }
    static boolean port_dial_valid_number(int i) { return i <= 12; }
    static int port_dial_number_x(int i) { return 240 + (i - 1) * 2; }
    static int port_dial_number_y(int index) { return index + 1; }
    static float port_dial_text_size(boolean icon, float scale) { return (icon ? 0.139F : 0.22F) * scale; }

    // Surface.java.buildMonth
    static boolean port_is_weekday_index(int i) { return i < 7; }
    static int port_weekday_x(int i) { return 2 * i; }
    static int port_weekday_y(int i) { return 2 * i + 1; }
    static int port_weekday_color(int i, int weekend, int ink) { return i >= 5 ? weekend : ink; }
    static boolean port_is_month_day(int i, int monthDays) { return i <= monthDays; }
    static int port_date_label(int i) { return 2 + i; }
    static int port_date_position(int i) { return (i + 6) * 2; }
    static int port_date_y(int index) { return index + 1; }
    static boolean port_is_today(int role) { return role == 2; }
    static int port_date_ink(int role, int weekend, int ink) { return role == 1 ? weekend : ink; }

    // Surface.java.folderScene
    static boolean port_invalid_scene(int w, int h, int backdropWidth, int backdropHeight) {
        return w < 1 || h < 1 || backdropWidth < 1 || backdropHeight < 1;
    }
    static float port_scene_x_scale(int backdropWidth, int w) { return (float)backdropWidth / w; }
    static float port_scene_y_scale(int backdropHeight, int h) { return (float)backdropHeight / h; }
    static boolean port_scene_has_travel(float skyExtra) { return skyExtra > 0; }
    static boolean port_scene_command(int i, int commandCount) { return i < commandCount; }
    static boolean port_scene_culled(float x, float size, int w, float y, int h) {
        return x + size <= 0 || x >= w || y + size <= 0 || y >= h || size <= 0;
    }
    static boolean port_scene_item(int kind, int slot) { return kind == 1 && slot >= 0; }
    static boolean port_scene_widget(int kind) { return kind == 3 || kind == 4; }
    static int port_scene_widget_index(int kind) { return kind - 3; }
    static float port_scene_widget_height(float size, float height) { return Math.min(size, height); }

    // Textures.java.lines
    static boolean port_texture_row(int y, int px) { return y < px; }
    static int port_texture_line_color(int y) { return y % 6 == 0 ? 654311423 : 335544320; }
    static int port_texture_next(int y) { return y + 1; }

    // Weather.java.listCities
    static int port_weather_inputs(int n) {
        final int INPUTS = 166;
        return n * INPUTS;
    }
    static int port_weather_times(int n) {
        final int TIMES = 34;
        return n * TIMES;
    }
    static boolean port_weather_kind_valid(int kind) { return kind >= 0; }
    static int port_weather_kind_bit(int kind) { return 1 << kind; }

    // Weather.java.unpack
    static int port_weather_input_offset(int city) {
        final int INPUTS = 166;
        return city * INPUTS;
    }
    static int port_weather_time_offset(int city) {
        final int TIMES = 34;
        return city * TIMES;
    }

    // Weather.java.render
    static boolean port_valid_forecast_hour(int i) {
        final int HOURS = 24;
        return i < HOURS;
    }
    static int port_forecast_hour_row(int i) {
        final int STRIDE = 5;
        return (i + 1) * STRIDE;
    }
    static int port_forecast_hour(int i) {
        final int HOUR = 4;
        return HOUR + i;
    }
    static int port_forecast_condition(int k) { return k + 2; }
    static int port_forecast_rain(int i) {
        final int RAIN = 83;
        return RAIN + i;
    }
    static int port_forecast_temperature(int i) {
        final int TEMP = 38;
        return TEMP + 1 + i;
    }
    static boolean port_valid_forecast_day(int i) {
        final int DAYS = 10;
        return i < DAYS;
    }
    static int port_forecast_day_row(int i) {
        final int HOURS = 24;
        final int STRIDE = 5;
        return (1 + HOURS + i) * STRIDE;
    }
    static int port_forecast_day(int i) {
        final int DAY = 28;
        return DAY + i;
    }
    static int port_forecast_low(int i) {
        final int LOW = 63;
        return LOW + i;
    }
    static int port_forecast_high(int i) {
        final int HIGH = 73;
        return HIGH + i;
    }

    // Weather.java.onSizeChanged
    static int port_forecast_min_index(int day) { return 4 + 2 * day; }
    static int port_forecast_max_index(int day) { return 5 + 2 * day; }

    // Welcome.java.onBackPressed
    static boolean port_welcome_has_previous(int page) { return page > 0; }
    static int port_welcome_previous(int page) { return page - 1; }

    // Welcome.java.<init>
    static int port_welcome_next(int page) { return page + 1; }

    // Welcome.java.select
    static boolean port_welcome_second(int index) { return index == 1; }
    static boolean port_welcome_third(int index) { return index == 2; }
    static boolean port_welcome_last_page(int page) { return page == 3; }
    static boolean port_welcome_done(boolean last, boolean isHome) { return last && isHome; }
    static boolean port_welcome_primary_action(int page, boolean last, boolean isHome) {
        return page == 3 || (last && !isHome);
    }
    static boolean port_welcome_selected(int i, int page) { return i == page; }

    // WidgetEditor.java.action
    static int port_widget_action_start(boolean rail) { return rail ? -1 : 0; }
    static int port_widget_action_end(boolean rail) { return rail ? 0 : 1; }

    // WidgetSlots.java.onTextChanged
    static int port_widget_empty_visibility(boolean any) {
        final int GONE = 8;
        final int VISIBLE = 0;
        return any ? GONE : VISIBLE;
    }

    // WidgetSlots.java.apply
    static boolean port_widget_remaining(int left) { return left > 0; }
    static int port_widget_next(int i) { return i + 1; }
    static boolean port_widget_mask_present(int bits) { return bits != 0; }
    static int port_widget_mask_predecessor(int bits) { return bits - 1; }
    static int port_widget_index(int offset, int bit) { return offset + bit; }
    static int port_widget_bit(int bit) { return 1 << bit; }

    // WidgetSlots.java.editMode
    static boolean port_widget_same_mode(boolean editing, boolean enabled) { return editing == enabled; }
    static int port_widget_accessibility(boolean enabled) {
        final int IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS = 4;
        final int IMPORTANT_FOR_ACCESSIBILITY_AUTO = 0;
        return enabled ? IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS : IMPORTANT_FOR_ACCESSIBILITY_AUTO;
    }
    static int port_widget_focus(boolean enabled) {
        final int FOCUS_BLOCK_DESCENDANTS = 393216;
        final int FOCUS_AFTER_DESCENDANTS = 262144;
        return enabled ? FOCUS_BLOCK_DESCENDANTS : FOCUS_AFTER_DESCENDANTS;
    }

    // WidgetSlots.java.place
    static int port_widget_slot_bit(int index) { return 1 << index; }

    // WidgetSlots.java.finish
    static boolean port_widget_valid_slot(int i) { return i < 2; }
    static boolean port_widget_slot_hidden(int shown, int i) { return (shown & (1 << i)) == 0; }
    static boolean port_widget_size_dirty(int dirty) {
        final int SIZE = 1;
        return (dirty & SIZE) != 0;
    }

    // Workspace.java.javaGeometry
    static int port_legacy_min_columns(int columns) { return Math.max(4, columns); }
    static boolean port_legacy_custom_size(int requested, int scale) {
        return requested != 0 || scale != 100;
    }
    static int port_legacy_limit_side(int side, int max) { return Math.min(side, max); }

    // Workspace.java.javaFrame
    static boolean port_legacy_view_changed(boolean vertical, int state) {
        final int WAS_LIBRARY = 2;
        return vertical != ((state & WAS_LIBRARY) != 0);
    }
    static boolean port_legacy_labels(boolean vertical, int state) {
        final int LABELS = 8;
        return vertical || (state & LABELS) != 0;
    }
    static int port_legacy_first(int state, int old, int current, int size) {
        final int STAGE = 16;
        return (state & STAGE) != 0 ? old : current * size;
    }
    static int port_legacy_visible(boolean vertical, int count, int size, int first) {
        return vertical ? count : Math.min(size, Math.max(0, count - first));
    }
    static boolean port_legacy_has_next(boolean vertical, int current, int total) {
        return !vertical && current + 1 < total;
    }
    static int port_legacy_nav(boolean vertical, int total) { return vertical ? 2 : total == 1 ? 0 : 1; }
    static int port_legacy_app_mode(int state, boolean vertical) {
        final int HAS_APPS = 4;
        return (state & HAS_APPS) == 0 ? 0 : vertical ? 1 : 2;
    }
    static int port_legacy_redraw(boolean changed, int old, int first, int count) {
        return changed || old != first ? (count == 0 ? 2 : 1) : 0;
    }

    // Workspace.java.javaPlan
    static int port_legacy_columns(int w) {
        return w < 288 ? 3 : w < 460 ? 4 : w < 540 ? 5 : w < 640 ? 6 : w < 720 ? 7 : 8;
    }
    static int port_legacy_icon_dp(int h, int w) { return h < 360 || w < 288 ? 36 : 52; }
    static int port_legacy_scale(int density, int dp) {
        return (Math.max(64, Math.min(2048, density)) * dp + 128) >> 8;
    }
    static int port_legacy_icon_px(int heap, int px) {
        return Math.max(20, Math.min(heap < 24 ? 48 : 80, px));
    }
    static int port_legacy_cache_kb(int heap) {
        return heap < 16 ? 128 : heap < 32 ? 256 : heap < 64 ? 512 : 1024;
    }
    static int port_legacy_capacity(int kb, int px) {
        return kb >> (px <= 32 ? 2 : px <= 45 ? 3 : px <= 64 ? 4 : 5);
    }
    static int port_legacy_layout(int cols, int px, int count) {
        return cols | (px << 8) | (Math.min(96, count) << 16);
    }

    // Workspace.java.javaPixels
    static int port_legacy_icon_size(int sizes) { return (sizes >> 8) & 255; }
    static int port_legacy_icon_end(int edge) { return edge - edge / 10; }

    // Workspace.java.attach
    static int port_legacy_cache_limit(int sizes) { return sizes >> 16; }
    static int port_legacy_unpack_columns(int sizes) { return sizes & 255; }

    // MotionEffects.java.javaEffect
    static int port_legacy_motion(int flags, int a, int b) {
        final int LOW_RAM = 1;
        return (flags & LOW_RAM) == 0 && a >= 96 && b >= 2 ? 1 : 0;
    }
    static boolean port_legacy_power(int flags) {
        final int POWER_SERVICE = 4;
        final int LOW_MEMORY = 2;
        return (flags & POWER_SERVICE) != 0 && (flags & LOW_MEMORY) == 0;
    }
    static int port_legacy_center(int a, int edge) { return (a - edge) / 2; }
    static int port_legacy_inset(int padding, int b, int edge) { return Math.min(padding, b - edge); }

    // Additional Android expressions from 673bb78.

    // Shared buffer offsets
    static int port_offset_1(int index) { return index + 1; }
    static int port_offset_2(int index) { return index + 2; }
    static int port_offset_3(int index) { return index + 3; }
    static int port_offset_4(int index) { return index + 4; }
    static int port_offset_5(int index) { return index + 5; }
    static int port_offset_6(int index) { return index + 6; }
    static int port_offset_7(int index) { return index + 7; }
    static int port_offset_8(int index) { return index + 8; }
    static int port_offset_9(int index) { return index + 9; }
    static int port_offset_10(int index) { return index + 10; }
    static int port_offset_21(int index) { return index + 21; }
    static int port_offset_22(int index) { return index + 22; }

    // Artwork.java.application
    static int port_artwork_resource_density(int edge) { return edge > 144 ? 640 : 480; }

    // Artwork.java.drawSource
    static boolean port_artwork_invalid_intrinsic(int w, int h) { return w <= 0 || h <= 0; }
    static float port_artwork_source_scale(int edge, int w, int h) { return edge / (float)Math.max(w, h); }
    static int port_artwork_source_width(int w, float scale) { return Math.max(1, Math.round(w * scale)); }
    static int port_artwork_source_height(int h, float scale) { return Math.max(1, Math.round(h * scale)); }
    static int port_artwork_source_left(int edge, int w) { return (edge - w) / 2; }
    static int port_artwork_source_top(int edge, int h) { return (edge - h) / 2; }
    static int port_artwork_source_right(int l, int w) { return l + w; }
    static int port_artwork_source_bottom(int t, int h) { return t + h; }

    // Artwork.java.render
    static float port_artwork_layer_inset(int edge) { return edge * 0.25F; }
    static float port_artwork_layer_left(float inset) { return -inset; }
    static float port_artwork_layer_top(float inset) { return -inset; }
    static float port_artwork_layer_right(int edge, float inset) { return edge + inset; }
    static float port_artwork_layer_bottom(int edge, float inset) { return edge + inset; }

    // Artwork.java.outline
    static float port_artwork_corner_radius(float e) { return e * 0.299F; }
    static float port_artwork_corner_control(float e) { return e * 0.092F; }
    static float port_artwork_top_end(float e, float r) { return e - r; }
    static float port_artwork_top_control(float e, float k) { return e - k; }
    static float port_artwork_right_end(float e, float r) { return e - r; }
    static float port_artwork_right_control(float e, float k) { return e - k; }
    static float port_artwork_bottom_control(float e, float k) { return e - k; }
    static float port_artwork_bottom_start(float e, float r) { return e - r; }
    static float port_artwork_left_control(float e, float k) { return e - k; }
    static float port_artwork_left_start(float e, float r) { return e - r; }

    // Calculator.java.<init>
    static int port_calculator_style_start(int i) { return i * 4; }

    // Calculator.java.onMeasure
    static int port_calculator_measure_offset(int i) { return i * 4; }

    // Calculator.java.onLayout
    static int port_calculator_layout_offset(int i) { return 4 * i; }

    // Catalog.java.<init>
    static boolean port_catalog_invalid_plan(int plan) { return plan < 0; }

    // Catalog.java.size
    static int port_catalog_sheet_groups(int plan) {
        final int GROUPS = 0;
        return plan + GROUPS;
    }

    // Catalog.java.row
    static int port_catalog_sheet_row(int plan, int i) {
        final int HEADER = 5;
        final int STRIDE = 3;
        return plan + HEADER + STRIDE * i;
    }

    // Catalog.java.items
    static int port_catalog_sheet_length(int at) {
        final int LENGTH = 2;
        return at + LENGTH;
    }
    static int port_catalog_sheet_offset(int at) {
        final int OFFSET = 1;
        return at + OFFSET;
    }
    static boolean port_catalog_more_members(int k, int length) { return k < length; }
    static int port_catalog_member_index(int offset, int k) { return offset + k; }

    // Catalog.java.positions
    static int port_catalog_sheet_headings(int plan) {
        final int HEADINGS = 1;
        return plan + HEADINGS;
    }
    static int port_catalog_sheet_headings_end(int plan) {
        final int HEADINGS_END = 2;
        return plan + HEADINGS_END;
    }

    // Catalog.java.offered
    static int port_catalog_sheet_offer_count(int plan) {
        final int OFFER_COUNT = 4;
        return plan + OFFER_COUNT;
    }

    // Catalog.java.offer
    static int port_catalog_sheet_offers(int plan) {
        final int OFFERS = 3;
        return plan + OFFERS;
    }

    // Coating.java.<init>
    static int port_coating_texture_count(boolean textures) {
        final int IMAGE = 14;
        return textures ? IMAGE : 0;
    }

    // Coating.java.pack
    static boolean port_coating_is_preset(int i, int n) { return i < n; }
    static int port_coating_saved_index(int i, int n) { return i - n; }
    static int port_coating_gallery_offset(int i, int prefix) { return i * prefix; }

    // Coating.java.<init>
    static int port_coating_page_words(int count) {
        final int CHIP = 31;
        return CHIP * count;
    }
    static int port_coating_page_floats(int count) {
        final int FLOATS = 8;
        return FLOATS * count;
    }

    // Coating.java.wash
    static int port_coating_wash_index(int i) {
        final int CHIP = 31;
        final int WORDS = 30;
        return CHIP * i + WORDS;
    }

    // Coating.java.<init>
    static int port_coating_plan_offset(int i) {
        final int CHIP = 31;
        return CHIP * i;
    }
    static int port_coating_dim_offset(int i) {
        final int FLOATS = 8;
        return FLOATS * i;
    }

    // Coating.java.prepare
    static boolean port_coating_has_gradient(int count) { return count != 0; }
    static boolean port_coating_clay_stops(int mode) {
        final int CLAY = 12;
        return mode == CLAY;
    }

    // ColorPicker.java.<init>
    static int port_picker_channel_max(int i) { return i == 0 ? 360 : 100; }

    // ColorPicker.java.setColor
    static boolean port_picker_more_channels(int i) { return i < 3; }
    static boolean port_picker_is_hue(int i) { return i == 0; }

    // ControlBackground.java.paint
    static float port_background_width(int w) { return (float)w; }
    static float port_background_height(int ht) { return (float)ht; }
    static float port_background_right(int w, float x) { return w - x; }
    static float port_background_bottom(int ht, float y) { return ht - y; }

    // ControlBackground.java.show
    static int port_background_icon_x(int i) { return 13 + (i % 4) * 22; }
    static int port_background_icon_y(int i) { return 128 + (i / 4) * 22; }

    // ControlBackground.java.onDraw
    static int port_background_center_x(int i) { return 17 + (i % 4) * 22; }
    static int port_background_center_y(int i) { return 132 + (i / 4) * 22; }

    // ControlBackground.java.show
    static int port_background_preview_height(int width) { return width * 2; }

    // ControlEdgeWindow.java.onTouchEvent
    static boolean port_overlay_drag_decided(int decision) { return decision != 0; }
    static boolean port_overlay_drag_open(int decision) { return decision > 0; }

    // ControlEditor.java.onMeasure
    static int port_control_board_short_side(int width, int available) { return Math.min(width, available); }
    static boolean port_control_board_has_slot(int i) {
        final int LIMIT = 12;
        return i < LIMIT;
    }
    static int port_control_board_left_word(int i) {
        final int POSITIONS = 11;
        return POSITIONS + 2 * i;
    }
    static int port_control_board_top_word(int i) {
        final int POSITIONS = 11;
        return POSITIONS + 2 * i + 1;
    }

    // ControlEditorPreview.java.onDraw
    static boolean port_control_preview_meter(int op) {
        final int METER = 1;
        return op == METER;
    }

    // ControlEditorPreview.java.onDraw
    static boolean port_control_preview_title(int op) {
        final int TITLE = 3;
        return op == TITLE;
    }

    // ControlGlyphs.java.selectLevel
    static int port_control_glyph_level_stride(int n) { return 3 * n; }
    static boolean port_control_glyph_below_zero(int n) { return n < 0; }
    static boolean port_control_glyph_above_full(int n) { return n > 100; }
    static boolean port_control_glyph_valid_level(int n) { return n >= 0 && n <= 100; }

    // ControlGlyphs.java.draw
    static boolean port_control_glyph_use_center(int op) { return op == 8; }

    // ControlPanel.java.populate
    static int port_control_layout_bytes(int slotWords) {
        final int PART_WORDS = 84;
        final int DETAIL_WORDS = 245;
        return (slotWords + PART_WORDS + DETAIL_WORDS) * 4;
    }
    static int port_control_layout_slot_count(int i) {
        final int FIRST = 9;
        return FIRST + i;
    }

    // ControlPanel.java.slot
    static int port_control_slot_offset(int slot) { return 1 + slot * 4; }

    // ControlPanel.java.network
    static int port_control_radio_offset(int j) {
        final int RADIO = 42;
        final int RADIO_WORDS = 7;
        return RADIO + j * RADIO_WORDS;
    }

    // ControlPanel.java.connections
    static boolean port_control_radio_has_row(int i) { return i < 6; }

    // ControlPosition.java.onDraw
    static float port_control_diagram_outer_rx(float d) { return 9 * d; }
    static float port_control_diagram_outer_ry(float d) { return 9 * d; }
    static float port_control_diagram_left(float d) { return 2 * d; }
    static float port_control_diagram_top(float d) { return 2 * d; }
    static float port_control_diagram_right(float d) { return 2 * d; }
    static float port_control_diagram_bottom(float d) { return 2 * d; }
    static float port_control_diagram_inner_rx(float d) { return 7 * d; }
    static float port_control_diagram_inner_ry(float d) { return 7 * d; }
    static int port_control_diagram_grip_x(int side) { return side == 3 ? 3 : side == 4 ? 33 : 21; }
    static int port_control_diagram_grip_y(int side) { return side == 1 ? 3 : side == 2 ? 65 : 15; }
    static float port_control_diagram_grip_left(float x, float d) { return x * d; }
    static float port_control_diagram_grip_top(float y, float d) { return y * d; }
    static float port_control_diagram_grip_right(float x, int side, float d) {
        return (x + (side <= 2 ? 16 : 4)) * d;
    }
    static float port_control_diagram_grip_bottom(float y, int side, float d) {
        return (y + (side <= 2 ? 4 : 24)) * d;
    }
    static float port_control_diagram_grip_rx(float d) { return 2 * d; }
    static float port_control_diagram_grip_ry(float d) { return 2 * d; }

    // ControlSettings.java.<init>
    static int port_control_style_accent(boolean dark) { return dark ? -16087809 : -16745729; }

    // ControlSettings.java.tap
    static int port_control_style_ripple(boolean dark) { return dark ? 872415231 : 855638016; }

    // ControlSettings.java.screen
    static int port_control_style_stroke(boolean dark) { return dark ? 1157627903 : -1073741825; }

    // ControlSettings.java.main
    static int port_control_style_hint(boolean dark) { return dark ? -4276539 : -10921631; }

    // ControlSettings.java.access
    static int port_control_style_note(boolean dark) { return dark ? -4276539 : -10921631; }

    // ControlSettings.java.onDraw
    static int port_control_style_arrow(boolean back, int ink) {
        final int MUTED = -7631989;
        return back ? ink : MUTED;
    }

    // Customize.java.transact
    static boolean port_custom_changes_draft(int op) {
        final int PLAN = 14;
        return op != PLAN;
    }

    // Customize.java.populate
    static boolean port_custom_widget_page(int page) {
        final int WIDGETS = 3;
        return page == WIDGETS;
    }
    static boolean port_custom_has_controls(int page) {
        final int MATERIALS = 1;
        final int COLORS = 2;
        final int WIDGETS = 3;
        final int ICONS = 4;
        return page == MATERIALS || page == COLORS || page == WIDGETS || page == ICONS;
    }

    // Customize.java.grid
    static boolean port_custom_more_cells(int i, int size) { return i < size; }

    // Customize.java.surfaces
    static boolean port_custom_is_bare(int mode) {
        final int BARE = 11;
        return mode == BARE;
    }
    static boolean port_custom_is_glass(int mode) {
        final int GLASS = 1;
        return mode == GLASS;
    }
    static boolean port_custom_is_clay(int mode) {
        final int CLAY = 12;
        return mode == CLAY;
    }

    // Customize.java.textures
    static boolean port_custom_image_pattern(int current) {
        final int IMAGE = 14;
        return current == IMAGE;
    }

    // Customize.java.widgets
    static int port_custom_widget_target(int slot) {
        final int LEFT = 7;
        return LEFT + slot;
    }
    static boolean port_custom_clock_slot(int slot) { return slot == 0; }

    // EditMotion.java.drawGlyph
    static boolean port_widget_glyph_fill(float stroke) { return stroke == 0; }
    static boolean port_widget_glyph_has_width(float stroke) { return stroke != 0; }
    static boolean port_widget_glyph_more(int i, int end) { return i < end; }

    // FolderPages.java.showGap
    static int port_folder_measured_page(int i) { return 1 << i; }
    static boolean port_folder_gap_has_cell(int at, int words) { return at < words; }
    static boolean port_folder_gap_keep(int delay) { return delay == -2; }
    static boolean port_folder_gap_animated(int delay) { return delay >= 0; }

    // FolderPages.java.transition
    static int port_folder_window_state(int effects) {
        final int CLOSING = 1;
        final int COLLAPSED = 2;
        return effects & (CLOSING | COLLAPSED);
    }
    static boolean port_folder_rename_pending(int effects) {
        final int RENAME = 4;
        return (effects & RENAME) != 0;
    }
    static boolean port_folder_restore_strip(int effects) {
        final int RESET_STRIP = 1024;
        return (effects & RESET_STRIP) != 0;
    }
    static boolean port_folder_drag_leaving(int event) {
        final int LEAVE = 2;
        return event == LEAVE;
    }
    static boolean port_folder_hide_panel(int effects) {
        final int HIDE = 512;
        return (effects & HIDE) != 0;
    }
    static boolean port_folder_opening(int effects) {
        final int OPEN = 8;
        return (effects & OPEN) != 0;
    }
    static boolean port_folder_instant(int effects) {
        final int ANIMATE = 32;
        return (effects & ANIMATE) == 0;
    }
    static boolean port_folder_apply_alpha(int effects) {
        final int OPEN = 8;
        final int CLOSE = 16;
        return (effects & (OPEN | CLOSE)) != 0;
    }
    static int port_folder_panel_alpha(boolean open) { return open ? 1 : 0; }
    static int port_folder_name_alpha(boolean open) { return open ? 1 : 0; }
    static int port_folder_backdrop_alpha(boolean open) { return open ? 255 : 0; }
    static boolean port_folder_dismiss_now(int effects) {
        final int DISMISS = 256;
        return (effects & DISMISS) != 0;
    }
    static boolean port_folder_snap_now(int effects) {
        final int SNAP = 128;
        return (effects & SNAP) != 0;
    }
    static boolean port_folder_reset_pose(int effects) {
        final int RESET = 64;
        return (effects & RESET) != 0;
    }

    // FolderPages.java.animateFolder
    static boolean port_folder_has_motion(int at, int words) { return at < words; }
    static boolean port_folder_fade_only(int collapsed) {
        final int FADE = -1;
        return collapsed == FADE;
    }

    // FolderPages.java.handleDrag
    static int port_folder_drag_event(boolean drop) {
        final int DROP = 4;
        final int MOVE = 1;
        return drop ? DROP : MOVE;
    }
    static boolean port_folder_drag_accept(boolean drop, int actions) {
        final int ACCEPT = 32;
        return !drop || (actions & ACCEPT) != 0;
    }

    // FolderPages.java.advance
    static boolean port_folder_drag_idle(int actions) { return actions == 0; }
    static boolean port_folder_drag_reset_timer(int actions) {
        final int RESET_TIMER = 1;
        return (actions & RESET_TIMER) != 0;
    }
    static boolean port_folder_drag_scroll(int actions) {
        final int SCROLL = 2;
        return (actions & SCROLL) != 0;
    }
    static boolean port_folder_drag_hint(int actions) {
        final int HINT = 4;
        return (actions & HINT) != 0;
    }
    static boolean port_folder_drag_preview(int actions) {
        final int PREVIEW = 8;
        return (actions & PREVIEW) != 0;
    }
    static boolean port_folder_drag_collapse(int actions) {
        final int COLLAPSE = 16;
        return (actions & COLLAPSE) != 0;
    }
    static boolean port_folder_drag_alarm(int delay) { return delay > 0; }
    static boolean port_folder_drag_commit(int actions) {
        final int COMMIT = 64;
        return (actions & COMMIT) != 0;
    }

    // FolderPages.java.fill
    static boolean port_folder_empty_slot(int index, int limit) { return index >= limit; }

    // FolderPages.java.updatePages
    static boolean port_folder_has_page_edits(int words) { return words > 10; }
    static boolean port_folder_has_insertion(int i, int words) { return i < words; }

    // Gallery.java.requestAccess
    static boolean port_gallery_selected_access(int SDK_INT) { return SDK_INT >= 34; }

    // Gallery.java.<init>
    static int port_gallery_name_fields(int rows) { return rows * 2; }

    // Gallery.java.query
    static int port_gallery_filename_end(int at) { return 2 * at; }
    static int port_gallery_folder_end(int at) { return 2 * at + 1; }

    // Gallery.java.browse
    static boolean port_gallery_forward_request(int page) {
        final int BACK = 4;
        return page != BACK;
    }
    static boolean port_gallery_finish_page(int page) { return page < 0; }
    static boolean port_gallery_reset_scroll(int page, int mode) { return page != mode; }
    static boolean port_gallery_clear_query(int mode) {
        final int RESULTS = 3;
        return mode != RESULTS;
    }
    static boolean port_gallery_collections_tab(int mode) {
        final int COLLECTIONS = 1;
        final int ALBUM = 2;
        return mode == COLLECTIONS || mode == ALBUM;
    }
    static boolean port_gallery_library_tab(boolean collections) { return !collections; }
    static boolean port_gallery_single_album(int count) { return count == 1; }
    static boolean port_gallery_has_albums(int count) { return count > 0; }
    static int port_gallery_album_selection(int first, int count) { return Math.min(first, count - 1); }

    // Gallery.java.decode
    static int port_gallery_request_edge(boolean small) {
        final int TILE = 86;
        final int PREVIEW = 87;
        return small ? TILE : PREVIEW;
    }

    // Gallery.java.open
    static boolean port_gallery_before_first(int position) { return position < 0; }
    static boolean port_gallery_past_last(int position, int photoCount) { return position >= photoCount; }

    // Gallery.java.<init>
    static int port_gallery_previous_photo(int index) { return index - 1; }
    static boolean port_gallery_show_strip(int photoCount) { return photoCount > 1; }

    // Gallery.java.toggleControls
    static int port_gallery_control_visibility(boolean hide) {
        final int INVISIBLE = 4;
        final int VISIBLE = 0;
        return hide ? INVISIBLE : VISIBLE;
    }
    static boolean port_gallery_insets_controller(int SDK_INT) { return SDK_INT >= 30; }
    static int port_gallery_system_flags(boolean hide) {
        final int SYSTEM_UI_FLAG_FULLSCREEN = 4;
        final int SYSTEM_UI_FLAG_HIDE_NAVIGATION = 2;
        final int SYSTEM_UI_FLAG_IMMERSIVE_STICKY = 4096;
        final int SYSTEM_UI_FLAG_VISIBLE = 0;
        return hide ? SYSTEM_UI_FLAG_FULLSCREEN | SYSTEM_UI_FLAG_HIDE_NAVIGATION | SYSTEM_UI_FLAG_IMMERSIVE_STICKY : SYSTEM_UI_FLAG_VISIBLE;
    }

    // Gallery.java.display
    static int port_gallery_strip_bit(int j) { return 1 << j; }
    static int port_gallery_strip_position(int j) { return 6 + j; }

    // Gallery.java.onTouchEvent
    static boolean port_gallery_swipe_moved(int step) { return step != 0; }
    static int port_gallery_swipe_target(int index, int step) { return index + step; }

    // Gallery.java.event
    static boolean port_gallery_transform_changed(int action) {
        final int PAN = 4;
        final int SCALE = 5;
        final int TOGGLE = 6;
        return action == PAN || action == SCALE || action == TOGGLE;
    }

    // GlassPane.java.folder
    static float port_pane_cell_radius(int size) { return 0.25F * size; }
    static int port_pane_cell_right(int x, int size) { return x + size; }
    static int port_pane_cell_bottom(int y, int size) { return y + size; }

    // GlassPane.java.<init>
    static boolean port_pane_shallow(float depth) { return depth <= 0.1F; }
    static boolean port_pane_deep(float depth) { return depth >= 0.3F; }

    // GlassPane.java.onViewAttachedToWindow
    static boolean port_pane_observe_scroll(int panelScrim, boolean blurContainer) {
        return panelScrim == 0 && !blurContainer;
    }

    // GlassPane.java.onScrollChanged
    static boolean port_pane_panel(int panelScrim) { return panelScrim != 0; }

    // GlassPane.java.run
    static int port_pane_folder_bit(boolean blurContainer) {
        final int FOLDER = 2;
        return blurContainer ? FOLDER : 0;
    }
    static int port_pane_navigation_bit(boolean navigation) {
        final int NAV = 8;
        return navigation ? NAV : 0;
    }
    static boolean port_pane_frost(float depth) { return depth == 0; }
    static boolean port_pane_has_scrim(int panelScrim) { return panelScrim != 0; }

    // Home.java.dp
    static int port_scan_dp(float v, float density) { return Math.round(v * density); }

    // Home.java.scan
    static float port_scan_pixels(int budget) { return budget / 4.0F; }
    static int port_scan_fast_edge(int edge) { return Math.min(64, edge); }
    static int port_scan_tiny_edge(int edge) { return Math.min(80, edge); }

    // HomeSearch.java.<init>
    static int port_find_field_tint(boolean glass) { return glass ? -1711276033 : -7631989; }
    static float port_find_lens_alpha(boolean glass) { return glass ? 0.7F : 1.0F; }
    static int port_find_hit_ripple(boolean glass) { return glass ? 872415231 : 436207616; }

    // HomeSearch.java.results
    static boolean port_find_toggle_rows(boolean expanded) { return !expanded; }
    static int port_find_count_index(boolean expanded) { return expanded ? 1 : 0; }
    static boolean port_find_more_rows(int i, int count) { return i < count; }
    static boolean port_find_first_result(int i) { return i == 0; }
    static boolean port_find_row_divider(int i, int count) { return i < count - 1; }

    // HomeSearch.java.append
    static int port_find_arrival_bit(int position) { return 1 << position; }

    // IconCache.java.append
    static int port_icon_pair_offset(int offset) { return 2 * offset; }
    static int port_icon_pair_length(int count) { return 2 * count; }

    // IconCache.java.flush
    static int port_icon_reuse_bits(int plan) {
        final int BATCH = 12;
        return plan >>> BATCH;
    }
    static boolean port_icon_more_reuse(int bits) { return bits != 0; }
    static int port_icon_next_reuse(int bits) { return bits - 1; }
    static int port_icon_clear_reused(int i) { return ~(1 << i); }
    static boolean port_icon_no_hits(int hits) { return hits == 0; }
    static boolean port_icon_more_hits(int bits) { return bits != 0; }
    static int port_icon_next_hit(int bits) { return bits - 1; }
    static boolean port_icon_short_read(int used, int capacity) { return used < capacity; }
    static boolean port_icon_more_entries(int i, int count) { return i < count; }
    static boolean port_icon_eligible(int eligible, int i) { return (eligible & (1 << i)) != 0; }

    // IconCache.java.remember
    static int port_icon_pending_tile(int offset, int row) { return offset + row; }

    // LaunchZoom.java.<init>
    static int port_launch_frame_offset(float t, int duration) {
        final int HEADER = 5;
        final int STRIDE = 11;
        return HEADER + Math.round(t * duration) * STRIDE;
    }
    static boolean port_launch_frame_changed(int pos, int next) { return pos != next; }

    // LaunchZoom.java.onDraw
    static boolean port_launch_after_first(int i) {
        final int HEADER = 5;
        return i != HEADER;
    }

    // LibraryGlass.java.fill
    static int port_shelf_card_fill(boolean night) { return night ? -1422707917 : 1845164794; }

    // LibraryGlass.java.prepareCoverage
    static int port_shelf_icon_slot_start(int i) { return 4 * i; }

    // LibraryGlass.java.canSkip
    static boolean port_shelf_exposure_failed(int exposedIndices) { return exposedIndices < 0; }

    // LibraryGlass.java.onLayout
    static int port_shelf_origin_x(int i) { return 2 * i; }
    static int port_shelf_origin_y(int i) { return 2 * i + 1; }

    // LibraryGlass.java.onDraw
    static boolean port_shelf_has_indices(int indices) { return indices > 0; }
    static boolean port_shelf_compact_faces(boolean skip, int exposedIndices, int indices) {
        return skip && exposedIndices >= 0 && exposedIndices < indices;
    }
    static int port_shelf_draw_indices(boolean compact, int exposedIndices, int indices) {
        return compact ? exposedIndices : indices;
    }

    // LibraryShelf.java.<init>
    static int port_shelf_group_offset(int i) {
        final int GROUP_WORDS = 8;
        return GROUP_WORDS * i;
    }
    static boolean port_shelf_more_groups(int i, int count) { return i < count; }
    static int port_shelf_row_start_slot(int at) {
        final int ROW_START = 0;
        return at + ROW_START;
    }

    // LibraryShelf.java.onLayout
    static int port_shelf_cell_width(int r, int l) { return r - l; }
    static int port_shelf_cell_height(int b, int t) { return b - t; }
    static int port_shelf_rect_start(int offset) {
        final int RECTS = 6;
        return offset + RECTS;
    }
    static boolean port_shelf_more_tiles(int i, int n) { return i < n; }
    static boolean port_shelf_has_dirty_cell(int dirtyCell) { return dirtyCell >= 0; }

    // LibraryShelf.java.group
    static int port_shelf_group_cells_slot(int at) {
        final int CELLS = 3;
        return at + CELLS;
    }
    static boolean port_shelf_more_cells(int i, int cells) { return i < cells; }
    static int port_shelf_cell_offset_slot(int at, int i) {
        final int OFFSETS = 4;
        return at + OFFSETS + i;
    }
    static int port_shelf_direct_slot(int at) {
        final int DIRECT = 1;
        return at + DIRECT;
    }
    static int port_shelf_minis_slot(int at) {
        final int MINIS = 2;
        return at + MINIS;
    }
    static int port_shelf_mini_x_slot(int q) {
        final int MINI_X = 4;
        return q + MINI_X;
    }
    static int port_shelf_mini_y_slot(int q) {
        final int MINI_Y = 5;
        return q + MINI_Y;
    }
    static int port_shelf_mini_item_slot(int q) {
        final int MINI_ITEM = 6;
        return q + MINI_ITEM;
    }
    static int port_shelf_quadrant_start(int i) {
        final int QUADRANTS = 37;
        final int QUAD_WORDS = 7;
        return QUADRANTS + i * QUAD_WORDS;
    }
    static int port_shelf_corner_slot(int q) {
        final int GLYPH_CORNER = 0;
        return q + GLYPH_CORNER;
    }
    static int port_shelf_pad_start_slot(int q) {
        final int PAD_START = 1;
        return q + PAD_START;
    }
    static int port_shelf_pad_top_slot(int q) {
        final int PAD_TOP = 2;
        return q + PAD_TOP;
    }
    static int port_shelf_pad_bottom_slot(int q) {
        final int PAD_BOTTOM = 3;
        return q + PAD_BOTTOM;
    }

    // LibraryShelf.java.getView
    static int port_shelf_category_first(int i) {
        final int CATEGORY_ROWS = 5;
        return CATEGORY_ROWS + i;
    }
    static int port_shelf_category_end(int i) {
        final int CATEGORY_ROWS = 5;
        return CATEGORY_ROWS + i + 1;
    }

    // LibraryShelf.java.sliding
    static boolean port_shelf_cache_home(int layers) { return (layers & 65536) != 0; }
    static boolean port_shelf_no_slide_layers(int layers) { return layers == 0; }

    // LibraryShelf.java.attach
    static int port_shelf_scroll_padding(boolean legacy, int end) { return legacy ? 0 : end; }
    static int port_shelf_cancel_cap(int span) { return span / 2; }
    static int port_shelf_search_color(boolean night) { return night ? -2143075517 : 1728053247; }

    // LibraryShelf.java.onTextChanged
    static int port_shelf_clear_visibility(boolean query) {
        final int VISIBLE = 0;
        final int GONE = 8;
        return query ? VISIBLE : GONE;
    }
    static int port_shelf_field_padding_slot(boolean query) {
        final int FIELD_CLEAR = 29;
        final int INSET = 22;
        return query ? FIELD_CLEAR : INSET;
    }
    static int port_shelf_index_visibility(boolean query) {
        final int GONE = 8;
        final int VISIBLE = 0;
        return query ? GONE : VISIBLE;
    }

    // LibraryShelf.java.setList
    static int port_shelf_grid_accessibility(boolean list) {
        final int IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS = 4;
        final int IMPORTANT_FOR_ACCESSIBILITY_AUTO = 0;
        return list ? IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS : IMPORTANT_FOR_ACCESSIBILITY_AUTO;
    }
    static int port_shelf_results_accessibility(boolean list) {
        final int IMPORTANT_FOR_ACCESSIBILITY_AUTO = 0;
        final int IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS = 4;
        return list ? IMPORTANT_FOR_ACCESSIBILITY_AUTO : IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS;
    }

    // LibraryShelf.java.<init>
    static int port_shelf_label_width_slot(int i) { return 2 + i; }

    // LibraryShelf.java.onDraw
    static int port_shelf_label_baseline_slot(int i) { return 2 + i; }

    // LockIndicator.java.update
    static int port_lock_rest_track(boolean on) { return on ? 3 : 0; }

    // LockIndicator.java.onDraw
    static int port_lock_rest_selection(boolean on) { return on ? 3 : 0; }

    // LockPanel.java.<init>
    static int port_lock_corner_top(int i) {
        final int CORNERS = 143;
        return CORNERS + 2 * i;
    }
    static int port_lock_corner_bottom(int i) {
        final int CORNERS = 143;
        return CORNERS + 2 * i + 1;
    }

    // LockPanel.java.dp
    static boolean port_lock_cached_dp(int value) {
        final int DP_COUNT = 119;
        return value >= 0 && value < DP_COUNT;
    }

    // LockPanel.java.summary
    static boolean port_lock_summary_empty(int n) { return n == 0; }
    static boolean port_lock_status_empty(int n) { return n == 0; }
    static boolean port_lock_status_single(int n) { return n == 1; }

    // LockPanel.java.filters
    static boolean port_lock_filter_selected(boolean locked, boolean on) { return locked == on; }
    static int port_lock_filter_fill(boolean locked, boolean on, int line) {
        return locked == on ? line : 0;
    }

    // LockPanel.java.empty
    static boolean port_lock_empty_unlocked(boolean locked) { return !locked; }

    // LockPanel.java.updateAction
    static boolean port_lock_action_lock(boolean locked) { return !locked; }
    static boolean port_lock_action_empty(int n) { return n == 0; }
    static boolean port_lock_action_single(int n) { return n == 1; }
    static boolean port_lock_action_enabled(int n) { return n != 0; }
    static float port_lock_action_alpha(int n) { return n == 0 ? 0.4F : 1; }

    // LockPanel.java.confirm
    static boolean port_lock_confirm_empty(int n) { return n == 0; }
    static boolean port_lock_confirm_quoted(int n) { return n == 1; }
    static boolean port_lock_confirm_number(boolean all, int n) { return all || n > 3; }
    static boolean port_lock_confirm_singular(int n) { return n == 1; }
    static boolean port_lock_confirm_name(int n) { return n == 1; }
    static int port_lock_confirm_last(int n) { return n - 1; }
    static boolean port_lock_confirm_keep(boolean all) { return !all; }

    // LockPanel.java.showFeedback
    static boolean port_lock_feedback_single(int n) { return n == 1; }

    // LockPanel.java.onDraw
    static boolean port_lock_glyph_more(int i, int end) { return i < end; }

    // Look.java.color
    static int port_look_color_index(int key) {
        final int INK = 11;
        return key - INK;
    }

    // Look.java.start
    static int port_look_record_start(int area) {
        final int OFFSET = 41;
        final int STRIDE = 15;
        return OFFSET + area * STRIDE;
    }

    // Look.java.linked
    static boolean port_look_can_link(int area) {
        final int ALL = 0;
        return area != ALL;
    }

    // Look.java.samples
    static boolean port_look_more_variants(int i, int count) { return i < count; }

    // Look.java.canUndo
    static boolean port_look_can_undo(int cursor) { return (cursor & 255) != 0; }

    // Look.java.canRedo
    static boolean port_look_can_redo(int cursor) { return (cursor & 65280) != 0; }

    // Look.java.restore
    static int port_look_history_direction(boolean redo) { return redo ? 1 : -1; }

    // LookPreview.java.onDraw
    static float port_look_preview_sky_top(int b, int w, int sh, int sw) {
        return b - Math.max(b, (float)w * sh / sw);
    }
    static float port_look_preview_right(int w, float m) { return w - m; }
    static float port_look_preview_bottom(int b, float m) { return b - m; }
    static float port_look_preview_inner_width(int w, float m) { return w - 2 * m; }
    static float port_look_preview_inner_height(int b, float m) { return b - 2 * m; }

    // MiniTask.java.acquire
    static boolean port_mini_park_owner(int plan) {
        final int PARK = 2;
        return (plan & PARK) != 0;
    }
    static boolean port_mini_release_task(int plan) {
        final int RELEASE = 4;
        return (plan & RELEASE) != 0;
    }
    static boolean port_mini_attach_task(int plan) {
        final int ATTACH = 8;
        return (plan & ATTACH) != 0;
    }
    static boolean port_mini_restore_dialog(int plan) {
        final int RESTORE = 16;
        return (plan & RESTORE) != 0;
    }
    static boolean port_mini_reopen_task(int plan) {
        final int OPEN = 32;
        final int SETUP = 128;
        return (plan & (OPEN | SETUP)) != 0;
    }

    // MiniTask.java.onResume
    static boolean port_mini_wait_home(int plan) {
        final int WAIT = 0;
        return plan == WAIT;
    }
    static boolean port_mini_close_task(int plan) {
        final int CLOSE = 64;
        return (plan & CLOSE) != 0;
    }
    static boolean port_mini_resume_panel(int plan) {
        final int OPEN = 32;
        final int SETUP = 128;
        return (plan & (OPEN | SETUP)) != 0;
    }
    static boolean port_mini_setup_controls(int plan) {
        final int SETUP = 128;
        return (plan & SETUP) != 0;
    }

    // PanelHost.java.updateBackdrop
    static int port_panel_backdrop_offset(boolean sampled) {
        final int SAMPLED = 10;
        final int SCRIM = 8;
        return sampled ? SAMPLED : SCRIM;
    }

    // PanelHost.java.dispatchTouchEvent
    static boolean port_panel_shortcut_move(int result) {
        final int SHORTCUT_UP = 7;
        final int SHORTCUT_DOWN = 8;
        return result == SHORTCUT_UP || result == SHORTCUT_DOWN;
    }
    static boolean port_panel_shortcut_up(int result) {
        final int SHORTCUT_UP = 7;
        return result == SHORTCUT_UP;
    }
    static boolean port_panel_move_settle(int result) {
        final int SETTLE = 5;
        return result == SETTLE;
    }
    static boolean port_panel_move_control(int result) {
        final int CONTROL = 6;
        return result == CONTROL;
    }
    static boolean port_panel_move_capture(int result) {
        final int CAPTURE = 3;
        return result == CAPTURE;
    }
    static boolean port_panel_move_display(int result) {
        final int CAPTURE = 3;
        final int DRAW = 4;
        return result == CAPTURE || result == DRAW;
    }
    static boolean port_panel_move_block(int result) {
        final int BLOCK = 1;
        return result == BLOCK;
    }

    // SettingsHub.java.navigation
    static boolean port_settings_main_selected(boolean functionsSelected) { return !functionsSelected; }

    // SettingsHub.java.picker
    static boolean port_settings_more_choices(int i) { return i < 2; }
    static boolean port_settings_left_choice(int i) { return i == 0; }
    static int port_settings_choice_base(int i) {
        final int CARD_WORDS = 5;
        return i * CARD_WORDS;
    }
    static boolean port_settings_right_choice(boolean left) { return !left; }

    // SettingsHub.java.schedule
    static int port_settings_schedule_hour(int minutes) { return minutes / 60; }
    static int port_settings_schedule_minute(int minutes) { return minutes % 60; }

    // SettingsHub.java.appearance
    static boolean port_settings_light_selected(boolean dark) { return !dark; }

    // SettingsPreview.java.column
    static int port_settings_column_index(int index) {
        final int COLUMNS = 5;
        return COLUMNS + index;
    }

    // SettingsPreview.java.rowValue
    static int port_settings_row_index(int row) {
        final int ROWS = 9;
        return ROWS + row;
    }

    // SettingsPreview.java.populate
    static boolean port_settings_natural_grid(int rows, int offset) { return rows == 0 && offset == 0; }

    // SettingsPreview.java.measureCard
    static boolean port_settings_natural_card(int height) { return height < 0; }

    // SettingsPreview.java.<init>
    static int port_settings_preview_surface(boolean dark) { return dark ? -12369085 : -1513240; }
    static int port_settings_preview_ink(boolean dark) { return dark ? -14671840 : -1; }

    // SettingsPreview.java.card
    static int port_settings_card_stops(boolean homeStyle) { return homeStyle ? 3 : 2; }

    // SettingsPreview.java.play
    static boolean port_preview_has_changes(int changed) { return changed != 0; }
    static int port_preview_transform_base(int i) { return i * 7; }
    static boolean port_preview_translate_changed(int changed) { return (changed & 1) != 0; }
    static boolean port_preview_pivot_x_changed(int changed) { return (changed & 2) != 0; }
    static boolean port_preview_pivot_y_changed(int changed) { return (changed & 4) != 0; }
    static boolean port_preview_rotation_changed(int changed) { return (changed & 8) != 0; }
    static boolean port_preview_rotation_y_changed(int changed) { return (changed & 16) != 0; }
    static boolean port_preview_scale_changed(int changed) { return (changed & 32) != 0; }
    static boolean port_preview_alpha_changed(int changed) { return (changed & 64) != 0; }

    // ShortcutMenu.java.<init>
    static int port_shortcut_row_index(int i) {
        final int ROWS = 24;
        final int ROW_WORDS = 3;
        return ROWS + i * ROW_WORDS;
    }

    // ShortcutMenu.java.transition
    static boolean port_shortcut_opening(float target) { return target == 1; }
    static boolean port_shortcut_instant(int duration) { return duration <= 0; }
    static boolean port_shortcut_detach(int duration) { return duration < 0; }

    // Surface.java.backdropBounds
    static float port_surface_sky_inset(float skyExtra, int height) { return skyExtra * height * 0.5F; }
    static float port_surface_sky_left(float skyLeft, int width) { return skyLeft * width; }
    static float port_surface_sky_top(float extra) { return -extra; }
    static float port_surface_sky_right(float skyLeft, float skyExtra, int width) {
        return (1 + skyLeft + skyExtra) * width;
    }
    static float port_surface_sky_bottom(int height, float extra) { return height + extra; }

    // Surface.java.draw
    static boolean port_surface_retained_more(int i, int start, int count) { return i < start + count; }
    static int port_surface_retained_row(int i) {
        final int STRIDE = 32;
        return i * STRIDE;
    }

    // Surface.java.layoutScene
    static int port_surface_rim_size(int iconSize) { return Math.min(512, iconSize); }
    static boolean port_surface_title_more(int i) { return i < 2; }
    static int port_surface_title_span(int i) { return 32 + i * 4; }
    static int port_surface_title_adjustment(int span, int cellWidth) { return (span - 2) * cellWidth; }
    static int port_surface_launcher_blur(float k) { return Math.max(1, Math.round(25 * k)); }
    static int port_surface_fallback_width(int sw) { return sw * 4; }
    static int port_surface_fallback_height(int sh) { return sh * 4; }

    // Surface.java.pane
    static int port_surface_pane_size_index(int at) {
        final int SMALL = 11;
        return at + SMALL;
    }
    static boolean port_surface_pane_original(int op) {
        final int COATING_ONLY = 64;
        return (op & COATING_ONLY) == 0;
    }

    // Surface.java.originalPane
    static boolean port_surface_pane_aero(int op) {
        final int AERO = 1024;
        return (op & AERO) != 0;
    }
    static int port_surface_pane_slot(boolean small) { return small ? 1 : 0; }
    static int port_surface_aero_left(float x) { return Math.round(x); }
    static int port_surface_aero_top(float y) { return Math.round(y); }
    static int port_surface_aero_right(float x, float w) { return Math.round(x + w); }
    static int port_surface_aero_bottom(float y, float h) { return Math.round(y + h); }
    static float port_surface_pane_right(float x, float w) { return x + w; }
    static float port_surface_pane_bottom(float y, float h) { return y + h; }
    static boolean port_surface_pane_solid(int op) {
        final int FAST = 512;
        final int FROST = 2048;
        return (op & (FAST | FROST)) != 0;
    }
    static boolean port_surface_pane_frost(int op) {
        final int FROST = 2048;
        return (op & FROST) != 0;
    }
    static int port_surface_pane_solid_rim(boolean frost) { return frost ? 1442840575 : 1624042239; }
    static boolean port_surface_pane_lens(int op) {
        final int LENS = 4096;
        return (op & LENS) != 0;
    }
    static boolean port_surface_pane_launcher(int op) {
        final int LAUNCHER = 8192;
        return (op & LAUNCHER) != 0;
    }
    static boolean port_surface_pane_clip(boolean launcher, int op) {
        final int CLIP = 16384;
        return launcher || (op & CLIP) != 0;
    }
    static boolean port_surface_pane_flat(int op) {
        final int FLAT = 32768;
        return (op & FLAT) != 0;
    }
    static int port_surface_pane_border(int at) {
        final int BORDER = 9;
        return at + BORDER;
    }
    static int port_surface_pane_rim(boolean flat) { return flat ? 536870911 : 1090519039; }
    static float port_surface_pane_inset_x(float border) { return border * 0.5F; }
    static float port_surface_pane_inset_y(float border) { return border * 0.5F; }

    // Surface.java.clock
    static int port_surface_clock_data(int row) {
        final int DATA = 9;
        return row + DATA;
    }
    static int port_surface_clock_tick(int second) {
        final int ANGLES = 5;
        return second * ANGLES;
    }
    static boolean port_surface_clock_digital(int op) {
        final int DIGITAL = 512;
        return (op & DIGITAL) != 0;
    }
    static float port_surface_clock_text_size(float w) { return w * 0.28F; }
    static boolean port_surface_clock_bitmap(int op) {
        final int FACE = 1024;
        return (op & FACE) != 0;
    }
    static int port_surface_clock_layers(int op) {
        final int TICK = 256;
        return (op & TICK) == 0 ? 3 : 4;
    }
    static boolean port_surface_clock_more(int i, int layers) { return i < layers; }
    static boolean port_surface_clock_full_size(int i) { return i < 2; }
    static int port_surface_clock_inset(int at, int i) {
        final int MINUTE_INSET = 19;
        final int SECOND_INSET = 20;
        return at + (i == 2 ? MINUTE_INSET : SECOND_INSET);
    }
    static boolean port_surface_clock_base(int i) { return i == 0; }
    static int port_surface_clock_angle(int tick, int i) {
        final int SWEEP_HOUR = 2;
        return tick + SWEEP_HOUR + i - 1;
    }
    static float port_surface_clock_left(float x, float inset) { return x + inset; }
    static float port_surface_clock_top(float y, float inset) { return y + inset; }
    static float port_surface_clock_right(float x, float w, float inset) { return x + w - inset; }
    static float port_surface_clock_bottom(float y, float w, float inset) { return y + w - inset; }
    static boolean port_surface_clock_bare(int op) {
        final int BARE = 2048;
        return (op & BARE) != 0;
    }
    static int port_surface_hour_angle(int tick) {
        final int HOUR = 0;
        return tick + HOUR;
    }
    static int port_surface_minute_angle(int tick) {
        final int MINUTE = 1;
        return tick + MINUTE;
    }
    static boolean port_surface_clock_no_seconds(int op) {
        final int TICK = 256;
        return (op & TICK) == 0;
    }
    static int port_surface_second_angle(int tick) {
        final int SECOND = 4;
        return tick + SECOND;
    }

    // Surface.java.calendar
    static float port_surface_month_right(float x, float w) { return x + w; }
    static float port_surface_month_bottom(float y, float h) { return y + h; }

    // Surface.java.drawApp
    static int port_surface_app_data(int row) {
        final int DATA = 9;
        return row + DATA;
    }
    static boolean port_surface_folder_lens(int op) {
        final int FOLDER_GLASS = 4096;
        return (op & FOLDER_GLASS) != 0;
    }
    static int port_surface_folder_left(float x) { return Math.round(x); }
    static int port_surface_folder_top(float y) { return Math.round(y); }
    static int port_surface_folder_size(float w) { return Math.round(w); }
    static float port_surface_folder_right(float x, float w) { return x + w; }
    static float port_surface_folder_bottom(float y, float w) { return y + w; }

    // Surface.java.folderScene
    static boolean port_surface_empty_replay(int end) { return end == 0; }
    static boolean port_surface_replay_app(int kind) { return kind == 1; }
    static int port_surface_replay_row(int i) {
        final int STRIDE = 32;
        return i * STRIDE;
    }
    static int port_surface_replay_opcode(int row) {
        final int OP = 0;
        return row + OP;
    }

    // Surface.java.widgetPlate
    static int port_surface_plate_slot(int kind) { return kind - 3; }
    static int port_surface_plate_fill(float border) { return border == 0 ? -14869217 : -266527457; }
    static float port_surface_plate_right(float x, float w) { return x + w; }
    static float port_surface_plate_bottom(float y, float h) { return y + h; }

    // Surface.java.drawTile
    static int port_surface_tile_opacity(float alpha) {
        final int OPAQUE = 3211263;
        return alpha == 1 ? OPAQUE : (int)(255 * alpha) | Math.round(255 * alpha) << 8 | Math.round(48 * alpha) << 16;
    }

    // Surface.java.onDraw
    static boolean port_surface_frame_repeat(int result) { return result < 0; }
    static int port_surface_frame_count(int result) { return Math.abs(result); }
    static boolean port_surface_frame_waiting(int count) { return count > 0; }
    static boolean port_surface_frame_animating(int result) { return result < 0; }
    static int port_surface_frame_delay(int wait) { return wait > 0 ? wait : -1; }
    static boolean port_surface_frame_haptic(int count) { return count > 0; }
    static boolean port_surface_frame_no_left(int count) { return count == 0; }
    static boolean port_surface_frame_no_pan(int count) { return count == 0; }
    static boolean port_surface_frame_no_focus(int count) { return count == 0; }
    static boolean port_surface_frame_invalidate(int shade, int locateSlot) {
        return shade != 0 || locateSlot >= 0;
    }
    static boolean port_surface_frame_more(int i, int count) { return i < count; }
    static int port_surface_frame_row(int i) {
        final int STRIDE = 32;
        return i * STRIDE;
    }
    static int port_surface_frame_data(int row) {
        final int DATA = 9;
        return row + DATA;
    }
    static int port_surface_frame_opcode(int row) {
        final int OP = 0;
        return row + OP;
    }
    static boolean port_surface_frame_skip(int op) { return op == 0; }
    static int port_surface_frame_kind(int op) {
        final int KIND = 15;
        return op & KIND;
    }
    static boolean port_surface_frame_restore(int kind) { return kind == 9; }
    static boolean port_surface_frame_retained(int kind) { return kind == 10; }
    static boolean port_surface_frame_app(int kind) { return kind == 1; }
    static boolean port_surface_frame_focus(int op) {
        final int FOCUS = 32;
        return (op & FOCUS) != 0;
    }
    static boolean port_surface_page_start(int kind) { return kind == 8; }
    static boolean port_surface_page_rotate(int op) {
        final int ROTATE = 262144;
        return (op & ROTATE) != 0;
    }
    static boolean port_surface_page_flip(int op) {
        final int FLIP = 524288;
        return (op & FLIP) != 0;
    }
    static float port_surface_camera_z(float d) { return -8 * d; }
    static float port_surface_camera_rotation(float h) { return -h; }
    static float port_surface_camera_x(float x) { return -x; }
    static float port_surface_camera_y(float y) { return -y; }
    static boolean port_surface_page_scale(int op) {
        final int SCALE = 1048576;
        return (op & SCALE) != 0;
    }
    static boolean port_surface_widget_hosted(int op) {
        final int HOSTED = 64;
        return (op & HOSTED) != 0;
    }
    static float port_surface_widget_side(float w, float h) { return Math.min(w, h); }
    static int port_surface_widget_corner(int at) {
        final int CORNER = 10;
        return at + CORNER;
    }
    static int port_surface_widget_edge(int at) {
        final int EDGE = 11;
        return at + EDGE;
    }

    // Surface.java.onDraw
    static boolean port_surface_widget_clock(int kind) { return kind == 3; }
    static int port_surface_drop_color(int op) {
        final int GROUP = 4194304;
        return (op & GROUP) == 0 ? -1056964609 : -7670308;
    }

    // Textures.java.lines
    static float port_texture_dot_x(int px) { return px * 0.5F; }
    static float port_texture_dot_y(int px) { return px * 0.5F; }

    // Weather.java.dp
    static int port_weather_dp_slot(int n) {
        final int PX = 16;
        return PX + n;
    }

    // Weather.java.paint
    static boolean port_weather_skip_bitmap(int mask, int i) { return (mask & (1 << i)) == 0; }
    static int port_weather_bitmap_bit(int i) { return 1 << i; }

    // Weather.java.listCities
    static boolean port_weather_more_cards(int i, int n) { return i < n; }

    // Weather.java.cityRow
    static int port_weather_card_condition(int index) { return 3 * index; }
    static int port_weather_card_degrees(int index) { return 3 * index + 1; }
    static int port_weather_card_range(int index) { return 3 * index + 2; }

    // Weather.java.unpack
    static boolean port_weather_read_hour(int i) {
        final int HOURS = 24;
        return i < HOURS;
    }
    static int port_weather_hour_time(int offset, int i) { return offset + i; }
    static boolean port_weather_read_day(int i) {
        final int DAYS = 10;
        return i < DAYS;
    }
    static int port_weather_day_time(int offset, int i) {
        final int HOURS = 24;
        return offset + HOURS + i;
    }

    // Weather.java.render
    static boolean port_weather_more_hour_rows(int at) {
        final int DAY_ROWS = 237;
        return at < DAY_ROWS;
    }
    static int port_weather_hour_label_slot(int at) {
        final int LABEL = 0;
        return at + LABEL;
    }
    static int port_weather_hour_icon_slot(int at) {
        final int ICON = 1;
        return at + ICON;
    }
    static int port_weather_hour_chance_slot(int at) {
        final int CHANCE = 2;
        return at + CHANCE;
    }
    static int port_weather_hour_degrees_slot(int at) {
        final int DEGREES = 3;
        return at + DEGREES;
    }
    static boolean port_weather_more_day_rows(int at) {
        final int LAYOUT_SIZE = 297;
        return at < LAYOUT_SIZE;
    }
    static int port_weather_day_label_slot(int at) {
        final int LABEL = 0;
        return at + LABEL;
    }
    static int port_weather_day_icon_slot(int at) {
        final int ICON = 1;
        return at + ICON;
    }
    static int port_weather_day_low_slot(int at) {
        final int LOW = 2;
        return at + LOW;
    }
    static int port_weather_day_high_slot(int at) {
        final int HIGH = 3;
        return at + HIGH;
    }

    // Weather.java.onSizeChanged
    static int port_weather_band_left_slot(int row) {
        final int LEFT = 4;
        return row + LEFT;
    }
    static int port_weather_band_right_slot(int row) {
        final int RIGHT = 5;
        return row + RIGHT;
    }

    // WidgetSlots.java.start
    static boolean port_widget_inventory_positive(int id) { return id > 0; }

    // WidgetSlots.java.pick
    static int port_widget_provider_category(int i) { return 2 * i; }
    static int port_widget_provider_features(int i) { return 2 * i + 1; }
    static boolean port_widget_provider_more(int i, int count) { return i < count; }

    // WidgetSlots.java.<init>
    static int port_widget_picker_capacity(int count) { return count + 2 * ((count + 31) / 32) + 1 + count; }

    // WidgetSlots.java.finish
    static boolean port_widget_update_more(int i) { return i < 2; }
    static boolean port_widget_update_hidden(int shown, int i) { return (shown & (1 << i)) == 0; }
    static boolean port_widget_update_size(int dirty) {
        final int SIZE = 1;
        return (dirty & SIZE) != 0;
    }
    static boolean port_widget_update_publish(int dirty) {
        final int PUBLISH = 65536;
        return (dirty & PUBLISH) != 0;
    }
    static boolean port_widget_update_edit(int dirty) {
        final int EDIT_MODE = 131072;
        return (dirty & EDIT_MODE) != 0;
    }
    static boolean port_widget_update_pose(int dirty) {
        final int POSE = 128;
        return (dirty & POSE) != 0;
    }
    static boolean port_widget_update_position(int dirty) {
        final int POSITION = 2;
        return (dirty & POSITION) != 0;
    }
    static boolean port_widget_update_pivot(int dirty) {
        final int PIVOT = 4;
        return (dirty & PIVOT) != 0;
    }
    static boolean port_widget_update_rotation(int dirty) {
        final int ROTATION = 8;
        return (dirty & ROTATION) != 0;
    }
    static boolean port_widget_update_tilt(int dirty) {
        final int TILT = 16;
        return (dirty & TILT) != 0;
    }
    static boolean port_widget_update_scale(int dirty) {
        final int SCALE = 32;
        return (dirty & SCALE) != 0;
    }
    static boolean port_widget_update_alpha(int dirty) {
        final int ALPHA = 64;
        return (dirty & ALPHA) != 0;
    }

    // ZeroPage.java.field
    static int port_feed_span_offset(int span, int key) { return (span + key) * 4; }

    // ZeroPage.java.dispatch
    static boolean port_feed_ignored(int effects) { return effects == 0; }
    static boolean port_feed_hide_picker(int effects) {
        final int HIDE = 4;
        return (effects & HIDE) != 0;
    }
    static boolean port_feed_scroll_top(int effects) {
        final int TOP = 16;
        return (effects & TOP) != 0;
    }
    static boolean port_feed_persist(int effects) {
        final int SAVE = 8;
        return (effects & SAVE) != 0;
    }
    static boolean port_feed_open_picker(int effects) {
        final int OPEN = 2;
        return (effects & OPEN) != 0;
    }
    static boolean port_feed_fade_out(int effects) {
        final int FADE_OUT = 64;
        return (effects & FADE_OUT) != 0;
    }
    static boolean port_feed_render_now(int effects) {
        final int RENDER = 1;
        return (effects & RENDER) != 0;
    }

    // ZeroPage.java.render
    static boolean port_feed_fade_in(int effects) {
        final int FADE_IN = 32;
        return (effects & FADE_IN) != 0;
    }
    static boolean port_feed_wrap_clock(int effects) {
        final int WRAP = 128;
        return (effects & WRAP) != 0;
    }
    static boolean port_feed_empty_row(int effects) {
        final int EMPTY = 256;
        return (effects & EMPTY) != 0;
    }

    // Workspace.java.<init>
    static int port_legacy_catalog_header(int count) { return 28 + 16 * count; }
    static int port_legacy_catalog_bytes(int header, int units) { return header + 2 * units; }
    static int port_legacy_catalog_order(int count) { return 8 + 8 * count; }
    static int port_legacy_catalog_scratch(int order, int count) { return order + 4 * count; }
    static int port_legacy_catalog_text_start(int header) { return header / 2; }

    // Workspace.java.reorder
    static boolean port_legacy_cycle_continues(int src, int i) { return src != i; }

    // Workspace.java.index
    static boolean port_legacy_row_outside(int i, int count) { return i < 0 || i >= count; }
    static int port_legacy_desktop_slot(int i) { return 5 + i; }
}
