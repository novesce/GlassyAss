# GlassyAss interface audit

This review applies Apple’s Human Interface Guidelines to the regular Android
launcher. The aim is predictable actions, readable content and appropriate use
of space. Android owns system permission dialogs, app switching and the system
taskbar. The standalone Legacy launcher has a smaller feature set.

## Evidence

The review combined source inspection, native geometry and interaction tests,
and screenshots and accessibility hierarchies from an Android 15 emulator.
The phone viewport was 720 × 1280 at 320 dpi with normal and 200% system
font settings. The tablet viewport was 1200 × 1800 at 240 dpi in both
orientations. Book layouts used a 720 × 1280 cover and 1600 × 1320 interior
at 320 dpi. The book tests used the layout override and simulated resizing.
Physical hinges, OEM taskbars, cloud authentication and screen reader speech
still need testing on real devices.

## Review by surface

| Surface | Result and remaining work |
| --- | --- |
| Welcome, language and default Home | Checked the language picker and navigation at large text. Keep the setup flow skippable and Android’s system chooser explicit. Test translations with long strings and RTL scripts in full setup flows. [Onboarding](https://developer.apple.com/design/human-interface-guidelines/onboarding) |
| Home, dock and page controls | Home captions respect available space and cap the system multiplier at 135%. Long captions can still truncate. Home exposes full names, focus, activation and long-press actions for visible apps, folders, Search, dock pins and built-in widgets. Accessibility scrolling changes pages. Hosted widgets and tablet dock tools keep their own views. Checked focus, menu, paging and launch with an Android accessibility service. [VoiceOver](https://developer.apple.com/design/human-interface-guidelines/voiceover) and [Accessibility](https://developer.apple.com/design/human-interface-guidelines/accessibility) |
| Tablets | Verified both orientations, the centered dock, a dedicated App Library action, adjacent suggested apps where space permits, two square widget footprints and Settings navigation with a persistent sidebar. Custom layouts retain their saved order. [Designing for iPadOS](https://developer.apple.com/design/human-interface-guidelines/designing-for-ipados) and [Split views](https://developer.apple.com/design/human-interface-guidelines/split-views) |
| Foldables | A side dock and two pages follow the [iPhone Duo Home arrangement](https://www.apple.com/newsroom/2026/09/apple-unveils-iphone-duo/). The first spread includes a scrollable Today column with replaceable cards. Native tests cover mirrored layouts and the touch coordinates of individual icons. Hinge detection is a heuristic. Use General to override it. |
| Edit, folders and shortcut menus | Confirmed primary actions precede removal. More remains available, and longer shortcut actions can wrap. Folder labels are still constrained by the cell. Test long names with imported fonts. [Context menus](https://developer.apple.com/design/human-interface-guidelines/context-menus) |
| App Library and search | Default glass has a lighter tint. Explicit textures and Fast mode retain their own appearance. Captions can use two lines at large sizes. Search fields and rows grow together with the scroll and prefetch geometry. Checked populated results and empty space while scrolling. The 48 dp alphabet strip supports tapping and scrubbing. Rows use up to 48 dp each. When space is tight, hold the strip or activate it with a screen reader to open a list with full-size rows. Checked jumps with the keyboard open and closed. [Materials](https://developer.apple.com/design/human-interface-guidelines/materials) and [Search fields](https://developer.apple.com/design/human-interface-guidelines/search-fields) |
| Widgets and Today | Checked first-frame icon and clock controls, changing and persisting a city, forecast ranges from fixture data, calendar access declined or unset, a week spanning two months and the Themes action. Clock, battery and local calendar data use Android services. Assistant depends on an installed handler. External providers control their own rendering. The regular Home still has two configurable slots. [Widgets](https://developer.apple.com/design/human-interface-guidelines/widgets) |
| Settings and Functions | Checked General and the sidebar after rotating. On phones the last settings rows scroll clear of the floating navigation. Android font scaling applies to settings text. Check the remaining fixed previews and long translated labels at high magnification. [Typography](https://developer.apple.com/design/human-interface-guidelines/typography) |
| Customize, wallpaper, icons, fonts and materials | Reviewed preview, import and reset paths. Themes, Liquid Glass, the icon and widget editors, and category controls follow the Settings appearance. Checked both light and dark Themes and Liquid Glass, plus the light widget picker, resize toolbar and shortcut menu. Finish naming and contrast vary with custom colors. Verify over bright, patterned backgrounds. [Color](https://developer.apple.com/design/human-interface-guidelines/color) |
| Control Center | Checked the panel and permission setup. Measured 48 dp or larger edit, media, interactive radio and page controls on a 360 dp phone. The editor separates remove from replace and keeps the header out of the scroll area. Meter fills have rounded ends even without hardware outline clipping. [Buttons](https://developer.apple.com/design/human-interface-guidelines/buttons). System overlays and device-specific toggle behavior need hardware testing. [Controls](https://developer.apple.com/design/human-interface-guidelines/controls) |
| Mini Apps | Verified Calculator and Weather entry states. Gallery linked two local test images, reopened a saved selection, displayed a photo and disconnected. Google Photos uses the system picker on supported devices. No account token is requested. Check expired grants and unavailable cloud media with a real provider. [Privacy](https://developer.apple.com/design/human-interface-guidelines/privacy) |
| App Lock, updates, dialogs and help | Source review covered credential handoff, task previews, confirmation and install prompts. Test overlay focus return and screen reader announcements on physical devices. [Alerts](https://developer.apple.com/design/human-interface-guidelines/alerts) |
| Motion and older devices | Native tests cover spring interruption and reduced-motion decisions. Checks of full and lower-cost glass profiles do not establish a frame-rate guarantee. The Legacy APK was build-checked. [Motion](https://developer.apple.com/design/human-interface-guidelines/motion) |

## Repeatable checks

Run `bash test.sh --sanitize`, build the regular APK with `bash build.sh`,
then run `bash tools/test-bridge.sh`. Build the smaller launcher with
`bash legacy/build.sh`. On a disposable emulator, rotate with Settings open,
tap every dial after cold start, return to Home after changing a city,
compare a saved forecast with Weather, and check the gallery’s disconnect
action. For Duo, add enough apps to fill at least three pages and resize
while on a later page. Verify that tapping a widget or an app still targets
the visible item.

For Home, check that an accessibility service can focus an icon by its full
name, open its menu, go back, scroll forward and back, and launch that icon.
Open the App Library list, tap several letters with the keyboard visible,
dismiss the keyboard, scrub the rail and hold it to choose a letter. Check that
the selected section appears and that the app remains open. In Control Center,
scroll the editor, remove a shortcut, discard edits and check the original
order. Switch the Settings appearance and reopen Themes, Liquid Glass, Change
icon and the widget picker. Check labels, hints, switches and close buttons.
