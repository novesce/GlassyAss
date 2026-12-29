// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stddef.h>

struct theme_asset {
    const char *key, *path;
    bool split;
};

struct theme_pack {
    const char *id, *title, *kind;
    const struct theme_asset *assets;
    size_t count;
};

extern const struct theme_pack theme_packs[];
extern const size_t theme_pack_count;
const char *theme_filename(const struct theme_asset *asset);

struct theme_pin {
    const char *id, *sha256;
    unsigned bytes;
};
const struct theme_pin *theme_pack_pin(size_t index);
