---
name: translation
description: 'Translate or review the ScreenPlay UI strings in ScreenPlay/translations/*.ts. Use when: adding or changing a qsTr()/tr() string, updating the .ts files after UI work, reviewing or fixing a translation, adding a new language, or answering what a term like wallpaper, widget, Workshop or timeline should be called in another language.'
---

# Translating ScreenPlay

A translation is right when a native speaker reads the screen and never notices
it was translated. That needs to know what the string **does** in the app, so
this skill is mostly product context. Word-by-word translation of a string
without its context is how "Minimize ScreenPlay" once became the German for
"minimise screen playing".

## What ScreenPlay is

A desktop app for **live wallpapers** and **desktop widgets** on Windows, macOS
and Linux, sold on Steam with Steam Workshop integration.

- A **wallpaper** here is never a still picture. It is a video, a GIF, a QML
  scene, a web page (HTML / website) or a Godot 3D scene that runs behind the
  desktop icons. Use the word your language uses for *live / animated desktop
  wallpapers* (the term Wallpaper Engine, Steam and the OS use), not a word that
  only means "background image" or "wall covering".
- A **widget** is a small window on the desktop above the wallpaper: clock,
  weather, system stats, Twitch, smart home, 3D printer, phone. Most languages
  keep "Widget".
- **Content** means wallpapers and widgets together. An **item** is one of them.
- The app window has the tabs **Create** (wizards that make a new wallpaper or
  widget), **Workshop** (Steam Workshop browser), **Installed** (the user's
  library), **Configure** (settings of what is running now), **Community** and
  **Settings**.
- The **timeline** is a day schedule: different wallpapers run at different
  times of day. It is not a video-editing timeline and not a history.
- **Project settings** are the options a wallpaper or widget author offers to
  the people who use it (a slider for speed, a colour, a file …). The author
  defines them in the editor; users change them on the Configure page.
- **Accounts** (Twitch, Home Assistant, Bambu Lab printer, FRITZ!Box) are logins
  that widgets use.
- **Pro / Ultra** are paid editions. "Free during the beta" is literal.
- **Tray icon** is the icon in the Windows notification area / macOS menu bar.
- **Example content** ships with the app and is read-only; **Workshop
  downloads** are managed by Steam and read-only; **your own content** is
  editable.

## Never translate

- Product and brand names: ScreenPlay, ScreenPlay Pro, ScreenPlay Ultra, Steam,
  Godot, Twitch, Home Assistant, Bambu Lab, FRITZ!Box, Reddit, Mission Control,
  Windows, macOS, Linux, Vulkan, OpenGL, DirectX, FSR, VSync, Forward+.
- Formats and tech: QML, HTML, HTML5, GIF, FPS, VP8, VP9, h.264, GPLv3, NSFW,
  IP, LAN/WLAN, px.
- File names and code: `project.json`, `preview.png`, `main.qml`,
  `'.screenplay'`, `#ff9800`, `twitch.tv/activate`, `fritz.box`, `#96*5*`.
- Placeholders `%1` `%2` `%n` `%L1`, HTML tags and their attributes, URLs, line
  breaks (`\n`), emoji, the kaomoji in "No tags o((>ω< ))o", and a leading or
  trailing space (the code glues the string to something else).
- Strings from the `TestMain` and `HeadlineSection` contexts are developer
  placeholders: copy the source.

Placeholders may be **reordered** to fit the grammar; they may not be dropped.

## Use the names the other product uses

Where a string quotes someone else's UI, use that product's official wording in
the target language so the user can find it:

- **Steam**: Workshop, Subscribe / Unsubscribe, Favorites, Steam Subscriber
  Agreement, Steam Cloud, Friends Only / Unlisted / Public / Private. Steam is
  localised into every language we ship; use its terms (for example Russian
  "Мастерская", Simplified Chinese "创意工坊", Korean "창작마당").
