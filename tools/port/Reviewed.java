// SPDX-License-Identifier: GPL-3.0-only
// Frozen Android arithmetic. Host tests only.
final class Reviewed {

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
    static int port_weekday_x(int i) { return 2 * i; }
    static int port_weekday_y(int i) { return 2 * i + 1; }
    static int port_weekday_color(int i, int weekend, int ink) { return i >= 5 ? weekend : ink; }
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
    static int port_surface_pane_rim(boolean flat) { return flat ? 536870911 : 1090519039; }
    static float port_surface_pane_inset_x(float border) { return border * 0.5F; }
    static float port_surface_pane_inset_y(float border) { return border * 0.5F; }

    // Surface.java.clock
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
    static int port_surface_folder_left(float x) { return Math.round(x); }
    static int port_surface_folder_top(float y) { return Math.round(y); }
    static int port_surface_folder_size(float w) { return Math.round(w); }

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

    // Calculator.java.update
    static boolean port_calculator_invalid_changes(int changes) { return changes < 0; }
    static boolean port_calculator_bind_expression(int changes) {
        final int EXPRESSION = 1;
        return (changes & EXPRESSION) != 0;
    }
    static boolean port_calculator_bind_value(int changes) {
        final int VALUE = 2;
        return (changes & VALUE) != 0;
    }
    static boolean port_calculator_bind_clear(int changes) {
        final int CLEAR = 4;
        return (changes & CLEAR) != 0;
    }
    static boolean port_calculator_bind_all_clear(int changes) {
        final int ALL_CLEAR = 8;
        return (changes & ALL_CLEAR) != 0;
    }

    // Catalog.java.<init>
    static int port_inventory_column_count(int n) { return 4 * n; }
    static boolean port_inventory_scan_next(int i, int n) { return i < n; }
    static int port_inventory_scope_cell(int n, int i) { return 2 * n + i; }
    static int port_inventory_heading_cell(int n, int i) { return 3 * n + i; }
    static int port_inventory_app_word(int i) {
        final int APP = 8;
        return i * APP;
    }
    static int port_inventory_own_flag(boolean own) {
        final int INTERNAL = 1;
        return own ? INTERNAL : 0;
    }
    static int port_inventory_auto_word(int at) {
        final int AUTOMATIC = 1;
        return at + AUTOMATIC;
    }
    static int port_inventory_install_low(int at) {
        final int LOW = 5;
        return at + LOW;
    }
    static int port_inventory_install_high(int at) {
        final int HIGH = 6;
        return at + HIGH;
    }

    // Coating.java.prepare
    static boolean port_coats_has_fill(int count) { return count != 0; }
    static int port_coats_fill_end(int count) {
        final int FILL = 13;
        return FILL + count;
    }
    static boolean port_coats_clay_ramp(int mode) {
        final int CLAY = 12;
        return mode == CLAY;
    }

    // Coating.java.draw
    static boolean port_coats_more_layers(int ops) { return ops != 0; }
    static int port_coats_next_layer(int ops) { return ops & 15; }
    static boolean port_coats_pattern_layer(int op) {
        final int PATTERN_LAYER = 3;
        return op == PATTERN_LAYER;
    }

    // ColorPicker.java.setColor
    static boolean port_prefs_picker_channel_changed(int changes, int i) {
        return (changes & (1 << i)) != 0;
    }
    static boolean port_prefs_picker_sat_changed(int changes) {
        final int SAT_RAMP = 8;
        return (changes & SAT_RAMP) != 0;
    }
    static boolean port_prefs_picker_value_changed(int changes) {
        final int VALUE_RAMP = 16;
        return (changes & VALUE_RAMP) != 0;
    }

    // ControlBackground.java.show
    static int port_controls_preview_slot(int i) { return 7 + 6 * i; }

    // ControlCatalog.java.<init>
    static boolean port_controls_catalog_more(int i, int count) { return i < count; }
    static int port_controls_catalog_ends_offset(int count) { return count * 4; }
    static int port_controls_catalog_text_offset(int count) { return count * 8; }

    // ControlEditor.java.open
    static boolean port_drawer_editor_has_indicator(int i) { return i < 3; }

    // ControlEditor.java.headerButton
    static int port_drawer_header_text_size(boolean save) { return save ? 22 : 32; }
    static int port_drawer_header_fill(boolean save) { return save ? -16745729 : 1090519039; }

    // ControlEditorPreview.java.<init>
    static int port_drawer_preview_command_words(int page) {
        return page == 0 ? 195 : page == 1 ? 130 : 202;
    }
    static int port_drawer_preview_icon_count(int page) { return page == 0 ? 12 : 6; }
    static int port_drawer_preview_accessibility(int page) {
        final int IMPORTANT_FOR_ACCESSIBILITY_NO = 2;
        final int IMPORTANT_FOR_ACCESSIBILITY_YES = 1;
        return page == 0 ? IMPORTANT_FOR_ACCESSIBILITY_NO : IMPORTANT_FOR_ACCESSIBILITY_YES;
    }
    static boolean port_drawer_preview_has_label(int page) { return page != 0; }
    static boolean port_drawer_preview_music_label(int page) { return page == 1; }

    // ControlPanel.java.selectPage
    static int port_drawer_rail_page_offset(int index) { return 12 * index; }
    static boolean port_drawer_rail_has_dot(int i) { return i < 3; }

    // ControlPanel.java.step
    static boolean port_drawer_meter_press(int effects) {
        final int PRESS = 1;
        return (effects & PRESS) != 0;
    }
    static boolean port_drawer_meter_wait(int effects) {
        final int WAIT = 4;
        return (effects & WAIT) != 0;
    }
    static boolean port_drawer_meter_clear(int effects) {
        final int CLEAR = 8;
        return (effects & CLEAR) != 0;
    }
    static boolean port_drawer_meter_set(int effects) {
        final int SET = 16;
        return (effects & SET) != 0;
    }
    static boolean port_drawer_meter_apply(int effects) {
        final int APPLY = 32;
        return (effects & APPLY) != 0;
    }
    static boolean port_drawer_meter_click(int effects) {
        final int CLICK = 64;
        return (effects & CLICK) != 0;
    }
    static boolean port_drawer_meter_long_click(int effects) {
        final int LONG = 128;
        return (effects & LONG) != 0;
    }
    static boolean port_drawer_meter_release(int effects) {
        final int RELEASE = 2;
        return (effects & RELEASE) != 0;
    }

    // ControlPanel.java.display
    static int port_drawer_page_bit(int i) { return 1 << i; }
    static boolean port_drawer_page_moved(int moved, int bit) { return (moved & bit) != 0; }
    static boolean port_drawer_page_toggled(int toggled, int bit) { return (toggled & bit) != 0; }
    static int port_drawer_page_visibility(int mask, int bit) {
        final int VISIBLE = 0;
        final int INVISIBLE = 4;
        return (mask & bit) != 0 ? VISIBLE : INVISIBLE;
    }
    static boolean port_drawer_timeline_revealed(int toggled, int mask) { return (toggled & mask & 2) != 0; }

