pragma Singleton

import QtQuick
import BedrockMap 1.0

QtObject {
    id: root

    // Window-level responsive state. Main.qml feeds windowWidth, windowHeight
    // and devicePixelRatio; everything else consumes the derived layout policy.
    property real windowWidth: 0
    property real windowHeight: 0
    property real devicePixelRatio: 1.0
    readonly property int compactBreakpoint: 720
    readonly property bool compact: windowWidth > 0 && windowWidth < compactBreakpoint
    readonly property bool shortWindow: windowHeight > 0 && windowHeight < 480
    readonly property bool touch: Qt.platform.os === "android" || Qt.platform.os === "ios"

    // Scale mobile geometry independently from the user's font size. All values
    // are logical pixels; Qt handles the device pixel ratio separately.
    readonly property real mobileUiScale: 1.0
    readonly property real uiScale: touch ? mobileUiScale : 1.0
    readonly property int minimumTouchTarget: 34
    readonly property int touchTarget: Math.max(minimumTouchTarget, ui(34))
    readonly property int iconSmallSize: ui(16)
    readonly property int iconSize: ui(18)
    readonly property int iconLargeSize: ui(22)
    readonly property real worldCardCoverAspectRatio: 16 / 9
    // Spacing scale on a 4px grid. Narrow windows and touch devices share the
    // dense values; touch only enlarges hit targets, not spacing.
    readonly property bool dense: compact || touch
    readonly property int gapTiny: ui(2)
    readonly property int gapSmall: ui(4)
    readonly property int gapMedium: ui(8)
    readonly property int gapLarge: ui(dense ? 8 : 12)
    readonly property int gapSection: ui(dense ? 12 : 24)
    readonly property int pageMargin: ui(compact ? 12 : 24)
    readonly property int checkBoxSize: touch ? ui(18) : 16
    readonly property int switchWidth: ui(38)
    readonly property int switchHeight: ui(22)
    readonly property int switchInset: ui(3)
    readonly property int switchThumbSize: switchHeight - switchInset * 2
    readonly property int sliderHandleSize: touch ? ui(18) : 14
    readonly property int sliderTrackHeight: ui(4)
    readonly property int spinBoxArrowWidth: touch ? ui(22) : 20
    readonly property int controlHeight: touch ? Math.max(touchTarget, fontMedium + ui(18)) : Math.max(28, fontMedium
                                                                                                       + 14)
    readonly property int controlVisualHeight: controlHeight
    readonly property int buttonHeight: touch ? Math.max(ui(36), controlHeight) : Math.max(30, controlHeight)
    readonly property int compactButtonHeight: touch ? controlHeight : Math.max(26, fontSmall + 14)
    readonly property int segmentedHeight: compactButtonHeight + gapTiny * 2
    readonly property int menuItemHeight: touch ? Math.max(ui(36), controlHeight) : 30
    readonly property int treeRowHeight: touch ? Math.max(ui(34), fontMedium + ui(16)) : 26
    readonly property int settingRowHeight: compact ? 34 : 36
    readonly property int touchSessionRowHeight: Math.max(ui(52), fontMedium + fontSmall + gapTiny + gapLarge * 2)
    readonly property int sessionRowHeight: touch ? touchSessionRowHeight : (compact ? 48 : 56)
    readonly property int iconButtonSize: ui(34)
    readonly property int iconButtonSmallSize: ui(28)
    readonly property int dirtyIndicatorSize: touch ? ui(9) : 8

    function ui(value) {
        return Math.round(value * uiScale)
    }

    // Single source of truth for the differences between the compact and
    // desktop GUI shells.
    readonly property bool showSidebar: !compact
    readonly property bool showBottomNavigation: compact
    readonly property bool showTopbar: compact
    readonly property bool showWorldCards: !compact
    readonly property real sidebarWidth: ui(220)
    readonly property real sidebarCollapsedWidth: ui(50)
    readonly property real sidebarCollapsedItemSize: sidebarCollapsedWidth - gapMedium * 2
    readonly property real touchBottomNavigationHeight: Math.max(ui(54), iconSize + fontSmall + ui(20))
    readonly property real bottomNavigationHeight: touch ? touchBottomNavigationHeight : (compact ? 56 : 64)
    readonly property real topbarHeight: touch ? Math.max(ui(50), controlHeight + ui(14)) : (compact ? 48 : 64)

    readonly property real fontScale: App.settings.defaultFontSize > 0 ? App.settings.fontSize
                                                                         / App.settings.defaultFontSize :
                                                                         App.settings.fontSize / 14.0
    readonly property bool systemDark: Application.styleHints.colorScheme !== Qt.Light
    readonly property bool black: App.settings.colorTheme === "black"
    readonly property bool dark: {
        if (black || App.settings.colorTheme === "dark")
        return true
        return App.settings.colorTheme === "system" && systemDark
    }
    readonly property var accentPresets: [["#31ae60", "#458ee1", "#a064dc", "#e58a38", "#df5969", "#28aaa3"], ["#5b996d",
                                                                                                               "#5d86ba",
                                                                                                               "#8b70b3",
                                                                                                               "#b1855c",
                                                                                                               "#b5727c",
                                                                                                               "#529991"],
        ["#567964", "#536f8a", "#746583", "#896b4b", "#8d636b", "#497772"]]
    readonly property string defaultAccent: accentPresets[1][0]

    readonly property var palette: {
        if (black)
        return blackPalette
        return dark ? darkPalette : lightPalette
    }
    readonly property var blackPalette: themeWith({
                                                      background: "#000000",
                                                      surface: "#101010",
                                                      surfaceAlt: "#1c1c1c",
                                                      border: "#2a2a2a",
                                                      text: "#f3f3f3",
                                                      muted: "#999999",
                                                      danger: "#ed7785",
                                                      dangerSoft: "#3b171c",
                                                      warning: "#e6b455",
                                                      warningSoft: "#3b2f16",
                                                      map: "#030504",
                                                      overlay: "#e6000000",
                                                      overlayTranslucent: "#cc080808",
                                                      overlayBorder: "#55888888",
                                                      overlayText: "#f0f0f0",
                                                      overlayMuted: "#d0d0d0"
                                                  })
    readonly property var darkPalette: themeWith({
                                                     background: "#111419",
                                                     surface: "#191e26",
                                                     surfaceAlt: "#242b38",
                                                     border: "#303846",
                                                     text: "#f1f4f8",
                                                     muted: "#929baa",
                                                     danger: "#ed7785",
                                                     dangerSoft: "#542d35",
                                                     warning: "#e6b455",
                                                     warningSoft: "#4a3d1d",
                                                     map: "#18241f",
                                                     overlay: "#e0191e26",
                                                     overlayTranslucent: "#cc191e26",
                                                     overlayBorder: "#55888888",
                                                     overlayText: "#f0f0f0",
                                                     overlayMuted: "#d0d0d0"
                                                 })
    readonly property var lightPalette: themeWith({
                                                      background: "#f4f6f8",
                                                      surface: "#ffffff",
                                                      surfaceAlt: "#edf1f4",
                                                      border: "#d9dfe6",
                                                      text: "#1a2028",
                                                      muted: "#68717e",
                                                      danger: "#b3261e",
                                                      dangerSoft: "#f7dcda",
                                                      warning: "#9a6b00",
                                                      warningSoft: "#fdf1d6",
                                                      map: "#e1eee5",
                                                      overlay: "#e8ffffff",
                                                      overlayTranslucent: "#c8ffffff",
                                                      overlayBorder: "#33000000",
                                                      overlayText: "#1a2028",
                                                      overlayMuted: "#68717e"
                                                  })

    readonly property color background: palette.background
    readonly property color surface: palette.surface
    readonly property color surfaceAlt: palette.surfaceAlt
    readonly property color border: palette.border
    readonly property color text: palette.text
    readonly property color muted: palette.muted
    readonly property color accent: palette.accent
    readonly property color accentSoft: palette.accentSoft
    readonly property color accentFill: palette.accentFill
    readonly property color accentForeground: "#f5f7f6"
    readonly property color danger: palette.danger
    readonly property color dangerSoft: palette.dangerSoft
    readonly property color warning: palette.warning
    readonly property color warningSoft: palette.warningSoft
    readonly property color map: palette.map
    readonly property color mapCheckerBase: App.runtimeSettings.tileColorScheme === "light" ? "#ffffff" : "#141414"
    readonly property color mapCheckerAlternate: App.runtimeSettings.tileColorScheme === "light" ? "#eeeeee" : "#282828"
    readonly property color overlay: palette.overlay
    readonly property color overlayTranslucent: palette.overlayTranslucent
    readonly property color overlayBorder: palette.overlayBorder
    readonly property color overlayText: palette.overlayText
    readonly property color overlayMuted: palette.overlayMuted

    readonly property real metricScale: palette.metricScale
    readonly property real borderWidth: palette.borderWidth
    readonly property real pixelSize: devicePixelRatio > 0 ? 1.0 / devicePixelRatio : 1.0
    readonly property real hairline: Math.max(pixelSize, borderWidth)
    readonly property real focusBorderWidth: Math.max(ui(1), borderWidth * 2)
    readonly property int radiusSmall: palette.radiusSmall
    readonly property int radiusMedium: palette.radiusMedium
    readonly property int radiusLarge: palette.radiusLarge
    readonly property int fontSmall: palette.fontSmall
    readonly property int fontMedium: palette.fontMedium
    readonly property int fontLarge: palette.fontLarge
    readonly property int fontExtraLarge: palette.fontExtraLarge
    readonly property int fontHuge: palette.fontHuge

    function themeWith(palette) {
        const scale = fontScale
        const text = base => Math.max(8, Math.round(base * scale))
        return Object.assign({}, palette, accentTones(palette), {
                                 metricScale: Math.max(1.0, scale) * uiScale,
                                 borderWidth: App.settings.borderWidth * uiScale,
                                 radiusSmall: ui(4),
                                 radiusMedium: ui(6),
                                 radiusLarge: ui(8),
                                 fontSmall: text(12),
                                 fontMedium: text(touch ? 14 : 13),
                                 fontLarge: text(touch ? 16 : 15),
                                 fontExtraLarge: text(touch ? 20 : 18),
                                 fontHuge: text(touch ? 22 : (compact ? 20 : 22))
                             })
    }

    function accentTones(palette) {
        const color = Qt.darker(App.settings.accentColor || defaultAccent, 1.0)
        const solid = Qt.tint(palette.surface, color)
        const soft = Qt.tint(palette.background, Qt.rgba(color.r, color.g, color.b, color.a * 0.23))
        const accentBackground = contrastRatio(palette.text, soft) < contrastRatio(palette.text, palette.surfaceAlt) ? soft :
                                                                                                                       palette.surfaceAlt
        return {
            accent: readableAccent(solid, accentBackground, Qt.darker(palette.text, 1.0)),
            accentSoft: soft,
            accentFill: readableAccent(solid, accentForeground, Qt.rgba(0, 0, 0, 1))
        }
    }

    function readableAccent(color, background, target) {
        if (contrastRatio(color, background) >= 4.5)
            return color

        // Blend only as far as needed for normal-sized text to remain readable.
        let low = 0
        let high = 1
        for (let i = 0; i < 8; ++i) {
            const middle = (low + high) / 2
            const sample = Qt.tint(color, Qt.rgba(target.r, target.g, target.b, middle))
            if (contrastRatio(sample, background) < 4.5)
                low = middle
            else
                high = middle
        }
        return Qt.tint(color, Qt.rgba(target.r, target.g, target.b, high))
    }

    function contrastRatio(first, second) {
        const a = relativeLuminance(first) + 0.05
        const b = relativeLuminance(second) + 0.05
        return Math.max(a, b) / Math.min(a, b)
    }

    function relativeLuminance(value) {
        const color = Qt.darker(value, 1.0)
        const linear = c => c <= 0.04045 ? c / 12.92 : Math.pow((c + 0.055) / 1.055, 2.4)
        return 0.2126 * linear(color.r) + 0.7152 * linear(color.g) + 0.0722 * linear(color.b)
    }
}
