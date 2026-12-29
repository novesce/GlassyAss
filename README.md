# GlassyAss

[![Android on Azure Linux](https://github.com/novesce/GlassyAss/actions/workflows/android.yml/badge.svg)](https://github.com/novesce/GlassyAss/actions/workflows/android.yml)

An Android home screen with a GNU23 layout, gesture and glass engine.
See the [interface audit](docs/ui-audit.md) for tested layouts and remaining gaps.

GlassyAss was inspired by **Super Launcher OS** and its approach to bringing
an iOS-like experience to Android. Our goal is to explore that experience
through open-source software, native GNU23 engineering, and efficient rendering.

The main **GlassyAss.apk** supports Android 8 or newer on all four
[Android NDK ABIs](https://developer.android.com/ndk/guides/abis). One APK
includes ARMv7, ARM64, 32-bit x86 and x86-64. For older ARMv5TE and ARMv6
phones use **GlassyAss-Legacy.apk**. The main app’s package
is `org.glassyass.launcher`. Open it as an app to try it. To make it Home, open
the launcher settings tile and choose **Select Default Launcher**. Select
**GlassyAss** and confirm in Android. If the device opens its own chooser,
use **Settings → Apps → Default apps → Home app**. Press Home from another
app to check the selection. Choose your previous Home app there to switch back.

### Two ways to use Legacy

- **GlassyAss.apk** includes both Home layouts. Auto picks Legacy on the
  smallest devices. To try it yourself, open **Themes → Use Legacy Home**.
  Swipe up and tap **Regular Home** to restore your regular layout. On a
  phone where Auto picked Legacy, this selects Fast so the choice sticks.
  Select **Auto** to resume hardware detection. Legacy respects your app
  locks, private apps and icon pack toggle. Its dock pins are independent.
- **GlassyAss-Legacy.apk** is the smaller, standalone download. It runs
  only the lightweight layout and rounds your phone's own icons. It has
  its own app ID, preferences and manual updates. It doesn't include the
  regular launcher's icon packs, app locks, widgets, live effects, Mini
  Apps or updater. The minimum is Android 1.0 (API 1), the target is API
  36 and there is no maximum Android version.

Swipe sideways to change Home pages. Swipe up for the vertically scrolling
app list or tap **Search** to type. Hold an app to pin it to the bottom
dock and hold a pin to remove it. The dock holds four apps. Typical phone
screens fit four columns, with rows adjusted to the available height.
The GNU23 renderer bakes the wallpaper and glass dock at build time. The
phone loads icons in the background and limits its cache by heap size.
Android 1.0 and 1.1 use a Java fallback for the native layout calculations.

On Android 5 and newer, Legacy can use short search and pin transitions
and ask Android to open apps from the icon. It requires an accelerated
window, at least two processors, over 1 GiB of RAM and a heap class of
at least 96 MiB. Low-RAM devices, battery saver and disabled Android
animations keep the simple path. The system controls the final app transition.

To build the unsigned standalone APK run `bash legacy/build.sh`
with the same toolchain and classic `aapt` from Build Tools 35.0.1. Set
`LEGACY_ANDROID_JAR` to an Android 1.0 SDK jar to check the API surface.

On either Legacy Home, swipe up and tap **Style** next to search. Choose a
palette, columns, icon size and whether Home shows names. The smaller
renderer keeps its own preferences and always shows names in search.

## Customize regular Home

Open **Settings → Customize** or hold a blank spot and choose **Edit →
Customize**. Tap **•••** to jump to any section. Try a look, press and hold
**Hold to compare**, then choose **Apply** or **Cancel**. The preview samples
your wallpaper and icons. Refraction, live widgets and motion can look
different on Home. Use Undo and Redo while editing.

- **Looks** has seven starting points. Save up to eight named drafts
  locally. A saved look includes the editor's colors, finishes, widget
  styling, icons, swipe actions and motion choices. Your app layout,
  installed widgets, wallpaper image, rendering mode and optics stay separate.
  Use **Import look** or **Export look** to share a GA1 text file. You can
  preview just the colors, materials, icons and labels, widget style or motion
  from an imported or saved look. The file contains settings only. It does
  not embed personal images, font files or icon packs.
- **Surfaces** starts with **All surfaces**. Use the selector to change the
  dock, search, folders, App Library, Control Center, menus or either widget
  independently. **Use All surfaces again** reconnects an override.
  **Original** preserves your existing rendering. **Tinted glass** adds
  color and texture over it. Choose **Clay** for a raised edge, or try
  gradients, gloss, metal, pearl, patterns, an outline or a bare surface.
  **Quick finishes** previews six combinations of color, relief and texture.
  **Copy finish** applies the same treatment to the surfaces you select.
- **Texture** offers 13 built-in patterns and up to eight local images.
  Pick an image up to 12 MiB. GlassyAss stores a private copy up to 192
  pixels on its long side. Importing adds it to the collection immediately.
  Hold a thumbnail to delete it from every look. You can adjust the image
  tint, tile size, angle and texture strength.
- **Colors** lets you match accents in one step or change individual colors.
  Tap a color to use swatches, sliders or a six-digit hex value. Choose
  **Reset** in the picker to restore the default for just that color.
- **Widgets** lets you change the built-in clock and calendar. Hold a
  widget and choose **Customize widget** to go straight to its slot.
  Photo and installed widgets get a customizable frame. Other apps control
  what appears inside their widgets.
- **Icons** controls icon size, color filters, label weight, size and shadow.
  **Icon Packs** reads matching icons from compatible installed Android packs.
  A custom image for an individual app takes priority. **Fonts** previews
  and imports up to eight private TTF or OTF files of up to 12 MiB each.
  Select **GNU Free Modern Sans** to return to bundled FreeSans.
  **Swipes** assigns vertical Home gestures and page transitions.
  **More** opens the other settings pages, including grid and optics.

## Using the launcher

Phones start in portrait. Tablets follow Android’s rotation preference by
default. **Settings → General → Allow landscape** changes this for Home, Mini
Apps and the welcome guide. Your saved choice takes precedence. Android can
override app orientation on large screens.

On a tablet, the regular launcher uses a centered bottom dock and fits the
Home grid to both dimensions. The two default widgets each span 2 × 2 cells.
A fresh layout pins up to eight apps. There is room for up to ten pins on wide
screens. Up to three suggestions fill spare places beside the pins when
suggestions are enabled. The last button opens App Library. Existing pinned
apps keep their order. Settings opens in two panes when space permits.

**Settings → General → Duo layout** switches between a single phone page
with a four-place side dock on the cover and paired pages on a wide inner
screen. This layout comes on by default when Android reports a hinge-angle
sensor. Turn it off for a flip phone or turn it on if your book-style
foldable lacks the sensor. Screen size and insets determine whether both
pages fit. The layout assumes a central fold.

Open the first spread to scroll **Today** beside Home. Hold any Today card
to replace it with another built-in widget. Your two Home widget slots
remain independent. Later spreads show two pages of apps in reading order.
This arrangement follows [Apple’s iPhone Duo overview](https://www.apple.com/newsroom/2026/09/apple-unveils-iphone-duo/).
Android controls the system bars and window manager.

- The regular launcher starts with a language picker and **Welcome Guide**.
  Preview Auto Arrange, wallpaper, icon size and Flexible Text Size. Continue
  to apply the current page, or skip it to keep your settings. After optional
  Control Center setup, preview Liquid Glass on the dock. Choose a style,
  intensity and app icon rims. These settings apply in Full rendering mode.
  If GlassyAss is not your default, the last page offers **Set as default**
  and **Not now**. Android confirms the change. To replay the guide, open
  **Settings Launcher → Welcome Guide**. Upgrades keep your layout.
- **Settings Launcher → Flexible Text Size** previews separate text (80–115%)
  and icon (80–120%) sliders. Leave the switch on to fit Home labels to the
  space under each icon, or turn it off to use a fixed base size where space
  allows. The text slider also scales labels in folders and App Library.
  Changes save on release. **Reset** returns both sliders to 100%.
- **Settings Launcher → Language** switches between 21 languages for setup,
  main Settings navigation, launcher shortcuts and library and icon controls.
  Some advanced pages and Mini Apps still use English. The choice is local to
  GlassyAss. A separate Control Center language choice takes precedence.
- **Settings Launcher → App Library → Layout & categories** changes category
  names, visibility and order. Choose automatic sizing or one to four columns
  and set icon size independently of Home. Hiding a card keeps its apps
  searchable. Reset restores the default view and keeps custom groups.
- Returning from another app keeps your Home page or open App Library.
  Press Home again while the launcher is visible to return to the first page.

- Swipe down in the middle of Home or tap **Search** above the dock. The capsule shows dots while
  paging and returns to Search after about two seconds. A vertical swipe up
  from Home has no default action. Swipe right from the first page for
  widgets, or swipe left past the last page for App Library.
  Pull down at the top of the grouped library or tap its search field for the
  alphabetical list. Tap the small preview icons to open a group.
  On supported devices the **Scan QR code** button opens the installed
  scanner. GlassyAss does not need camera access.
- Tapping an app expands its icon in the launcher window. Home, the dock,
  folders, App Library and search use the bounds recorded before the view
  closes. The artwork expands and fades into a rounded launch surface.
  GlassyAss requests that Android skip the additional transition.
  Turn off **App Animations** or enable **Reduce motion** to skip the zoom.
  Android controls splash screens, returning tasks and system transitions.
- Hold a blank area to enter edit mode. Tap **−** on an app to remove its
  Home shortcut or request an uninstall. Android confirms uninstall requests.
  System apps and launcher shortcuts offer Home removal only. Select **Done**
  to stop editing. Tap **−** on either widget to release its cells.
- In edit mode, drag an icon into the dock. A gap previews its new
  position. Drag a pin along the dock to reorder it or onto a vacant
  Home cell to unpin it. Dropping an app on a full dock swaps it with
  the highlighted pin. Swipe between icons to change pages.
- **Edit → Add Widget** lists built-in and installed Android widgets. Search by app or
  widget name and choose one of two slots on the first Home page. Android
  may ask you to approve or configure it. Hold a widget, choose **Move or
  resize**, drag its center to move it or drag an edge or corner to resize it.
  Try the size presets or **Swap**, then tap **Done** to keep the arrangement.
  **Cancel** restores the previous layout. Removing an Android widget releases
  its binding. Replacing one in the same slot keeps its position and size.
  Swipe horizontally across a widget to turn pages. Vertical scrolling stays
  with the widget.
- **Settings → Mini Apps** controls each built-in shortcut across Home, App
  Library and search. Use **Hide All** or **Show All** for the whole group.
  To get back with Settings Launcher hidden, hold an empty area on Home
  and choose **Edit → Mini Apps**. Your phone's own apps stay available.
  Enable **Calculator** to keep both calculators. **Gallery** is optional
  and asks for photo access only when you choose to allow it. It browses
  local photos, including just the photos you select on supported devices.
  **Collections** groups photos by folder. Search matches filenames and
  folder names. Use the ••• menu to zoom the grid or manage photo access.
  Tap a thumbnail to expand it, swipe sideways for the next photo or
  double-tap to zoom. At normal zoom, swipe down to return to the grid.
  To include backed-up images, choose **••• → Google Photos… → Choose photos**.
  On supported devices, [enable Google Photos in the Android photo picker](https://support.google.com/photos/answer/14442861?hl=en).
  You can select up to 50 images at a time. Go back to **Google Photos…**
  to reopen the selection or replace it. **Device library** switches back
  to local images. **Disconnect selected photos** forgets the selection
  without deleting images. The [system picker](https://developer.android.com/training/data-storage/shared/photopicker)
  handles account access. Providers can limit access to the current session.
  Older devices fall back to the document picker. There is no automatic sync.
  Calculator highlights the pending operator. Tap a History entry to
  bring back the calculation. Both Mini Apps respect reduced motion.
- Open a Mini App from its icon, then press **Recents** (III on Samsung)
  to switch back to it. Each shortcut, including Settings Launcher, has
  its own task. Home stays out of the switcher. App Lock protects its
  preview and asks for authentication again when required.
- **Weather** lets you search for a city, select a result and switch
  between Celsius and Fahrenheit. Search terms and the chosen city's
  coordinates go to [Open-Meteo](https://open-meteo.com/). It uses no
  GPS permission. The last eight cities and their forecasts stay on the
  device. A saved forecast opens immediately and refreshes after 15 minutes
  when reopened. Scroll down for a compact summary, or swipe the hourly
  forecast sideways. Changing units keeps both scroll positions.
  Tap **Cities** and the minus beside a city to remove it.
  Forecasts use [Open-Meteo data](https://open-meteo.com/en/docs) and
  place names from [GeoNames](https://www.geonames.org/) via
  [geocoding](https://open-meteo.com/en/docs/geocoding-api), formatted
  for display under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).
  The [public endpoints](https://open-meteo.com/en/terms) are for
  noncommercial use.
- The default adaptive icon pack and live clock are downloaded automatically on
  first launch from [GlassyAss-icons](https://github.com/novesce/GlassyAss-icons)
  and verified against a pinned SHA-256 checksum. **Settings Launcher → Change
  App Icon** also accepts your own pictures from Photos or Files. Drag to
  position, slide to zoom, and choose Fit or Fill. Save keeps a cropped PNG
  in private app storage, so you can move the original file. Animated images
  use a still frame. Format support depends on Android and the file provider.
  SVG and SVGZ imports use the system WebView with network and scripts off
  and are limited to 1 MiB uncompressed. **Reset** restores automatic matching. Turn **Original icon pack** off under
  **Homescreen Style** to use Android's original artwork. Your individual
  choices are kept for next time.
- **Themes → Optional themes & icons** offers individual downloads and ZIP
  imports from [GlassyAss-icons](https://github.com/novesce/GlassyAss-icons/releases/tag/optional-v1).
  Choose a pack to preview it before applying anything. **Gold glass** maps the
  four welcome tiles to Camera, Messages, Music and Weather. **Icon style
  presets** includes Crystal and Glossy Icon for a wider range of apps.
  **Change icon → Downloaded icons** lets you pick a single tile, including
  artwork with no matching app on your phone. A single assignment is copied
  into your personal icons and survives removing the downloaded pack.
  **Current choices** lets you undo a set, a finish or a wallpaper separately.
- Hold an icon for 300 ms to see its shortcut menu. Release to choose a
  command, or keep moving past 16 dp to start dragging. Drop it on the center of
  another Home icon to make a folder. Drop near the edge of the destination
  cell to swap, or pause there for 650 ms to preview an insertion. Hold near
  the screen edge to change pages. Inside a folder, swipe sideways for more
  apps or drag an icon to reorder. Tap the folder title to rename it, or
  hold the title for membership options. In edit mode, open a folder and
  tap the minus badge on a member to review its removal options.
- **Settings → Screen Grid** previews row count, columns and vertical position
  using the same layout and hit geometry as Home. Reducing capacity moves
  excess icons to later pages after confirmation. **Appearance** supports
  light, dark, system and scheduled changes. Other settings include wallpaper,
  icon size, app names, widget slots, automatic placement, search suggestions
  and five page effects.
  Restoring the layout replaces the manual order after confirmation. The
  launcher settings tile and Android's Settings app are separate.
- Go to **Themes → Wallpaper** or hold an empty space on Home and choose
  **Edit → Edit Wallpaper**. **Use system wallpaper** follows Android's
  current Home background, including live wallpapers. On Samsung, open
  **Samsung wallpapers** to choose a phone wallpaper, then select **Use
  system wallpaper** if GlassyAss is still showing a local image. The system
  draws this background behind the window. GlassyAss uses translucent
  surfaces when it can't sample the underlying image for refraction.
- **Reapply wallpaper** (or **Last GlassyAss wallpaper** when following
  Android) opens a preview. Choose **GlassyAss only** to leave your phone
  wallpapers alone. **Home screen**, **Lock screen** and **Home and lock
  screens** each ask for confirmation. Setting Home also selects the image
  in GlassyAss. Setting just the lock screen leaves Home alone. This works
  with saved photos, built-in backgrounds and installed theme wallpapers.
- **Settings → Appearance → Home Screen → Moving wallpaper** follows your
  swipe between Home pages. It starts off. Turning it on slightly enlarges
  the image so you never see the edge. Reduce Motion and a single Home page
  keep the image still. System wallpapers decide how to respond to page offsets.
  Imported photos retain their brightness. For intentional shading use
  **Customize → Colors → Wash strength**. Home labels default to white with a
  centered shadow on bright backgrounds. Custom ink and shadow settings take priority.
- **Settings → Rendering** (also in **Themes**) lets you choose
  **Auto**, **Full**, **Frost**, **Aero** or **Fast**. Auto selects Legacy at
  1 GiB or less of reported RAM, or when RAM is unknown and the heap
  class is at most 32 MiB. Otherwise Auto uses Frutiger Aero for up to
  2 GiB of RAM reported by Linux or an Android heap class up to 64 MiB.
  Other low-RAM devices, phones with one or two configured CPUs and Android
  8–9 devices with up to 3 GiB use classic Frost. All other devices default
  to Full. You can override Auto at any time.
- Fast keeps the regular layout with opaque surfaces and up to 64-pixel
  icon images. Local wallpapers use a single background up to 320 pixels on
  its longer side. This mode skips the glass and blur passes.
- Frost shares one downsampled wallpaper blur. Aero uses a blue-green gloss
  without blur. Both skip live refraction, app icon rims, second-hand updates
  and extra transition effects. They cap the wallpaper texture at 393,216
  pixels, or 131,072 pixels on devices with up to 1 GiB or a heap class up to
  64 MiB. Text, layout and touch geometry stay at screen resolution. Full
  restores your saved glass and motion preferences.
- **Settings → Liquid Glass** previews the dock and lets you adjust intensity,
  refraction, icon rims and glass style. Open **Fine tune** for all 17 sliders
  and the option to reduce glass on controls. **Done** returns to the preview.
  **Save** applies your changes, or **Continue** when using the Welcome Guide.
  **Cancel** discards edits on the current screen. These changes take effect
  in Full mode and leave your rendering mode alone.
- **Themes** also offers recipes and advanced rendering controls.
  **Launcher glass** has its own fixed rim and refraction profile. Choose
  a regular glass style to use your custom optics again.
  **App icon rims** has its own saved switch for each of the two modes.
  Both start on. An explicit off choice survives upgrades. **Reset** enables both.
  The CPU computes a cached wallpaper
  layer, an edge-clamped blur and separate glass surfaces under folders,
  category previews, search fields, menus and floating controls. Android
  Canvas handles final display composition. In Full mode, open folders
  refract a softened copy of Home. Both glass styles keep a thin tint so
  colors behind the panel remain visible. A custom opaque material replaces
  this effect. Choose Original in the folder surface editor to restore it.
- Home has two widget slots. Keep the original clock and calendar, choose a
  photo or Android widget, or try these built-in options.
  - **Analog Clock**, **Digital Clock**, **World Clock** and **Four Clocks**
    use the device clock. Tap a dial in Four Clocks to change its city.
  - **Today**, **Week** and **Month** show dates without calendar access.
    **Upcoming Events** prompts only when you tap it. Granting read access
    displays up to five events in the next seven days on Home.
  - **Weather** and **Weather Forecast** use the city and last saved data
    from Weather. Tap to open the Mini App. **Battery** follows system changes.
  - **App Suggestions** opens suggested apps directly. Resize it to a wide
    tile for up to eight shortcuts. **Themes** opens Customize or Materials.
    **Assistant** uses Android’s assistant and voice search when available.
- Android app shortcuts are available when GlassyAss has permission as the Home app.
- App Lock requests the Android device credential on launches through
  GlassyAss. Other launch paths, notifications, Recents, and other launchers
  remain outside its scope. Game Picks lists installed
  games, and App Picks opens the app library. No remote games, paid packs,
  subscription services or advertisements are included.

## Control Center

Tap the **Control Center** icon for setup, or open **Home Settings →
Control Center → Permissions**. The Home edge is enabled by default unless
you turned it off. It works without granting special permissions. The
settings page also offers a preview, background, screen recorder and shortcut
editor. Drag a shortcut to swap it, tap minus to remove it, and save with
the check mark. All 12 slots respect hidden apps and App Lock.

Swipe down **below the battery** on the upper right of Home. The first row
of icons works too. The status bar opens Android's shade. **Position** changes
the edge, color, dimensions, opacity and vertical position. **Hide Edge**
hides the indicator without disabling the gesture. Turn **Enable Feature**
off to remove the handle on Home and over other apps.

Swipe vertically between the controls, music and connectivity pages, or use
the three icons on the right. Hold brightness or volume to enlarge it.
The media controls send Android media keys by default.

- **Display over other apps** adds a small, touchable edge while Home is in
  the background. The handle takes touches that start in its area. Android
  can hide it on protected screens or stop the launcher process. Return Home
  to restore it. No always-running foreground service is required.
- **Unrestricted battery use** opens Android’s power settings. Leave
  optimization enabled unless the background handle keeps disappearing.
  Some phones also expose an auto-start settings link.
- **Notification access** is optional and grants broad system access.
  GlassyAss uses it for active media sessions while the panel is visible.
  It can display the current song, artist and progress when the player shares
  them. It does not inspect or save notifications. You can revoke access
  from Android settings.
- The flashlight requests camera permission on first use. It uses torch mode.
- Brightness is local to the panel by default. Android's optional **Modify
  system settings** access enables system brightness, timeout and rotation
  changes. The access prompt is available from the display controls.
- Wi-Fi and sync access supply the current tile state. Network changes open
  Android settings. Android can also restrict silent mode.
- **Change Image** uses the Android document picker. The panel keeps its
  own local copy independent of the Home wallpaper.

## First launch and layout

The standard phone dock resolves Phone, Messages, Browser and Play Store.
The layout is based on installed activities, with the preferred app winning
when several match. Missing entries are filled from unused launcher activities.
Google and Games folders require at least two matching apps. Newly installed
apps are added by default. Changes are saved locally. Removing an icon from
Home leaves it in the app library.

The reference measurements came from the supplied Super Launcher OS 1.0.1
resources and methods inspected with REA and JADX. The device profile,
cell sizing, workspace and dock insets, layouts for four, five and six
columns, month text and clock resources informed the implementation.
`native/home.c` owns both hit testing and render geometry. Android passes
insets and measured text widths through `native/bridge.c`. A four-column
phone uses 15.3% of the short edge for nominal icon size, rounding down,
then integer cell division after separately rounding the 8 dp and 5.5 dp
margins. The month template measures text on a 512 px canvas and positions
4–6 weeks in a 402 px field.

At 1080 × 2340 and 450 dpi, the reference fixture uses a top inset of 111 px
and a bottom inset of 42 px inferred from the screenshot. The test checks
165 px icons, 251 px spacing, two 416 px widgets, a 1004 × 251 px dock and
all 20 first-page positions and all 28 later-page positions including the dock. The Android emulator has 68 px at each end, so its
widgets begin at y = 167 and its dock at y = 1983. No fixed device offsets
are applied. Tablet, landscape and folded-out layouts reserve the two 2×2
widget slots and leave the other cells usable.

This is an independent implementation. The standard wallpaper is generated, the
font is GNU FreeSans, search has a minimum target width, and extreme window
sizes have extra bounds checks. The phone dock starts with up to six apps and
the tablet dock with up to eight. These choices, installed apps, OEM insets, and Android font fallback
can all change the result. The phone fixture checks geometry, not full-app
pixel parity.

Home captions use the available column width, with extra tracking and a
slightly heavier stroke at small sizes. The launcher measures captions on
layout and caches the calendar until the date changes. Dense grids limit
icon size when names are visible, so ascenders and descenders stay clear
of the next row. The private theme follows the icon width for captions.
The standard theme uses the wider column when space permits. Typing in
search switches to a list with room for longer names. The target beside a
result reveals the icon or its folder on the correct Home page. Once the
page settles, two pulses identify the result. Reduce motion keeps the dimmed
backdrop and skips the pulses.

Icons are loaded once on the worker. Adaptive layers are painted before
Android masks them. The C fitter examines the alpha channel and checks
coverage along the tile outline. Artwork that can fill the tile gets one
mask. Transparent marks retain their proportions on a backing plate.
The GNU23 scanner matches the bundled adaptive icon layers by known app roles.
Unmatched apps keep their Android icons, and a personal choice takes priority
over automatic matching. The clock and calendar use the device's local time
and date.

An open folder uses a single softened image of the launcher grid for both
the backdrop and the glass. It works when Android disables window blur.
The image stays in memory for the dialog and excludes hosted third-party
widget contents. Turn off **Blur effects** to leave Home sharp.

## Startup and rendering

Home pages, App Library, Search, the widget panel and Mini Apps share
[GNU23 spring math](native/ios_spring.h). Drag a scrolling view to catch
its momentum. Weather uses a single arrival spring for its forecast cards,
sky and temperature bars. The launcher keeps its own edge gestures for
the A–Z list and search. Android controls the system part of task switches.

The standalone header needs `-std=gnu23` and `-lm`. Each spring stores
position, velocity and target. Use `SPRING_CRISP` for navigation,
`SPRING_SHEET` for panels or `SPRING_BOUNCY` for button feedback.
For a custom response, `ios_spring_response(.35, .82)` sets the undamped
period in seconds and the damping fraction.

The [draggable card example](examples/draggable_card.c) accepts positions in
pixels and release velocity in pixels per second. Call these handlers from
the gesture and display callbacks, drawing `c.y.position` after each update.

```c
card c = {0};                       // persistent state
card_grab(&c, 20);
card_move(&c, 160, 600);           // finger y, travel height
card_release(&c, 1200, 600);       // project a destination from velocity
bool active = card_frame(&c, dt);  // dt in seconds, redraw while active
ios_spring_retarget(&c.y, 0);      // reverse mid-flight, preserve velocity
// Schedule another frame, or grab again at the current visible position.
```

The package scanner runs alongside window setup. It prepares the alphabetic
index off the UI thread and publishes the dock and first page before decoding
uncached offscreen icons in small batches. Labels, shortcut actions and live
clock hands stay independent of cached pixels.

The APK contains only GPL-3.0-only code and GNU FreeFont; on first launch,
GlassyAss downloads the verified 61-file adaptive WebP + live clock pack from
the separate [GlassyAss-icons](https://github.com/novesce/GlassyAss-icons)
repository into app-private storage, so there is no SVG renderer at startup.
Home, the dock, App Library and the picker share a continuous corner mask
applied at decode time, including on the live clock and calendar faces.

The Android cache directory holds up to 40 MiB of decoded icons and one pair
of built-in wallpaper and glass layers (under 11 MiB). When the upper half
of both layers matches byte for byte, Home can share those rows in memory
and on disk. The lower texture keeps both padded pane rectangles intact
and includes two matching rows at the join for filtering. A cache hit
allocates only the stored rows. The C readers validate
the dimensions, version keys and checksums before using memory-mapped data.
Writers replace whole files atomically. Missing or damaged cache entries
fall back to the renderer. Personal wallpapers bypass the scene cache.
Clearing Android's app cache rebuilds these files without resetting Home.
When the memory and thermal budget allows, the optics worker requests
Linux read-ahead for the previous scene during window setup. Home uses
the result only after checking the actual insets, layout and glass settings.
The dock can appear while the blur for secondary panels finishes.

The C renderer writes opaque lighting directly to its destination. A worker
can reuse up to 3 MiB of scratch mappings between optical passes. The launcher
releases these on memory pressure and when it stops. After a scene bake,
the worker uses `MADV_DONTNEED` to return unused pages to Linux, keeping
a small buffer for icons. The worker tracks the discarded tail separately
from virtual capacity. Small jobs reuse the warm pages without issuing
another discard. Devices with 2 GiB or less retain the smaller
scratch and icon budgets even when you select full Liquid Glass.
The worker reuses the last page of a mapping and asks Linux to grow parked memory with
`mremap` when needed. A failed resize falls back to a new mapping.
Dense blur buffers can use bounded `MAP_POPULATE` on the first allocation.
One-shot glass renders alternate between two planes. The reconstruction
filter shares horizontal samples across 16 rows, with NEON on ARM64,
SSE2 on both x86 targets and a portable ARMv7 path. Icon rims sample the neutral
card only along the outline and at the center. On ARM64 and x86-64, the
default wallpaper computes four pixels at a time in the original grain order.
Downsampling skips source pixels with zero weight. The lighting pass skips
edge calculations only where all edge effects have ended and the lens has
no magnification.

Control Center rims blur a quarter-size coverage mask and reflect it across
both axes. Directional highlights are still evaluated separately. Refraction
shares the displacement calculation across symmetric pixels and samples the
original wallpaper at each coordinate. Full-width panels need just one
temporary plane. Vertical filters use stripes of 1,024 bytes with aligned
16-bit running sums. GCC can vectorize these loops on ARM64 and x86-64.

These savings are always active. A hidden launcher stops clock broadcasts,
defers package scans and frees parked scratch memory. Low-RAM devices use a
512 KiB scratch retention limit. Low memory, moderate thermal pressure or
a hidden window suppress speculative read-ahead and helper startup. Rendering
keeps the selected profile stable through temperature and visibility changes.
Android 8 and 9 use the visibility
and memory signals alone. On devices with up to 2 GiB of RAM, App Library
slides skip the temporary Home and row textures even when Android reports
a normal memory budget.

Background icon decoding requests Linux batch scheduling just for the
offscreen tail when the kernel allows it. Newly decoded icons arrive together
on an Android animation callback so several batches can share one redraw.

On constrained devices, x86 and virtual Android displays, Home checks
the GLES renderer once per process. When it identifies SwiftShader,
llvmpipe, softpipe or the Mesa software rasterizer, it draws to the Android
window using a CPU Canvas. Other drivers and failed checks keep window
acceleration enabled. Mini Apps keep their own rendering settings. No root,
display device access or system changes are needed.

On a software Canvas, GNU23 divides a cache budget between the tinted panel
background and the rows in view. Linux reports physical memory and page
size. The budget is at most 4 MiB, 1/192 of RAM, 1/24 of the app heap limit
and 1/8 of current heap headroom. The foreground icons move independently
of the glass. GNU23 computes the range of scroll positions where the same
rows give the most coverage. Within that range Android can skip another
native call. During a horizontal slide, Full reuses the mesh as long as
every column still intersects the window and the vertical band is valid.
The shader still tracks subpixel motion. When the library covers most
of a software window, Full, Fast and Aero with a cached wallpaper
redraw the margins too. This lets
Android skip locking and copying the previous buffer.
Android redraws a cached row when its contents change. A foreground
memory warning drops the row layers in wallpaper modes. Fast spends
only the compact budget on rows and never caches a solid backdrop.
During an App Library slide or
scroll, Home can keep the visible wallpaper layer if it fits within
half the usual budget and 1/64 of the free RAM reported by Linux
`sysinfo`. This avoids rescaling and tinting every pixel on each frame.
The trim handler never allocates a replacement. Hiding the UI, closing
the panel or stopping Home releases all these layers. Uncached content
still draws normally. The `direct canvas` startup field in
`GlassyLoad` reports the software driver decision.

On the software App Library, a live clock tick can race the first drag.
If the touch arrives first, the clock can share the first scroll redraw
or wait up to 64 ms for a stationary finger. If the clock starts first,
GNU23 checks both timestamps against Linux `CLOCK_MONOTONIC`. When both
are at most 12 ms old, the shelf requests immediate touchscreen events
for that gesture. If successive moves show a clear vertical swipe, the
list can follow the finger by up to a quarter of Android's drag threshold
while waiting for the drag decision. A tap or cancellation restores the
original position. Reduced motion skips this preview. Other gestures
keep normal input batching. The glass renderer stays the same.

In Full mode on Android 10 and later, App Library cards share one wallpaper texture and a C-generated refraction
mesh. They sample the central ray at the current scroll position, using
the same material during a fling and at rest. This approximates the full
renderer’s dispersion and avoids a second rendering pass when scrolling stops.
The outline follows a separate rounded perimeter. A one-pixel coverage
ramp smooths the edge, including on renderers that don't antialias triangle
edges. The perimeter and texture coordinates are shared across cards.

For timing diagnostics, enable `adb shell setprop log.tag.GlassyLoad DEBUG`
before launching a fresh process. Use `adb logcat -s GlassyLoad:D` to inspect
microsecond durations and hit counts. No app names or icons are logged.
Query, metadata, front and icons measure time from scan start. Scene and Home
markers measure from Activity creation. Panel markers measure from opening.
The launch marker records the requested animation mode and icon rectangle.
Mode 1 uses icon zoom with a platform fallback. Mode 2 skips the transition.
The `home-glass` marker records when Home gets the textures. Android
and device manufacturers have final control of cross-task animations.
Drawing a view precedes display presentation. Restore the log level with
`adb shell setprop log.tag.GlassyLoad INFO`.

### Optional Linux benchmarks

Run `./test.sh` first. Use `build/test-blur --bench` for scalar versus packed
blur timing and `tools/bench-glass.sh` to compare CPU time, Linux minor page
faults and output hashes for glass, the dock and the default wallpaper.
The desktop-only CUDA checks require GCC, nvcc and a compatible GPU.
They use synthetic inputs.

For the Control Center benchmark, compare checksums and median thread CPU
time over 19 renders per size on the same idle core. Use a CPU number from
`taskset -pc $$`. A host with musl-gcc can also run the standalone test
suites against static musl. The Android library links the device's Bionic.

```sh
mkdir -p build
gcc -std=gnu23 -O2 -fvect-cost-model=dynamic -flto=auto -fipa-pta -fno-math-errno -ffp-contract=off \
    -fno-semantic-interposition -D_GNU_SOURCE -I native native/launcher_glass.c \
    native/mobile.c tools/bench-controls.c -pthread -lm -o build/bench-controls
taskset -c 0 build/bench-controls
./test.sh --musl
```

Optional CUDA comparisons

```sh
tools/bench-icons.sh
tools/bench-blur.sh
tools/bench-filter.sh
tools/bench-shelf.sh
tools/bench-refraction.sh
tools/port.sh
python3 tools/tune-gcc.py
```

The filter harness checks 4-, 8- and 16-row C implementations against
independent CUDA samples across all diffusion and scale steps. It also checks
half-resolution filtering on even, odd and partial tiles. It measures the
candidates on the host CPU. The refraction harness sweeps 101 corner
settings by 101 depth settings as well as edge and invalid rectangles.

The shelf harness compares the GNU23 App Library mesh cache against a CUDA
scan of the original clipping rules. It verifies every triangle index,
position and texture coordinate across 10,240 frames at five scroll speeds.
A second pass checks 8,000 icon cases across 200 grid settings, including
rounded corners, cutouts, pinholes and translucent pixels. It checks the
filter footprint before treating any part of the glass as hidden.
It also checks the Android 8–9 rectangle batches and compares 40,960
software row placements with an exhaustive CUDA search. The search
maximizes visible coverage, then minimizes row movement on reversals.
CUDA checks 65,536 software cache plans for normal, trimmed and solid
rendering using independent whole-page costs. The optional
`tools/bench-legacy.cu` compares 64 pixel reuse patterns over raw
Android 1.0 emulator frames. CUDA runs on the development machine.
It also checks 1,065,220 drag takeovers, 16,641 pairs of clock and touch
timestamps, and 697,125 combinations of swipe direction and distance.
The GPU also reconstructs the compact glass textures for both C renderers
and synthetic boundary cases, checking every pixel against the full image.
The counters measure avoided work. Use device display timestamps to
measure presentation timing.

The [GNU23 migration harness](tools/port/README.md) checks the regular and
Legacy plans against the Java formulas in `tools/port/Reviewed.java`. Run
`bash tools/port/review.sh --cpu-only` for the same header and result
checks as CI. Run `bash tools/port/migrate.sh` for CUDA verification, a
fresh source inventory and the GCC comparison. The Android app uses the
generated functions inside native batches. CUDA runs on the host.

The separate `tools/port.sh` harness checks the formulas in
`tools/port/LauncherMath.java` over 65,536 input rows. It also searches
exact reciprocals for all 48 blur radii. Use `tools/port.sh --write` to
regenerate its two headers after changing a formula.

The GCC search compares 48 combinations of optimization level, vector cost,
loop unrolling and alignment. It measures thread CPU time and text size on
the host and checks the RGBA buffers on CUDA each round. Results are in
`build/gcc-search/results.tsv`. These timings describe the selected host
core. They cannot predict a phone's battery life. The release profile
keeps dynamic vectorization and strict floating-point evaluation without
forcing loop unrolling across the entire program.

CUDA checks the C math during development. The Android APK has no CUDA
dependency. Desktop timings do not measure phone latency or battery life.

## Getting an APK

Download the [latest standard APK](https://github.com/novesce/GlassyAss/releases/latest/download/GlassyAss.apk)
or the [minimal Legacy APK](https://github.com/novesce/GlassyAss/releases/latest/download/GlassyAss-Legacy.apk)
or find a specific build and SHA-256 checksum in [Releases](https://github.com/novesce/GlassyAss/releases).
[Android on Azure Linux](https://github.com/novesce/GlassyAss/actions/workflows/android.yml)
tests and builds each pushed commit in an offline container. Each passing
revision gets its own release, including commits pushed together. Reruns
preserve the published files.

The compiler image tracks the newest stable numeric [Azure Linux core
tag](https://mcr.microsoft.com/v2/azurelinux/core/tags/list). Microsoft
does not publish a literal `:latest` tag for this image. Each run pulls
the rolling image, installs the production GCC packages and records their
versions. The two ARM cross compilers come from Azure Linux builddeps.
Their compiler identification can say Red Hat Cross. The host GCC is
used for x86-64. Host test tuning never changes the minimum phone CPU.

### GlassyAss 1.0 Beta updates

Install the **standard APK from Releases** for automatic updates.
Every passing main revision gets a signed APK, its SHA-256 checksum and
an `update.json` manifest. Only the main tip becomes Latest. The build
number is 10000 plus the revision's full Git history count, so each new
descendant can upgrade its ancestors. An isolated signing job uses the
main-only `android-release` GitHub environment. The public certificate
SHA-256 fingerprint is
`f03e71488ba5bf47dce383cc83566446106a219356e06b1e87af3c93344bbc26`.

**Settings → Launcher updates** lets you turn automatic updates off, check
immediately or install a downloaded update. Android schedules hourly checks
when idle on an unmetered network with enough battery. Checks can be delayed
and skip intermediate builds. GlassyAss contacts GitHub for the latest
manifest and downloads a newer APK from its commit-specific release. It
checks the file size, checksum, application ID, increasing version and
release certificate before asking Android to install it.

Allow installation from GlassyAss in Android settings when prompted, then
tap **Install update** again. Android 12 and later can allow unattended
self-updates. If approval is needed, confirm in the system installer.
The launcher does not enable this permission for you.

Branch previews, debug builds, local icon builds and pre-beta test APKs
have separate signatures. They cannot upgrade to the public beta in place.
Keep using the same local key for private updates. Uninstalling the launcher
erases its saved layout. Never upload private artwork or signing credentials.

## Build and tests

Use a Linux x86-64 host, JDK 17 or newer, Python 3.11+, Android SDK
platform 36, Android Build Tools 35.0.1 or compatible and Android NDK r29.
Install GCC 15 or newer for GNU23, and GNU binutils for x86-64, AArch64 and ARMv7. On CachyOS the
packages are `gcc`, `binutils`, `aarch64-linux-gnu-gcc`,
`aarch64-linux-gnu-binutils`, `arm-none-eabi-gcc` and `arm-none-eabi-binutils`.
GCC 15 and 16 build the launcher with link-time optimization. ARMv7 uses Thumb,
softfp and VFPv3-D16. GCC generates the machine code and the NDK linker
folds identical sections. The fallback build uses GNU ld. Azure Linux
supplies a checksum-pinned softfp GCC arithmetic archive for ARMv7.
32-bit x86 uses GCC -m32 with SSE2 math and the NDK’s i686 assembly
helpers for 64-bit division and remainder.
The build checks both ARMv7 startup objects for scalar instructions before
removing their NEON tags. See [GNU23 build profiles](tools/gcc/README.md)
and [host tuning](tools/cuda_opt/README.md) for reproducible tests.
The NDK supplies Android headers, API 26 system library stubs and startup
objects. Its prebuilt startup objects retain Google's compiler metadata.
GCC checks the native methods against headers generated by `javac -h`.
Before signing, the build compares all four libraries' JNI exports with those
headers and checks Android dependencies and 16 KiB load segment alignment.

Set `ANDROID_SDK_ROOT` and `ANDROID_NDK_HOME` to the local SDK and NDK.
`ANDROID_JAR` and `ANDROID_BUILD_TOOLS` can override the platform jar and
build-tools directory. No Gradle daemon or network fetch is needed.

```sh
./test.sh
./test.sh --sanitize
./build.sh
```

The default output is `build/GlassyAss.apk`. Both builds use the same
local debug signing key in `~/.local/share/glassyass/debug.jks`. Neither
build is release-signed. The build checks the signature, 16 KiB alignment
and allowed fonts. The sanitizer test also compares the no-overlay CPU
glass output pixel by pixel with Pear's transparent overlay path.
Timing numbers printed by the tests are for host C functions only.

### Optional ahead-of-time compilation

Android normally manages compilation of the DEX code with ART. For local
testing after installing an APK, run `tools/compile-android.sh SERIAL` with
a specific ADB serial. This asks ART for the speed compiler filter on just
GlassyAss. It costs extra install time and storage, and updating the APK
can replace the compiled code. The GNU23 libraries are already native.

### Separate icon pack & optional private artwork

The main `GlassyAss` repository and public signed APK contain **only**
GPL-3.0-only source code and GNU FreeFont—no third-party artwork is bundled in
the repo or APK. At runtime, GlassyAss downloads `GlassyAss-icons.zip` (57
adaptive icon layers and four live clock images) from the separate
[GlassyAss-icons](https://github.com/novesce/GlassyAss-icons) repository over
HTTPS, verifies its pinned SHA-256 content digest before extracting, and stores
the images in app-private storage across updates.

The 18 optional packs use a separate fixed release tag. By default, none is
downloaded. The GNU23 catalog maps filenames to roles and pins each archive's
size and SHA-256. Android checks the full ZIP before parsing it and publishes
complete packs in app-private storage. The icon worker applies the selected
finish before caching and keeps its identity separate from the default cache.
No network requests or per-frame shading are needed for installed icons.

The collection includes 106 role images in five sets, 60 visual presets,
13 standalone wallpapers and ten preview themes. Each theme supplies an
additional wallpaper. Its example icon strip and widget are static, so
applying it preserves the actual widgets and apps. Some finishes approximate
the original lighting, texture and foreground from flattened source images.
No account, external wallpaper links or APK code are part of a pack.
To check all published archives locally, run the following with an empty
output directory.

```sh
gh release download optional-v1 -R novesce/GlassyAss-icons -D build/optional-packs
bash tools/test-theme-packs.sh build/optional-packs
```

Optionally, a private local build can also read the eight starter wallpapers
from a verified 1.0.1 base APK by setting `GLASSYASS_ICON_APK` when running
`./build.sh` to create `build/GlassyAss-local-icons.apk`. For matching launcher
settings graphics, also point `GLASSYASS_SETTINGS_ART` at the matching local
`decompiled/base/resources/res` directory. Choose **Home Settings → Homescreen
Style → Original icon pack** to toggle the icon pack. There is no import of
third-party code, user data or fonts.

## Implementation and notices

- The C core computes visible commands into a direct buffer. Swipes use a
  monotonic clock, event history and frame callbacks. The glass pass uses
  anonymous memory mappings, optional huge-page hints and a sleeping pthread
  helper pool (up to 4 threads on 6+ available CPUs) for large jobs. It runs
  on changes to geometry or optics, outside the swipe loop. The worker reads
  the process CPU mask and skips helpers on fewer than three available CPUs. The touch state uses a prefaulted page
  when supported. No root privileges, CPU affinity changes or Vulkan are needed.
- On hardware-accelerated Android 10+ devices, static icon rows reuse a
  recorded page during swipes. Clock hands, the dock and gesture feedback
  are drawn separately. Other devices use the same layout directly on Canvas.
- `native/launcher_glass.c` computes curvature, sampling, sliding blur passes,
  tint, premultiplied highlights and Control Center plates. The icon layer
  is generated once per material or size change in `native/art.c` and shared
  across the grid. Pear rims use the active recipe and the optical renderer
  on a neutral surface. Launcher rims use the 180-unit icon outline.
  Three running means approximate the Android blur. Hardware composition,
  wallpaper scaling and pixel rounding can produce visible differences.
- App Library shares one refraction mesh and wallpaper texture across cards.
  C skips offscreen rows and prepares batches of up to 16 visible cards.
  For partially visible cards, C checks the curved mesh against the viewport
  and omits fully hidden bands. Visible triangles keep their original positions
  and texture coordinates. Android reuses the packed geometry until a band
  enters or leaves. Each card records static icons together and draws their
  rims in one pass. On the software path, GNU23 also skips offscreen
  columns during page swipes and triangles fully behind stable opaque
  icons. At native size the renderer skips the transparent center of each
  rim. Scaled rims keep the original filtering. Live tiles update independently.
  Android 8 and 9 keep the screen-aligned rounded texture on hardware and detected software GLES drivers.
  Each path keeps the same material while scrolling and at rest.
- C handles app classification, initial dock and folder placement, icon
  launch bounds, folder reordering, panel motion, search gestures and
  ranking, calculator state, clock ticks, calendar positions and edit motion.
  `native/mini.c` lays out the keypad and Gallery grid, groups albums,
  generates the built-in icons and renders Weather skies and symbols. A
  single C pass computes hourly temperatures and ten daily range bars.
  Gallery grows its native album index as new albums appear, preserving
  the order of the first photo in each album.
  Android supplies the task switcher, accessibility, HTTPS, JSON, local
  preferences and MediaStore photo access.
  Settings previews share the workspace's icon sizing and page effects.
  Android normalizes app names and provides locale order. App Library keeps
  that order within exact, prefix and substring matches.
- Home, search and Control Center use native-order shared buffers. Search
  prepares labels, usage and reusable scratch once per open view. One ranked
  query crosses JNI once. Icon cache reads batch up to 12 activity keys and
  hold one bitmap lock at a time. A single layout call returns the full
  Control Center grid. GNU23 also computes handle bounds, swipe decisions,
  page settling, switch motion and shortcut edits.
- Settings, the customization editor and app menus use native row plans.
  The editor sends only the visible rows after caching a tab’s labels.
  The App Library reuses mesh indices while the covered tiles stay stable.
- GNU23 prepares the geometry, palette and motion records for Home, widgets,
  Settings, the welcome guide, Control Center and Mini Apps. Java still
  creates Android views and handles activities, touch, accessibility,
  text shaping, Canvas calls and hosted widgets. Third-party widgets control
  their own contents.
- Today prepares the suggestions lens on the optics worker. A per-Home
  cache holds at most four static wallpaper lenses within 768 KiB and
  clears on memory pressure. While Home is hidden, it keeps only the
  suggestions lens if it fits in 512 KiB. Live controls and captured views
  stay outside this cache. Tiny devices skip the prefetch.
- Aligned 2×2 glass reductions use packed integer averages on every ABI.
  ARMv7 processes two channel pairs per word without requiring NEON.
  Fractional taps retain their original interpolation. The optional desktop
  check in `tools/bench-filter.sh` compares the CPU results with CUDA.
  Run `GA_TEST_SWAR=1 tools/bench-filter.sh` to check the portable path. No GPU runtime is required on the phone. Sparse icon cache updates
  can share unchanged disk blocks on filesystems with Linux reflink support.
  Other filesystems use batched writes of contiguous icon planes.
- The launcher code is GPL-3.0-only. See [LICENSE](LICENSE).
  The CPU glass renderer and optical presets are adapted from
  [Pear Music](https://github.com/novesce/pear-music/tree/bb75c654b3f062258171ae9edb7a3351943f4a32/native).
- [GNU FreeFont](third_party/freefont/ORIGIN.md) supplies FreeSans Regular
  and Bold. The original notices, license, font exception and FontForge
  sources are in `third_party/freefont`. Only these two verified fonts
  are allowed in either APK.