    // ControlPanel.java.step
    static boolean port_drawer_pager_dismiss(int effects) {
        final int DISMISS = 32;
        return (effects & DISMISS) != 0;
    }
    static boolean port_drawer_pager_cancel_animation(int effects) {
        final int CAPTURE = 1;
        final int SELECT = 4;
        return (effects & (CAPTURE | SELECT)) != 0;
    }
    static boolean port_drawer_pager_select(int effects) {
        final int SELECT = 4;
        return (effects & SELECT) != 0;
    }
    static boolean port_drawer_pager_display(int effects) {
        final int DISPLAY = 2;
        return (effects & DISPLAY) != 0;
    }
    static boolean port_drawer_pager_animate(int effects) {
        final int ANIMATE = 8;
        return (effects & ANIMATE) != 0;
    }
    static boolean port_drawer_pager_spring(int effects) {
        final int SPRING = 16;
        return (effects & SPRING) != 0;
    }
    static boolean port_drawer_pager_capture(int effects) {
        final int CAPTURE = 1;
        return (effects & CAPTURE) != 0;
    }

    // ControlPosition.java.update
    static int port_drawer_edge_outline_alpha(int alpha) { return alpha / 2; }

    // ControlPosition.java.pickColor
    static boolean port_drawer_color_has_channel(int i) { return i < 3; }
    static int port_drawer_color_progress(int color, int i) { return (color >> (16 - 8 * i)) & 255; }
    static int port_drawer_color_track_tint(int i) { return -16777216 | (255 << (16 - 8 * i)); }

    // ControlSettings.java.step
    static boolean port_controls_setup_pending(int result) {
        final int WANTED = 2;
        return (result & WANTED) != 0;
    }

    // ControlSettings.java.permissions
    static boolean port_controls_setup_enabled(int result) {
        final int ENABLED = 1;
        return (result & ENABLED) != 0;
    }
    static boolean port_controls_setup_granted(int result) {
        final int GRANTED = 4;
        return (result & GRANTED) != 0;
    }

    // ControlSettings.java.onDraw
    static int port_controls_arrow_ink_word(boolean back) {
        final int BACK_INK = 22;
        final int NEXT_INK = 23;
        return back ? BACK_INK : NEXT_INK;
    }

    // Customize.java.grid
    static boolean port_prefs_more_choices(int i, int size) { return i < size; }

    // Customize.java.choices
    static boolean port_prefs_choice_editable(boolean active) { return !active; }

    // Customize.java.ink
    static int port_prefs_swatch_base(int key) {
        final int SWATCHES = 59;
        return SWATCHES + 3 * key;
    }

    // Customize.java.surfaces
    static boolean port_prefs_finish_change(int i, int mode) { return i != mode; }

    // Customize.java.widgets
    static boolean port_prefs_clock_options(int slot) { return slot == 0; }

    // FolderPages.java.closing
    static boolean port_folder_dialog_closing(int windowState) {
        final int CLOSING = 1;
        return (windowState & CLOSING) != 0;
    }

    // FolderPages.java.showGap
    static boolean port_folder_preview_more(int at, int words) { return at < words; }
    static int port_folder_preview_index(int command) { return command & 63; }
    static int port_folder_preview_mode(int command) { return command >>> 7; }
    static int port_folder_preview_alpha(int command) { return (command >>> 6) & 1; }
    static boolean port_folder_preview_keep(int mode) { return mode == 0; }
    static boolean port_folder_preview_animate(int mode) { return mode != 1; }
    static int port_folder_preview_delay(int mode) { return mode - 2; }

    // FolderPages.java.transition
    static boolean port_folder_label_finish(int label) {
        final int RENAME = 4;
        return label == RENAME;
    }
    static boolean port_folder_label_restore(int label) {
        final int RESET_STRIP = 1024;
        return label == RESET_STRIP;
    }
    static boolean port_folder_label_leave(int label) {
        final int LEAVE = 2;
        return label == LEAVE;
    }
    static boolean port_folder_apply_panel_opacity(int alpha) { return alpha >= 0; }
    static boolean port_folder_apply_title_opacity(int title) { return title >= 0; }
    static boolean port_folder_apply_scene_opacity(int background) { return background >= 0; }
    static boolean port_folder_play_transition(int direction) { return direction >= 0; }
    static boolean port_folder_expand_transition(int direction) { return direction != 0; }

    // FolderPages.java.animateFolder
    static boolean port_folder_replay_more(int at, int words) { return at < words; }
    static int port_folder_replay_slot(int command) { return command & 15; }
    static int port_folder_replay_collapsed(int command) { return (command >>> 4) & 63; }
    static boolean port_folder_replay_fade(int collapsed) { return collapsed == 0; }
    static int port_folder_replay_target(int command) { return command >>> 10; }

    // FolderPages.java.fill
    static boolean port_folder_grid_more_rows(int y, int rows) { return y < rows; }
    static int port_folder_grid_height_index(int y) {
        final int HEIGHTS = 14;
        return HEIGHTS + y;
    }
    static boolean port_folder_grid_more_columns(int x, int columns) { return x < columns; }
    static int port_folder_grid_width_index(int x) {
        final int WIDTHS = 10;
        return WIDTHS + x;
    }

    // FolderPages.java.dispatchTouchEvent
    static boolean port_folder_touch_captured(int touch) {
        final int CAPTURE = 1;
        return (touch & CAPTURE) != 0;
    }
    static boolean port_folder_touch_forward(int touch) {
        final int CONSUME = 2;
        return (touch & CONSUME) == 0;
    }
    static boolean port_folder_touch_delete(int touch) {
        final int REMOVE = 4;
        return (touch & REMOVE) != 0;
    }

    // FolderPages.java.dispatchDraw
    static int port_folder_draw_pose_index(int slot) {
        final int POSE_STRIDE = 3;
        return slot * POSE_STRIDE;
    }
    static int port_folder_badge_fill_opacity(int badgeAlpha) { return badgeAlpha >>> 8; }
    static int port_folder_badge_line_opacity(int badgeAlpha) { return badgeAlpha & 255; }

    // FolderPages.java.onTouch
    static boolean port_folder_touch_start_timer(int touch) {
        final int ARM = 8;
        return (touch & ARM) != 0;
    }
    static boolean port_folder_touch_stop_timer(int touch) {
        final int STOP = 16;
        return (touch & STOP) != 0;
    }

    // Gallery.java.search
    static boolean port_gallery_fold_resolved(int count) { return count != -2; }

    // Gallery.java.searchPhotos
    static boolean port_gallery_search_more_rows(int start, int total) { return start < total; }
    static boolean port_gallery_search_failed(int count) { return count < 0; }
    static int port_gallery_result_length(int used, int count) { return used + count; }
    static int port_gallery_result_capacity(int total, int used, int count) {
        return Math.min(total, Math.max(used + count, Math.max(16, used * 2)));
    }

    // Gallery.java.<init>
    static int port_gallery_back_target(int index) { return index - 1; }
    static boolean port_gallery_view_navigation(int photoCount) { return photoCount > 1; }

