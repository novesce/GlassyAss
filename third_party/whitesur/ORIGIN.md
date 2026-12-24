# WhiteSur icon theme

[Vince Liuice and contributors](https://github.com/vinceliuice/WhiteSur-icon-theme/tree/73d8040da51a9ed74e47c7366e7e9ff437601a5c) publish WhiteSur under the GNU General Public License, version 3. See AUTHORS and COPYING. Brand names and marks belong to their respective owners.

GlassyAss packaged this selection on 2026-12-24. `source.zip` contains 1,446 unmodified SVGs from `src/apps/scalable`, the 90 SVGs from `alternative/apps/scalable` with `-alternative` appended to their names, and `input-dialpad.svg` from `src/devices/scalable`. Upstream aliases point at the same artwork.

`apps.zip` contains our 192 px WebP conversions for Android. Two additional images omit the digits from `calendar.svg` and the hands from `preferences-system-time.svg` so GlassyAss can draw the local date and time. The APK includes the WebPs, notices and license. The corresponding SVGs and conversion tools are in the [GlassyAss source tree](https://github.com/novesce/GlassyAss/tree/main/third_party/whitesur).

Run `python3 tools/whitesur.py` in the project root to rebuild the images from the bundled source with GCC, pkg-config, librsvg and libwebp. Pass `--source /path/to/pinned/WhiteSur-icon-theme` to refresh the source archive. Regular builds use the checked-in conversions and require no network access to the theme. The package mappings are in `native/whitesur.c`.