- **FRITZ!Box** menu paths ("System ▸ FRITZ!Box Users", "Telephony ▸ Telephony
  Devices", "Allow access for applications" …): FRITZ!OS exists in German,
  English, Spanish, French, Italian, Dutch and Polish. Use the official menu
  names in those languages. In every other language keep the English names,
  because that is what the user sees on the box.
- **Home Assistant** ("Long-lived access tokens", "Security", "Create token"):
  use its official localisation if you are sure of it, otherwise keep English.

If you are not sure of an official name, keep the English one rather than
inventing a translation the user cannot find.

## Tone and style

- Friendly and direct, the way a small indie app talks to its user. Informal
  address where the language has one and software normally uses it (German
  "du", Spanish "tú", Dutch "je", Italian "tu"); follow the software convention
  of the language otherwise (French "vous", Russian "вы", Korean 해요체/합쇼체).
  Pick one and never mix.
- Capitalisation follows the **target language**, not English Title Case.
- Buttons, tabs and menu entries stay short. A label that is twice as long as
  the English one will be cut off; find a shorter word.
- Keep "…" and "..." as in the source. Keep the source's punctuation habit
  unless the language requires otherwise (French space before `:` and `!`,
  full-width punctuation in Chinese).
- Fix nothing by translating: if the English string is wrong or unclear, report
  it, and translate what it means to say.
- One English term → one translated term everywhere. The choices already made
  for each language are in [references/glossary.md](references/glossary.md).
  Read your language's row before translating and extend it when you settle a
  new term.

## Strings that mean something else than they seem

The context name is the QML file (or C++ class) the string lives in.

| Context | String | Meaning |
|---|---|---|
| `DefaultVideoControls`, `SettingsView` | Stretch, Fill, Contain, Cover, Scale Down | How a video is fitted to the screen, like CSS `object-fit`. "Contain" = whole video visible with bars, "Cover" = fills the screen and crops. |
| `SettingsView` | Theme, Dark, Light, System Default, Follow system | App colour scheme. "Light" is the bright theme, not brightness or weight. |
| `SettingsView` | Keep Wallpaper On All Spaces | macOS Mission Control "Spaces" (virtual desktops). |
| `Navigation` | Create, Installed, Configure, Community | Tab names. "Installed" = the installed content. |
| `Navigation`, `TrayIcon` | Finish, Finish moving widgets, Move Widgets | Leave / enter the mode where widgets are dragged around the desktop. |
| `Navigation` | " Subscribed items: " | Followed by a number. |
| `Navigation` | Go Pro | Button: upgrade to the Pro edition. |
| `ScreenPlayMain` | Steam, Standalone, Standard, Pro, Ultra | Edition shown in the window title. "Standalone" = the non-Steam build. |
| `MonitorSelectionItem` | Starting, Closing, Closed, Active, Crashed, Recovering, Timeout … | State of the wallpaper on one monitor. "Closing" is "is being closed", not the verb "close". |
| `InstalledItem` | NEW | Small badge on a newly installed item. |
| `InstalledItem`, `SettingsPhone` | Start / Stop | Start the wallpaper or widget; start / stop a microphone test. |
| `InstalledDrawer` | Headline | Placeholder shown before a title is loaded. |
| `InstalledDrawer` | 1. … 2. … 3. … | Numbered steps of setting a wallpaper. |
| `ContentSettingsView` | Remove all %1 | %1 is the number of running wallpapers. |
| `WidgetsSettingsPage` | Close all %1 widgets? | %1 is a number of at least 2. |
| `WidgetDetailsPanel` | at %1, %2 | Position of the widget in pixels (x, y). "the map" is the miniature of the desktop. |
| `ContentSourceBadge` | Workshop · read only / Local · editable | Where an item comes from. |
| `ProjectSettingsEditor` | Slider, Switch, Color, File, Text, List, Account | Kinds of setting an author can add. "Switch" is an on/off toggle (noun). |
| `ProjectSettingInspector` | Range … to … | Smallest and largest value of a slider: "0 to 100". |
| `ProjectSettingInspector` | Step | Increment of the slider. |
| `ProjectSettingInspector` | Starting value / color / file / text / entries | The default the setting has before the user changes it. |
| `ProjectSettingInspector` | Starts on | The switch is on by default. |
| `ProjectSettingInspector` | Name in code | Identifier the author's code reads the setting by. |
| `ProjectSettingInspector` | Hint when empty / Hint when adding | Placeholder text of the input field. |
| `ProjectSettingInspector` | Pick, Browse | Buttons: pick a colour, browse for a file. |
| `ProjectSettingInspector` | None, Time zones, Home Assistant entities | Sources of autocomplete suggestions for a list. |
| `ProjectSettingRow` | %1 entries | Number of entries in a list setting. |
| `MonitorsProjectSettingItem` | Area | A Home Assistant "area" (a room). |
| `SettingsAccounts` | Use, Selected | Button on a printer found on the network, and its state once chosen. |
| `SettingsAccounts` | %1 · Phone: %2 | Service name, then the IP phone's name. |
| `SettingsAccounts`, `SettingsPhone` | Phone | The computer acting as a telephone of the FRITZ!Box. |
| `SettingsPhone` | Speaker | Audio output device, not a person. |
| `FreeDuringBetaButton` | %1 is free for everyone … | %1 is a feature name; %2 %3 %4 are small OS icons placed before "Linux", "Windows", "macOS". Keep each directly before its OS name. |
| `ScreenPlayProPopup` | … %1 Linux … %2 Windows … %3 macOS | Same: icons before the OS names. |
| `ScreenPlayProPopup` | SCREENPLAY %1 ACTIVE | %1 is "Pro" or "Ultra". |
| `ScreenPlay::ScreenPlayExternalProcess` | '%1' (%2)%3 could not be restarted (attempt %4 of %5). | %1 title, %2 type such as "QML Wallpaper", %3 is the fragment " from '%1'" (a file name) or empty. |
| `ScreenPlay::ScreenPlayExternalProcess`, `ScreenPlay::ScreenPlayWallpaper` | It crashed (code %1). / It closed … / It could not be … / Its … | Sentences appended to the one above. "It" is the wallpaper or widget; pick a wording that works for both. |
| `ScreenPlayWorkshop::SteamWorkshopItem` | … %1 at the end | %1 is "(Steam error 15)". |
| `SteamProfileWorkshopItem` | %n added / changed / removed | Number of **files** that differ. |
| `SteamProfileWorkshopItem` | BANNED, ACCEPTED | Moderation state badge of a Workshop item. |
| `SteamProfileWorkshopItem` | Views, Votes, Subscriptions, Favorites, Followers | Statistics labels (nouns). |
| `SteamProfileWorkshopItem` | Change note | The note Steam shows for an update of an item. |
| `SteamUploadView` | %1 selected | Number of items selected for upload. |
| `SteamWorkshopView` | Ranked By Vote … Votes Up | Sort orders of the Workshop list. |
| `Sidebar` | % positive | Glued after a number: "87% positive". |
| `Sidebar` | Size: / Subscriptions: | Followed by a value. |
| `LicenseSelector` | Share — … Adapt — … | Creative Commons licence summaries; use the official CC wording of the language. |
| `TextField` | *Required | Marks a mandatory input field. |
| `ExitPopup` | You can <b>quit</b> ScreenPlay via … | Keep exactly one `<b>` pair, around the word for "quit". |
| `PopupSteamWorkshopAgreement` | REQUIRES INTERNET CONNECTION … | Valve's legal notice; translate faithfully, keep the capitals where the language allows. |

A string that needs a note like the ones above should get one **in the code**,
so every translator sees it:

```qml
//: Fits the whole video on the screen, with bars if needed
text: qsTr("Contain")
```

## Plurals

Strings with `%n` have one form per plural category of the language (German 2,
Russian and Polish 3, Korean, Chinese, Vietnamese 1). The export tells you how
many. "(s)" in the English source is only a stand-in: write real plural forms.

## Workflow

```bash
uv run Tools/update_translations.py                   # pull new strings from the code into every .ts
uv run Tools/translation_json.py export de out.json   # all strings of one language, with context
uv run Tools/translation_json.py import de new.json   # {"<id>": "text", "<id>": ["one", "other"]}
uv run Tools/translation_json.py check                # placeholders, tags, line breaks, missing strings
uv run Tools/update_translations.py                   # again: puts the .ts back into lupdate's formatting
```

- `ScreenPlay/translations/ScreenPlay_<lang>.ts` hold the strings of
  `ScreenPlay/`, `ScreenPlayCore/` and `ScreenPlayWorkshop/`, which all run in
  the manager process.
- `ScreenPlay_en.ts` holds only the `%n` strings (`lupdate -pluralonly`), so
  English shows "1 wallpaper" / "2 wallpapers". It must exist: without an
  English file Qt would move on to the user's second system language.
- The wallpaper and widget processes and the bundled `Content/` load no
  translator; their `qsTr()` strings are shown in English.
- Review existing translations too, not only the unfinished ones. `export` shows
  them as `current`.
- When an English source string changes, lupdate drops the old translation.
  Re-translate it in every language in the same change.

## File names decide the fallback

`Settings::loadTranslation` hands the locale to `QTranslator::load`, which tries
the user's display languages in order and shortens each one: `de_AT` looks for
`ScreenPlay_de_AT.qm`, then `ScreenPlay_de.qm`. There is no fallback code of our
own, so the file name is what makes a region get the right language.

- One variant of a language: name the file by language only (`de`, `fr`, `ja`).
- Two variants: the one spoken in most regions takes the bare name, the
  single-country one gets its territory. `es` is Latin American Spanish and
  `es_ES` Spain; `pt` is European Portuguese and `pt_BR` Brazil.
- Chinese is split by script: `zh_Hans`, `zh_Hant`.

The `language="…"` attribute inside the `.ts` is not the file name. It is the
name of the `Settings::Language` value (`de_DE`, `es_419`, `zh_TW`), and
`Settings::setupLanguage` reads it back from the loaded file to select the
entry in the language picker.

## Adding a language

1. Copy `ScreenPlay_en.ts` to `ScreenPlay_<lang>.ts`, named as described above,
   and set `language="<ll_CC>"` in its `<TS>` tag. Run `update_translations.py`
   (it adds all strings and the right number of plural forms).
2. Add the file to `TS_FILES` in `ScreenPlay/CMakeLists.txt`.
3. Add `<Ll_CC>`, the same name as the `language` attribute with an uppercase
   first letter, to `Settings::Language` in
   `ScreenPlay/inc/public/ScreenPlay/settings.h` and an entry to the language
   combo box in `ScreenPlay/qml/Settings/SettingsView.qml`. The entry's text is
   not passed through `qsTr()`.
4. Check the font. The UI font is Google Sans Flex. Scripts it lacks fall back
   to a system font; `Settings::retranslateUI` switches the font for Korean.
   Do not bundle another font lightly: every bundled font is loaded into the
   process and costs memory (QTBUG-140447).
5. Right-to-left languages (Arabic, Hebrew, Persian) need the layouts mirrored
   and tested first. Do not add one as a translation-only change.
6. Add the language's section to `references/glossary.md`.