    // Gallery.java.display
    static int port_gallery_changed_slot_bit(int j) { return 1 << j; }

    // GlassPane.java.<init>
    static boolean port_coats_light_finish(int flags) {
        final int LIGHT = 512;
        return (flags & LIGHT) != 0;
    }

    // Home.java.dp
    static int port_mainui_density_pixel(float v, float density) { return Math.round(v * density); }

    // Home.java.shortcut
    static int port_mainui_shortcut_id(int index) { return index * 3; }
    static int port_mainui_shortcut_label(int index) { return index * 3 + 1; }
    static int port_mainui_shortcut_style(int index) { return index * 3 + 2; }
    static int port_mainui_shortcut_bit(int index) { return 1 << index; }

    // Home.java.collect
    static boolean port_mainui_original_artwork(int theme) { return theme == 0; }

    // Home.java.defaults
    static boolean port_mainui_google_folder(int index) { return index == -1; }
    static boolean port_mainui_games_folder(int index) { return index == -2; }

    // Home.java.save
    static boolean port_mainui_store_order(boolean preserveOrder) { return !preserveOrder; }

    // Home.java.title
    static boolean port_mainui_bold_title(int size) { return size >= 19; }
    static float port_mainui_title_tracking(int size) { return size >= 19 ? -0.015F : 0.008F; }

    // Home.java.onDraw
    static boolean port_mainui_live_period(int period) { return period > 0; }
    static int port_mainui_lite_period(int period) { return Math.max(period, 60000); }
    static boolean port_mainui_idle_period(int period) { return period == 0; }

    // Home.java.menuRow
    static boolean port_mainui_placed_folder(int pos) { return pos >= 0; }
    static int port_mainui_ungroup_insert(int pos, int pinnedCount) {
        return Math.max(pos + 1, pinnedCount);
    }

    // Home.java.group
    static boolean port_mainui_option_selected(int i, int selected) { return i == selected; }

    // Home.java.appearance
    static int port_mainui_size_slot(int i) {
        final int SIZES = 2;
        return SIZES + i;
    }
    static int port_mainui_grid_slot(int i) {
        final int GRIDS = 7;
        return GRIDS + i;
    }

    // HomeOrder.java.restore
    static boolean port_desk_restore_next(int i, int n) { return i < n; }
    static boolean port_desk_restore_valid(int id, int n) { return id >= 0 && id < n; }
    static boolean port_desk_restore_hidden_next(int i, int n) { return i < n; }
    static boolean port_desk_restore_unsaved(boolean hasOrder) { return !hasOrder; }
    static boolean port_desk_restore_loose(int index) { return index >= 0; }
    static boolean port_desk_restore_member_next(int j, int count) { return j < count; }

    // HomeSearch.java.buildSuggestions
    static boolean port_find_suggestion_first(int first) { return first == 0; }
    static int port_find_suggestion_height(int first, int pitch) { return first == 0 ? pitch : 0; }
    static boolean port_find_suggestion_toggle(int first) { return first != 0; }
    static boolean port_find_chip_next(int i, int count) { return i < count; }

    // HomeSearch.java.results
    static int port_find_result_word(int i) { return 4 + i; }
    static boolean port_find_result_source(int flags) {
        final int FIRST = 2;
        return (flags & FIRST) != 0;
    }
    static boolean port_find_result_divider(int flags) {
        final int DIVIDE = 4;
        return (flags & DIVIDE) != 0;
    }

    // HomeSearch.java.append
    static boolean port_find_result_static(int flags) {
        final int ARRIVE = 1;
        return (flags & ARRIVE) == 0;
    }

    // IconCache.java.queue
    static int port_icon_request_mask(int i) { return 1 << i; }

    // IconCache.java.flush
    static boolean port_icon_hash_requested(int requested) { return requested != 0; }
    static boolean port_icon_queue_nonempty(int count) { return count != 0; }

    // IconCache.java.put
    static boolean port_icon_standalone_slot(int i) {
        final int BATCH = 12;
        return i < BATCH;
    }
    static int port_icon_standalone_mask(int i) { return 1 << i; }
    static int port_icon_application_identity(int i) { return 2 * i; }
    static int port_icon_application_revision(int i) { return 2 * i + 1; }

    // LibraryGlass.java.canSkip
    static boolean port_cards_need_indices(int exposedIndices) { return exposedIndices < 0; }

    // LibraryGlass.java.<init>
    static int port_cards_opacity(float mix, boolean launcher) { return mix < 0 ? 0 : launcher ? 255 : 200; }
    static boolean port_cards_inactive(int opacity) { return opacity == 0; }

    // LibraryGlass.java.add
    static int port_cards_fallback(int opacity, int color, int a) {
        return opacity == 0 ? color : (color & 16777215) | (a << 24);
    }

    // LibraryGlass.java.onPreDraw
    static boolean port_cards_soft_wallpaper(boolean launcher, boolean blurred) {
        return launcher && blurred;
    }
    static boolean port_cards_unit_zoom(float zoom) { return zoom == 1; }

    // LibraryGlass.java.onDraw
    static boolean port_cards_empty_clip(int clipBottom, int clipTop) { return clipBottom <= clipTop; }
    static boolean port_cards_invalid_scale(float scale) { return scale <= 0; }
    static float port_cards_scroll_origin(int top, int shelfY) { return -(float)top - shelfY; }
    static boolean port_cards_nonempty(int indices) { return indices > 0; }
    static boolean port_cards_final_batch(int first) { return first == 0; }

    // LibraryShelf.java.<init>
    static boolean port_shelf_bad_cell_capacity(int words) { return words < 0; }
    static boolean port_shelf_build_group(int i, int count) { return i < count; }

    // LibraryShelf.java.group
    static boolean port_shelf_hidden_group(int cells) { return cells == 0; }
    static boolean port_shelf_construct_cell(int i, int cells) { return i < cells; }
    static boolean port_shelf_preview_quadrant(int i, int direct) { return i == direct; }
    static boolean port_shelf_construct_mini(int j, int minis) { return j < minis; }
    static int port_shelf_preview_x_index(int m) {
        final int MINI_X = 4;
        return m + MINI_X;
    }
    static int port_shelf_preview_y_index(int m) {
        final int MINI_Y = 5;
        return m + MINI_Y;
    }
    static int port_shelf_preview_app_index(int m) {
        final int MINI_ITEM = 6;
        return m + MINI_ITEM;
    }
    static int port_shelf_target_corner_index(int q) {
        final int GLYPH_CORNER = 0;
        return q + GLYPH_CORNER;
    }
    static int port_shelf_target_start_index(int q) {
        final int PAD_START = 1;
        return q + PAD_START;
    }
    static int port_shelf_target_top_index(int q) {
        final int PAD_TOP = 2;
        return q + PAD_TOP;
    }
    static int port_shelf_target_bottom_index(int q) {
        final int PAD_BOTTOM = 3;
        return q + PAD_BOTTOM;
    }

    // LibraryShelf.java.getView
    static boolean port_shelf_bind_column(int x, int columns) { return x < columns; }

