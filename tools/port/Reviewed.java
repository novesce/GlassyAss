// SPDX-License-Identifier: GPL-3.0-only
// Frozen Android arithmetic from 685aa78. Host tests only.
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
    static boolean port_customize_has_row(int start, int size) { return start < size; }
    static int port_customize_used(int count, int size, int start) { return Math.min(count, size - start); }
    static boolean port_customize_valid(int i, int used) { return i < used; }
    static int port_customize_index(int start, int i) { return start + i; }
    static boolean port_customize_has_gap(int used, int count) { return used < count; }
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

    // WidgetSlots.java.<init>
    static int port_widget_filter_words(int count) { return count + 2 * ((count + 31) / 32); }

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
}
