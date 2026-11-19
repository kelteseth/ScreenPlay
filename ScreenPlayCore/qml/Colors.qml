// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
pragma Singleton
import QtQuick

/*!
    \qmltype Colors
    \brief The one place for colour codes that do not come from the Material
           theme: brand colours and the app's own design colours.

    Prefer a Material colour (\c Material.foreground, \c Material.dividerColor,
    \c {Material.color(Material.Grey, Material.Shade700)}) and add a colour
    here only when the theme has none that fits. A colour that differs between
    the light and the dark theme is a function of the theme, so it follows a
    live theme switch: \c {Colors.widgetPlate(Material.theme === Material.Dark)}.
*/
QtObject {
    readonly property color gitlab: "#fc6d26"
    readonly property color bluesky: "#1da1f2"
    readonly property color reddit: "#ff4500"

    // Twitch purple is darker on the light theme so it keeps its contrast.
    function twitch(dark: bool): color {
        return dark ? "#a970ff" : "#772ce8"
    }

    // The ScreenPlay Pro gradient, used for the Pro border and badges.
    readonly property list<color> rainbow: ["#f79533", "#f37055", "#ef4e7b", "#a166ab", "#5073b8", "#1098ad", "#07b39b", "#6fba82"]

    function proSurface(dark: bool): color {
        return dark ? "#15171d" : "#fbfbfd"
    }
    function proTint(supporter: bool): color {
        return supporter ? "#1e4d3a" : "#1f3b75"
    }
    function proGlow(supporter: bool): color {
        return supporter ? "#4caf50" : "#ef4e7b"
    }
    // Falling stars and dust behind the Pro popup on the light theme. The dark
    // theme draws them white.
    readonly property color proStarLight: "#6f82c0"
    readonly property color proDustLight: "#8a9bd0"

    // The shared background of every widget, also drawn in the widget minimap.
    function widgetPlate(dark: bool): color {
        return dark ? "#12151c" : "#f4f5f7"
    }
    // Images, videos and live previews sit on this in both themes.
    readonly property color previewBackground: "#12151c"

    function minimapDesk(dark: bool): color {
        return dark ? "#1b1e26" : "#d9dce3"
    }
    function minimapDeskBorder(dark: bool): color {
        return dark ? "#2d313b" : "#c3c7d1"
    }
    function countBadge(dark: bool): color {
        return dark ? "#2a2e38" : "#d9dce2"
    }
    // A row on a white card, like an account in Settings ▸ Accounts.
    readonly property color cardRowLight: "#f2f3f5"

    // The Workshop page fades its banner image into this on the dark theme.
    readonly property color workshopDark: "#161c1d"

    readonly property list<color> fireworks: ["#ff4500", "#ff6600", "#ffaa00", "#ff0000", "#ff8800", "#ffd000"]
    readonly property color fireworksSpark: "#ffeeaa"
    readonly property color fireworksSmoke: "#555566"
}