    // LibraryShelf.java.onTextChanged
    static int port_shelf_query_profile(boolean query) {
        final int QUERY = 74;
        final int BROWSE = 69;
        return query ? QUERY : BROWSE;
    }

    // LibraryShelf.java.setList
    static int port_shelf_list_profile(boolean list) {
        final int QUERY = 74;
        final int BROWSE = 69;
        return list ? QUERY : BROWSE;
    }
    static boolean port_shelf_search_complete(float progress) { return progress >= 1; }

    // LibraryShelf.java.scrollTarget
    static boolean port_shelf_grid_owner(int target) {
        final int GROUPS = 2;
        return target == GROUPS;
    }
    static boolean port_shelf_list_owner(int target) {
        final int LIST = 3;
        return target == LIST;
    }

    // LibraryShelf.java.preview
    static int port_shelf_pull_visibility(float opacity) {
        final int VISIBLE = 0;
        final int GONE = 8;
        return opacity > 0 ? VISIBLE : GONE;
    }
    static float port_shelf_preview_complement(float opacity) { return 1 - opacity; }

    // LibraryShelf.java.dispatchTouchEvent
    static boolean port_shelf_track_drag(int actions) {
        final int TRACK = -1;
        return actions == TRACK;
    }
    static boolean port_shelf_dispatch_child(int actions) {
        final int PASS = 0;
        return actions <= PASS;
    }
    static boolean port_shelf_cancel_child(int actions) {
        final int CANCEL_CHILD = 2;
        return (actions & CANCEL_CHILD) != 0;
    }
    static boolean port_shelf_stop_rebound(int actions) {
        final int CANCEL_CHILD = 2;
        final int RELEASE = 16;
        return (actions & (CANCEL_CHILD | RELEASE)) != 0;
    }
    static boolean port_shelf_apply_pull(int actions) {
        final int TRANSLATE = 4;
        return (actions & TRANSLATE) != 0;
    }
    static boolean port_shelf_start_rebound(int actions) {
        final int SPRING = 32;
        return (actions & SPRING) != 0;
    }
    static boolean port_shelf_focus_search(int actions) {
        final int OPEN = 64;
        return (actions & OPEN) != 0;
    }
    static boolean port_shelf_show_pull(int actions) {
        final int PREVIEW = 8;
        return (actions & PREVIEW) != 0;
    }

    // LibraryShelf.java.updateRows
    static boolean port_shelf_layer_run(int run) { return run < 12; }
    static int port_shelf_run_layer_type(int run) {
        final int LAYER_TYPE_NONE = 0;
        final int LAYER_TYPE_SOFTWARE = 1;
        return run < 8 ? LAYER_TYPE_NONE : LAYER_TYPE_SOFTWARE;
    }

    // LibraryShelf.java.onMeasure
    static float port_shelf_rail_scale(float step, int pitch) { return step / pitch; }

    // LibraryShelf.java.onTouchEvent
    static boolean port_shelf_reject_rail(int hit) {
        final int RAIL_REJECT = -1;
        return hit == RAIL_REJECT;
    }
    static boolean port_shelf_reset_rail(int hit) {
        final int RAIL_RESET = -3;
        return hit == RAIL_RESET;
    }
    static boolean port_shelf_select_rail(int hit) { return hit >= 0; }

    // LiteFinish.java.coat
    static int port_coats_hairline_width(float density) { return Math.max(1, Math.round(0.7F * density)); }
    static int port_coats_hairline_color(boolean light) { return light ? -637534209 : -1814562049; }

    // LockPanel.java.style
    static int port_securityui_style_index(int pair, boolean state) { return pair + (state ? 1 : 0); }

    // LockPanel.java.center
    static boolean port_securityui_center_bold(int size) { return size >= 16; }

    // LockPanel.java.filters
    static boolean port_securityui_filter_more(int i) { return i < 2; }
    static boolean port_securityui_filter_locked(int i) { return i == 0; }
    static int port_securityui_filter_state_index(int i) {
        final int FILTER = 145;
        return FILTER + i;
    }
    static int port_securityui_filter_fill_index(int i) {
        final int FILTER_FILL = 147;
        return FILTER_FILL + i;
    }
    static boolean port_securityui_filter_change(boolean locked, boolean on) { return locked != on; }

    // LockPanel.java.bind
    static int port_securityui_row_header_index(int key) {
        final int HEADER = 0;
        return HEADER + key;
    }
    static int port_securityui_row_title_index(int key) {
        final int TITLE = 32;
        return TITLE + key;
    }
    static int port_securityui_row_gap_index(int key) {
        final int GAP = 64;
        return GAP + key;
    }
    static int port_securityui_row_profile_index(int key) {
        final int PROFILE = 96;
        return PROFILE + key;
    }
    static int port_securityui_row_divider_index(int key) {
        final int DIVIDER = 128;
        return DIVIDER + key;
    }

    // LockPanel.java.confirm
    static boolean port_securityui_subject_numeric(int last) { return last < 0; }
    static boolean port_securityui_subject_singular(int last) { return last == -1; }
    static boolean port_securityui_subject_name(int last) { return last == 0; }
    static boolean port_securityui_subject_three(int last) { return last == 2; }

    // LockPanel.java.onDraw
    static float port_securityui_mark_scale(boolean enlarge, float size) {
        return enlarge ? size / 24 : Math.min(1, size / 24);
    }

    // LookPreview.java.onDraw
    static float port_swatch_sky_top(int b, int w, int sh, int sw) {
        return b - Math.max(b, (float)w * sh / sw);
    }
    static float port_swatch_margin(float d) { return 4 * d; }
    static float port_swatch_radius(int b) { return b * 0.2F; }
    static float port_swatch_right(int w, float m) { return w - m; }
    static float port_swatch_bottom(int b, float m) { return b - m; }
    static float port_swatch_inner_width(int w, float m) { return w - 2 * m; }
    static float port_swatch_inner_height(int b, float m) { return b - 2 * m; }

    // MiniTask.java.onResume
    static boolean port_mini_resume_wait(int plan) {
        final int WAIT = 0;
        return plan == WAIT;
    }
    static boolean port_mini_resume_close(int plan) {
        final int CLOSE = 64;
        return plan == CLOSE;
    }
    static boolean port_mini_resume_open(int plan) {
        final int OPEN = 32;
        final int SETUP = 128;
        return plan == OPEN || plan == SETUP;
    }
    static boolean port_mini_resume_setup(int plan) {
        final int SETUP = 128;
        return plan == SETUP;
    }

    // PanelHost.java.mount
    static boolean port_panel_title_library(int type) {
        final int LIBRARY = 1;
        return type == LIBRARY;
    }
    static boolean port_panel_title_search(int type) {
        final int SEARCH = 2;
        return type == SEARCH;
    }

    // PanelHost.java.display
    static boolean port_panel_vertical(int kind) {
        final int SEARCH = 2;
        return kind == SEARCH;
    }

    // PanelHost.java.updateBackdrop
    static boolean port_panel_reveal_home(int frameFlags) {
        final int REVEAL = 1024;
        return (frameFlags & REVEAL) != 0;
    }
    static boolean port_panel_cover_home(int frameFlags) {
        final int COVER = 512;
        return (frameFlags & COVER) != 0;
    }
    static boolean port_panel_slide_layers(int frameFlags) {
        final int SLIDING = 256;
        return (frameFlags & SLIDING) != 0;
    }

    // PanelHost.java.settle
    static boolean port_panel_closing(boolean open) { return !open; }
    static boolean port_panel_immediate(int ms) { return ms <= 0; }

    // PowerBudget.java.layersForCanvas
    static boolean port_energy_canvas_blocked(boolean hot, boolean hidden) { return hot || hidden; }

    // PowerBudget.java.select
    static int port_energy_choice(int plan) { return plan & 7; }
    static int port_energy_mode(int plan) { return (plan >> 3) & 7; }
    static boolean port_energy_low(int plan) { return (plan & 64) != 0; }
    static boolean port_energy_legacy(int plan) { return (plan & 128) != 0; }
    static boolean port_energy_direct(int plan) { return (plan & 256) != 0; }

    // PowerBudget.java.preloadScene
    static boolean port_energy_preload(boolean lowRam, boolean hot, boolean hidden) {
        return !lowRam && !hot && !hidden;
    }

    // PowerBudget.java.choose
    static boolean port_energy_same_choice(int selected, int choice) { return selected == choice; }
    static boolean port_energy_was_fast(int before) {
        final int FAST = 4;
        return before == FAST;
    }
    static boolean port_energy_was_full(int before) {
        final int FULL = 1;
        return before == FULL;
    }

    // PowerBudget.java.<init>
    static boolean port_energy_tiny(int profile) { return (profile & 8) != 0; }
    static int port_energy_automatic(int profile) { return profile & 7; }
    static boolean port_energy_boot_valid(int boot) { return boot >= 0; }
    static boolean port_energy_save_probe(boolean sameBoot, boolean direct, boolean autoLegacy) {
        return !sameBoot && direct && !autoLegacy;
    }

    // PowerBudget.java.start
    static boolean port_energy_thermal_eligible(boolean lowRam) { return !lowRam; }

    // SettingsHub.java.navigation
    static boolean port_prefs_functions_active(boolean home) { return !home; }

    // SettingsHub.java.image
    static int port_prefs_bitmap_index(boolean large) {
        final int HERO_BITMAP = 16;
        final int ICON_BITMAP = 17;
        return large ? HERO_BITMAP : ICON_BITMAP;
    }
    static int port_prefs_radius_index(boolean large) {
        final int HERO_RADIUS = 27;
        final int ICON_RADIUS = 30;
        return large ? HERO_RADIUS : ICON_RADIUS;
    }

    // SettingsHub.java.item
    static boolean port_prefs_row_hero(int flags) {
        final int HERO = 1;
        return (flags & HERO) != 0;
    }
    static int port_prefs_edge_index(boolean hero) {
        final int HERO_EDGE = 21;
        final int ICON_EDGE = 22;
        return hero ? HERO_EDGE : ICON_EDGE;
    }
    static int port_prefs_gap_index(boolean hero) {
        final int HERO_GAP = 25;
        final int ICON_GAP = 28;
        return hero ? HERO_GAP : ICON_GAP;
    }
    static int port_prefs_title_index(boolean hero) {
        final int HERO_TITLE = 26;
        final int ICON_TITLE = 29;
        return hero ? HERO_TITLE : ICON_TITLE;
    }
    static boolean port_prefs_row_badge(int flags) {
        final int NEW_STYLE = 2;
        return (flags & NEW_STYLE) != 0;
    }

    // SettingsHub.java.show
    static boolean port_prefs_more_rows(int i, int count) { return i < 3 * count; }

    // SettingsHub.java.bindEntry
    static boolean port_prefs_row_ready(int flags) {
        final int READY = 4;
        return (flags & READY) != 0;
    }

    // SettingsPreview.java.play
    static int port_miniature_page(int index) { return index / 7; }
    static int port_miniature_property(int index) { return index % 7; }

    // Surface.java.removeBadge
    static float port_canvas_badge_radius(float w) { return w * 0.2F; }
    static int port_canvas_badge_fill(float alpha) { return (int)(alpha * 243); }
    static int port_canvas_badge_line(float alpha) { return (int)(alpha * 255); }
    static float port_canvas_badge_width(float w) { return w * 0.03F; }
    static float port_canvas_badge_left(float x, float radius) { return x - radius * 0.45F; }
    static float port_canvas_badge_right(float x, float radius) { return x + radius * 0.45F; }

    // Surface.java.<init>
    static boolean port_canvas_valid_day(int i) { return i <= 31; }

    // Surface.java.layoutScene
    static boolean port_scene_tablet_motion(boolean tablet, boolean unfolded) { return tablet && !unfolded; }
    static boolean port_scene_caption_bold(int weight) { return weight == 2; }
    static boolean port_scene_caption_regular(int weight) { return weight == 1; }
    static boolean port_scene_caption_optical(int weight) { return weight == 0; }
    static int port_canvas_title_slot(int i) { return 17 + i; }
    static boolean port_scene_layout_unchanged(boolean refresh) { return !refresh; }
    static boolean port_scene_palette_match(int wallpaperType, int palette) {
        return wallpaperType == palette;
    }
    static boolean port_scene_builtin_sky(int palette) { return palette >= 0; }
    static boolean port_scene_cache_eligible(boolean first, boolean lite, int palette) {
        return first && !lite && palette >= 0;
    }
    static float port_scene_cover_width(int width) { return (float)width; }
    static float port_scene_cover_height(int height) { return (float)height; }
    static float port_scene_cover_right(int width, float x) { return width - x; }
    static float port_scene_cover_bottom(int height, float y) { return height - y; }

    // Surface.java.pane
    static int port_canvas_pane_data(int row) {
        final int DATA = 9;
        return row + DATA;
    }
    static boolean port_canvas_pane_visible(int mode) { return mode != 0; }

    // Surface.java.originalPane
    static boolean port_canvas_aero_mode(int mode) { return mode == 1; }
    static boolean port_canvas_solid_mode(int mode) { return mode <= 3; }
    static boolean port_canvas_frost_mode(int mode) { return mode == 3; }
    static boolean port_canvas_glass_mode(int mode) { return mode >= 5; }
    static boolean port_canvas_flat_ink(int op) {
        final int FLAT = 32768;
        return (op & FLAT) != 0;
    }
    static int port_canvas_border(int at) {
        final int BORDER = 9;
        return at + BORDER;
    }

    // Surface.java.clock
    static int port_canvas_clock_y(int row) {
        final int CY = 6;
        return row + CY;
    }
    static boolean port_canvas_digital_mode(int mode) { return mode == -1; }

    // Shared buffer offsets
    static int port_offset_19(int index) { return index + 19; }
    static int port_offset_20(int index) { return index + 20; }

    // Surface.java.clock
    static boolean port_canvas_bitmap_mode(int mode) { return mode >= 3; }

    // Shared buffer offsets
    static int port_offset_11(int index) { return index + 11; }

    // Surface.java.clock
    static boolean port_canvas_face_more(int i, int mode) { return i < mode; }
    static boolean port_canvas_face_rect(int i) { return i != 1; }
    static int port_canvas_face_angle(int i) {
        final int META = 6112;
        return META + 13 + i;
    }

    // Shared buffer offsets
    static int port_offset_12(int index) { return index + 12; }

    // Surface.java.clock
    static boolean port_canvas_hand_more(int i, int hands) { return i < hands; }
    static int port_canvas_hand_angle(int i) {
        final int META = 6112;
        return META + 10 + i;
    }
    static boolean port_canvas_hand_tail(int i) { return i == 2; }

    // Surface.java.clockIcon
    static float port_canvas_icon_center_x(float x, float w) { return x + w / 2; }
    static int port_scene_icon_hour(int tick) {
        final int HOUR = 0;
        return tick + HOUR;
    }
    static int port_scene_icon_minute(int tick) {
        final int SWEEP_MINUTE = 3;
        return tick + SWEEP_MINUTE;
    }
    static int port_scene_icon_second(int tick) {
        final int SECOND = 4;
        return tick + SECOND;
    }

    // Surface.java.monthCell
    static int port_canvas_cell_offset(int cell) {
        final int MONTH_STRIDE = 3;
        return cell * MONTH_STRIDE;
    }

    // Surface.java.buildMonth
    static boolean port_canvas_heading(int i) { return i < 7; }
    static boolean port_canvas_cell_more(int i, int count) { return i < count; }
    static int port_canvas_day_number(int i) { return i - 6; }

    // Surface.java.caption
    static int port_canvas_caption_x(int row) {
        final int LABEL_X = 7;
        return row + LABEL_X;
    }
    static int port_canvas_caption_y(int row) {
        final int LABEL_Y = 8;
        return row + LABEL_Y;
    }

    // Surface.java.folderUnit
    static float port_canvas_folder_unit(float folderScale, float width) { return folderScale * width; }

    // Shared buffer offsets
    static int port_offset_23(int index) { return index + 23; }

    // Surface.java.drawApp
    static int port_canvas_app_data(int row) {
        final int DATA = 9;
        return row + DATA;
    }
    static int port_canvas_app_opacity(int at) {
        final int OPACITY = 13;
        return at + OPACITY;
    }

    // Shared buffer offsets
    static int port_offset_24(int index) { return index + 24; }
    static int port_offset_25(int index) { return index + 25; }
    static int port_offset_26(int index) { return index + 26; }
    static int port_offset_27(int index) { return index + 27; }
    static int port_offset_28(int index) { return index + 28; }

    // Surface.java.drawApp
    static int port_canvas_miniature_size(int at) {
        final int TILE = 12;
        return at + TILE;
    }
    static int port_canvas_miniature_x(int at, int k) {
        final int FOLDER_COLUMNS = 4;
        return at + FOLDER_COLUMNS + k % 3;
    }
    static int port_canvas_miniature_y(int at, int k) {
        final int FOLDER_ROWS = 7;
        return at + FOLDER_ROWS + k / 3;
    }

    // Surface.java.drawGlass
    static boolean port_canvas_no_split(int offset) { return offset == 0; }
    static int port_canvas_shift_crop(int offset) { return -offset; }

    // Shared buffer offsets
    static int port_offset_29(int index) { return index + 29; }

    // Surface.java.widget
    static int port_canvas_plate_data(int row) {
        final int DATA = 9;
        return row + DATA;
    }
    static boolean port_scene_plate_border(boolean replay, float border) { return !replay && border > 0; }
    static boolean port_canvas_clock_mode(int mode) { return mode != 0; }

    // Surface.java.drawTile
    static int port_scene_tile_alpha(float alpha) {
        final int OPAQUE = 3211263;
        return alpha == 1 ? OPAQUE : (int)(255 * alpha) | Math.round(255 * alpha) << 8 | Math.round(48 * alpha) << 16;
    }

    // Surface.java.tile
    static float port_canvas_tile_right(float x, float w) { return x + w; }
    static float port_canvas_tile_bottom(float y, float w) { return y + w; }
    static int port_scene_tick_offset(int tick) {
        final int ANGLES = 5;
        return tick * ANGLES;
    }

    // Surface.java.onDraw
    static int port_scene_primitive_data(int row) {
        final int DATA = 9;
        return row + DATA;
    }
    static boolean port_canvas_focused(int op) {
        final int FOCUS = 32;
        return (op & FOCUS) != 0;
    }
    static int port_canvas_focus_rx(int at) {
        final int SPOT_X = 10;
        return at + SPOT_X;
    }
    static int port_canvas_focus_ry(int at) {
        final int SPOT_Y = 11;
        return at + SPOT_Y;
    }
    static int port_canvas_focus_cx(int row) {
        final int CX = 5;
        return row + CX;
    }
    static int port_canvas_focus_cy(int row) {
        final int CY = 6;
        return row + CY;
    }

    // Shared buffer offsets
    static int port_offset_30(int index) { return index + 30; }
    static int port_offset_31(int index) { return index + 31; }

    // Surface.java.onDraw
    static boolean port_scene_page_rotate(int transform) { return transform == 1; }
    static boolean port_scene_page_flip(int transform) { return transform == 2; }
    static boolean port_scene_page_scale(int transform) { return transform == 3; }
    static int port_scene_dot_x(int row) {
        final int CX = 5;
        return row + CX;
    }
    static int port_scene_dot_y(int row) {
        final int CY = 6;
        return row + CY;
    }

    // Textures.java.get
    static boolean port_coats_missing_tile(int type) { return type <= 0; }

    // Textures.java.result
    static boolean port_coats_oversized_texture(int dim) { return dim > 32768; }

    // Weather.java.listCities
    static int port_weather_city_value_capacity(int n) {
        final int INPUTS = 166;
        return n * INPUTS;
    }
    static int port_weather_city_time_capacity(int n) {
        final int TIMES = 34;
        return n * TIMES;
    }

    // Weather.java.render
    static boolean port_weather_bind_hour_row(int hourIndex) {
        final int HOURS = 24;
        return hourIndex < HOURS;
    }
    static boolean port_weather_bind_day_row(int dayIndex) {
        final int DAYS = 10;
        return dayIndex < DAYS;
    }

    // Welcome.java.state
    static int port_guide_row_offset(int page, int WORDS, int field) { return page * WORDS + field; }

    // Welcome.java.onBackPressed
    static boolean port_guide_can_return(int previous) { return previous >= 0; }

    // Welcome.java.<init>
    static boolean port_guide_at_end(int target) { return target < 0; }

    // Welcome.java.select
    static boolean port_guide_shows_controls(int flags) {
        final int CONTROLS = 1;
        return (flags & CONTROLS) != 0;
    }
    static boolean port_guide_default_home_note(int flags) {
        final int HOME_NOTE = 2;
        return (flags & HOME_NOTE) != 0;
    }
    static boolean port_guide_action_visible(int flags) {
        final int ACTION = 4;
        return (flags & ACTION) != 0;
    }
    static int port_guide_rail_slot(int i) {
        final int RAIL = 5;
        return RAIL + i;
    }

    // WidgetEditor.java.save
    static boolean port_hosted_save_unchanged(int changed) { return changed == 0; }
    static boolean port_hosted_save_slot(int changed, int i) { return (changed & (1 << i)) != 0; }

    // WidgetSlots.java.verticalDrag
    static boolean port_widget_vertical_drag(float dy, int slop, float dx) {
        return Math.abs(dy) >= Math.max(slop, Math.abs(dx));
    }

    // WidgetSlots.java.change
    static boolean port_hosted_move_row(int actions) {
        final int EDIT = 1;
        return (actions & EDIT) != 0;
    }
    static boolean port_hosted_show_row(int actions) {
        final int SHOW = 2;
        return (actions & SHOW) != 0;
    }
    static int port_hosted_enable_bit(int index) { return 1 << index; }
    static boolean port_hosted_change_photo(int actions) {
        final int CHANGE_PHOTO = 4;
        return (actions & CHANGE_PHOTO) != 0;
    }
    static boolean port_hosted_configure_row(int actions) {
        final int SETTINGS = 8;
        return (actions & SETTINGS) != 0;
    }
    static boolean port_hosted_restore_row(int actions) {
        final int RESTORE = 16;
        return (actions & RESTORE) != 0;
    }
    static boolean port_hosted_remove_row(int actions) {
        final int EDIT = 1;
        return (actions & EDIT) != 0;
    }

    // WidgetSlots.java.slotTitle
    static boolean port_hosted_title_empty(int actions) {
        final int EMPTY = 32;
        return (actions & EMPTY) != 0;
    }
    static boolean port_hosted_title_hidden(int actions) {
        final int EDIT = 1;
        return (actions & EDIT) == 0;
    }

    // WidgetSlots.java.publishSize
    static int port_hosted_width_address(int index) { return index * 8; }
    static int port_hosted_height_address(int index) { return index * 8 + 4; }

    // WidgetSlots.java.finish
    static boolean port_hosted_hide_slot(int dirty) { return (dirty & 65535) == 0; }
    static int port_hosted_operand_base(int i) { return i == 0 ? 28 : 104; }
    static int port_hosted_setters(int dirty) { return dirty & 32767; }
    static boolean port_hosted_has_setters(int ops) { return ops != 0; }
    static int port_hosted_setter_predecessor(int ops) { return ops - 1; }
    static int port_hosted_operand_address(int base, int op) { return base + 4 * op; }

    // ZeroPage.java.dispatch
    static boolean port_feed_dispatch_more(int remaining) { return remaining != 0; }
    static int port_feed_dispatch_command(int remaining) { return remaining & 15; }
    static boolean port_feed_dispatch_handled(int ops) { return ops != 0; }

    // ZeroPage.java.render
    static boolean port_feed_render_animated(int effects) {
        final int FADE_IN = 128;
        return (effects & FADE_IN) != 0;
    }
    static boolean port_feed_render_new_line(int effects) {
        final int WRAP = 256;
        return (effects & WRAP) != 0;
    }
    static boolean port_feed_clock_alarms(int target) {
        final int ALARMS = -1;
        return target == ALARMS;
    }
    static boolean port_feed_clock_search(int target) {
        final int SEARCH = -2;
        return target == SEARCH;
    }
    static boolean port_feed_render_add(int effects) {
        final int EMPTY = 512;
        return (effects & EMPTY) != 0;
    }

    // ZeroPage.java.widget
    static int port_feed_remove_event(boolean isClock) {
        final int CLEAR_CLOCK = 9;
        final int CLEAR_APPS = 8;
        return isClock ? CLEAR_CLOCK : CLEAR_APPS;
    }

    // ZeroPage.java.suggestions
    static boolean port_feed_search_suggestion(int count) { return count == 0; }

    // Workspace.java.javaInput
    static boolean port_legacy_input_library(int state) {
        final int LIBRARY = 1;
        return (state & LIBRARY) != 0;
    }
    static boolean port_legacy_input_text(int action) {
        final int TEXT = -6;
        return action == TEXT;
    }
    static int port_legacy_text_command(int state) {
        final int RESETTING = 16;
        final int SHOW = 8;
        final int VERTICAL = 16;
        return (state & RESETTING) != 0 ? 0 : SHOW | VERTICAL;
    }
    static boolean port_legacy_input_open_search(int action, boolean library) {
        final int CENTER = -3;
        return action == CENTER && !library;
    }
    static boolean port_legacy_input_unhandled_back(int action, int first, int state) {
        final int BACK = -4;
        final int LIBRARY = 1;
        final int TYPED = 8;
        final int FOCUSED = 4;
        return action == BACK && first == 0 && (state & (LIBRARY | TYPED | FOCUSED)) == 0;
    }
    static boolean port_legacy_input_home(int action) {
        final int HOME = -5;
        final int BACK = -4;
        final int CENTER = -3;
        return action == HOME || action == BACK || action == CENTER;
    }
    static int port_legacy_home_command(boolean library, int state) {
        final int SHOW = 8;
        final int FOCUS_HOME = 512;
        final int HIDE_IME = 64;
        final int TYPED = 8;
        final int CLEAR_TEXT = 128;
        final int FOCUSED = 4;
        final int CLEAR_FOCUS = 256;
        return SHOW | FOCUS_HOME | (library ? HIDE_IME : 0) | ((state & TYPED) != 0 ? CLEAR_TEXT : 0) | ((state & FOCUSED) != 0 ? CLEAR_FOCUS : 0);
    }
    static boolean port_legacy_input_pointer(int action) {
        final int PREV = -1;
        final int NEXT = -2;
        return action != PREV && action != NEXT;
    }
    static boolean port_legacy_input_cancelled(int state) {
        final int CANCELLED = 2;
        return (state & CANCELLED) != 0;
    }
    static boolean port_legacy_no_swipe(boolean swipe, boolean up) { return !swipe && !up; }
    static int port_legacy_swipe_library(int flags) {
        final int VERTICAL = 16;
        return flags | VERTICAL;
    }
    static int port_legacy_turn_offset(int action, int first, int size) {
        final int NEXT = -2;
        return action == NEXT ? first + size : first - size;
    }

    // Workspace.java.javaGeometry
    static boolean port_legacy_auto_columns(int requested) { return requested == 0; }
    static int port_legacy_grid_capacity(int rows, int columns) { return rows * columns; }
    static int port_legacy_cell_space(int height, int side) { return height - side; }

    // Workspace.java.javaLayout
    static int port_legacy_stage_layout(int state) {
        final int STAGE = 16;
        return state | STAGE;
    }

    // Workspace.java.javaFrame
    static boolean port_legacy_frame_library(int state) {
        final int LIBRARY = 1;
        return (state & LIBRARY) != 0;
    }
    static boolean port_legacy_frame_empty(int count) { return count == 0; }
    static int port_legacy_last_row(int count) { return count - 1; }
    static int port_legacy_last_page(int total) { return total - 1; }
    static int port_legacy_page_number(int current) { return current + 1; }
    static boolean port_legacy_has_previous(int current) { return current > 0; }
    static int port_legacy_row_height(boolean vertical, int libraryHeight, int height) {
        return vertical ? libraryHeight : height;
    }
    static int port_legacy_row_top(boolean vertical, int libraryTop, int top) {
        return vertical ? libraryTop : top;
    }
    static int port_legacy_label_shadow(boolean labels, int shadow) { return labels ? shadow : 0; }
    static int port_legacy_label_shade(boolean labels) { return labels ? -1728053248 : 0; }
    static boolean port_legacy_original_hint(int palette) { return palette == 0; }
    static int port_legacy_glass_top(int palette) { return palette == 0 ? 1429034619 : 1157627903; }
    static boolean port_legacy_original_glass_bottom(int palette) { return palette == 0; }
    static int port_legacy_baked_backdrop(int palette) { return palette == 0 ? 1 : 0; }
    static int port_legacy_scroll_enabled(boolean vertical) { return vertical ? 1 : 0; }

    // Workspace.java.javaStyle
    static boolean port_legacy_style_toggle(int action) { return action == 3; }
    static int port_legacy_toggle_labels(boolean names) { return names ? 0 : 1; }
    static boolean port_legacy_style_reset(int action) { return action == 4; }
    static boolean port_legacy_style_missing_choice(int choice) { return choice < 0; }
    static boolean port_legacy_style_palette_limit(int action) { return action == 0; }
    static boolean port_legacy_style_palette(int action) { return action == 0; }
    static boolean port_legacy_style_columns(int action) { return action == 1; }
    static int port_legacy_style_column_value(int choice) { return choice == 0 ? 0 : choice + 2; }
    static int port_legacy_style_scale(int action, int choice) {
        return action == 2 ? 80 + choice * 10 : -1;
    }

    // Workspace.java.javaPixels
    static int port_legacy_pixel_slot(int i) {
        final int GAP = 8;
        return GAP + i;
    }

    // Workspace.java.javaAttach
    static int port_legacy_enable_animation(boolean animate) { return animate ? 1 : 0; }
    static int port_legacy_attach_edge(int sizes) { return (sizes >> 8) & 255; }

    // Workspace.java.original
    static int port_legacy_original_index(int word) { return word & 65535; }

    // Workspace.java.index
    static boolean port_legacy_projection_outside(int i, int count) { return i < 0 || i >= count; }
    static boolean port_legacy_projection_desktop(boolean search) { return !search; }
    static int port_legacy_projection_slot(int i) { return 5 + i; }

    // Workspace.java.search
    static boolean port_legacy_search_failed(int n) { return n < 0; }

    // Workspace.java.editKeys
    static boolean port_legacy_check_dock_space(boolean remove) { return !remove; }
    static boolean port_legacy_add_pin(boolean remove) { return !remove; }
    static int port_legacy_pin_feedback(boolean library, boolean remove) {
        final int REVEAL_DOCK = 32;
        final int UNPINNED = 24;
        final int PINNED = 16;
        return !library ? REVEAL_DOCK : remove ? UNPINNED : PINNED;
    }

    // Workspace.java.toggle
    static boolean port_legacy_has_pin_target(int target) { return target >= 0; }
    static boolean port_legacy_remove_target(int target) { return target >= 0; }
    static boolean port_legacy_pin_rejected(int feedback) { return feedback < 0; }
    static boolean port_legacy_dock_full(int feedback) {
        final int DOCK_FULL = 8;
        return feedback == DOCK_FULL;
    }

    // Workspace.java.showPins
    static boolean port_legacy_more_pins(int i, int count) { return i < count; }

    // Workspace.java.getItem
    static int port_legacy_adapter_row(int first, int i) { return first + i; }

    // Coating.java.prepare
    static boolean port_glasscfg_line_overlay(int layers) {
        final int LINES_LAYER = 4;
        return (layers & LINES_LAYER) != 0;
    }

    // ControlSettings.java.<init>
    static boolean port_cc_directional_mark(int index) { return index < 2; }
    static int port_cc_arrow_ink_index(int index) {
        final int ARROWS = 25;
        return ARROWS + index;
    }

    // Customize.java.transact
    static boolean port_style_marks_history(boolean continuing, int op) {
        final int PLAN = 14;
        final int UNDO = 15;
        final int REDO = 16;
        return !continuing && op != PLAN && op != UNDO && op != REDO;
    }

    // Gallery.java.<init>
    static int port_apps_name_field_count(int rows) { return rows * 2; }

    // Gallery.java.name
    static boolean port_apps_first_name_field(int at) { return at == 0; }
    static int port_apps_previous_name_field(int at) { return at - 1; }
    static int port_apps_previous_filename(int at) { return at - 2; }

    // Home.java.toggle
    static boolean port_desk_clear_recents(boolean value) { return !value; }
    static boolean port_desk_clear_suggestions(boolean value) { return !value; }

    // LibraryShelf.java.dispatchTouchEvent
    static int port_listing_edge_operation(int plan) { return plan & 255; }
    static boolean port_listing_start_rebound(int op) {
        final int SPRING = 6;
        return op >= SPRING;
    }
    static boolean port_listing_update_preview(int plan) {
        final int PREVIEW = 256;
        return plan >= PREVIEW;
    }

    // LockPanel.java.display
    static boolean port_lockscreen_filter_matches(boolean required, boolean locked) {
        return required == locked;
    }

    // SettingsPreview.java.layoutGrid
    static int port_style_grid_words(int shape) { return shape & 65535; }
    static int port_style_grid_shape(int shape) { return shape >>> 16; }

    // SettingsPreview.java.onSizeChanged
    static boolean port_style_grid_measured(int w, int height) { return w > 0 && height > 0; }

    // Surface.java.monthCell
    static boolean port_draw_month_highlight(float radius) { return radius > 0; }
    static boolean port_draw_month_day(int cell) { return cell >= 7; }

    // Surface.java.onDraw
    static boolean port_main_invalid_commands(int commandCount) { return commandCount < 0; }

    // WidgetEditor.java.edit
    static boolean port_tiles_toolbar_idle(int pointer) { return pointer < 0; }

    // WidgetEditor.java.onTouchEvent
    static boolean port_tiles_missed_slot(int slot) { return slot < 0; }
    static boolean port_tiles_changed_selection(int selected, int slot) { return selected != slot; }
    static boolean port_tiles_without_pointer(int pointer) { return pointer < 0; }
    static boolean port_tiles_lost_pointer_index(int index) { return index < 0; }

    // WidgetSlots.java.confirmRemoval
    static int port_tiles_visibility_bit(int index) { return 1 << index; }
    static int port_tiles_clear_visibility(int bit) { return ~bit; }

    // WidgetSlots.java.replace
    static int port_tiles_other_slot(int index) { return 1 - index; }
}
