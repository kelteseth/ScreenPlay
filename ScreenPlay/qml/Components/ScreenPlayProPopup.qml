// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Effects
import QtQuick.Controls.Material
import QtQuick.Particles
import ScreenPlay
import ScreenPlayCore as SPCore

Popup {
    id: root

    property Item modalSource
    readonly property bool isSupporter: !App.globalVariables.isBasicVersion()
    readonly property bool isFreeBeta: App.globalVariables.isProFreeDuringBeta()
    readonly property string linuxIcon: platformIcon("linux", 14)
    readonly property string windowsIcon: platformIcon("windows", 14)
    readonly property string appleIcon: platformIcon("apple", 12)
    readonly property string tierName: App.globalVariables.isUltraVersion() ? "Ultra" : "Pro"
    readonly property bool isLight: Material.theme === Material.Light

    function platformIcon(name: string, width: int): string {
        return `<img src="qrc:/qt/qml/ScreenPlay/assets/icons/brand_${name}.svg" width="${width}" height="16" align="middle">`
    }

    width: Math.min((ApplicationWindow.window?.width ?? 1000) - 40, 980)
    height: Math.min((ApplicationWindow.window?.height ?? 600) - 40, 680)
    anchors.centerIn: Overlay.overlay
    padding: 0
    modal: true
    focus: true

    onAboutToHide: {
        // Fixes the ugly transition with
        // our ModalBackgroundBlur on exit
        modal = false
    }
    onAboutToShow: {
        modal = true
    }

    enter: Transition {
        ParallelAnimation {
            NumberAnimation {
                property: "opacity"
                from: 0
                to: 1
                duration: 250
                easing.type: Easing.OutCubic
            }
            NumberAnimation {
                property: "scale"
                from: 0.94
                to: 1
                duration: 350
                easing.type: Easing.OutBack
            }
        }
    }
    exit: Transition {
        NumberAnimation {
            property: "opacity"
            from: 1
            to: 0
            duration: 150
        }
    }

    Overlay.modal: SPCore.ModalBackgroundBlur {
        colorOverlayOpacity: .4
        blur: .6
        sourceItem: root.modalSource
    }

    // Inline components can't see the outer ids, so everything comes in as properties.
    component FeatureTile: Item {
        id: tile

        property string emoji
        property string title
        property string description
        property bool isLight
        property bool showCheck
        property Item blurSource
        readonly property real radius: 12
        // mapToItem() is not reactive, so the geometry it depends on is passed in
        // as arguments purely to make the binding re-evaluate when it changes.
        readonly property rect backdropRect: mapBackdrop(x, y, width, height, parent?.x ?? 0, parent?.y ?? 0)

        function mapBackdrop(...geometry): rect {
            return tile.blurSource ? tile.mapToItem(tile.blurSource, 0, 0, tile.width, tile.height) : Qt.rect(0, 0, 0, 0)
        }

        Layout.fillWidth: true
        Layout.preferredHeight: Math.max(64, tileRow.implicitHeight + 20)

        ShaderEffectSource {
            id: backdrop
            anchors.fill: parent
            sourceItem: tile.blurSource
            sourceRect: tile.backdropRect
            visible: false
        }

        Item {
            id: roundedMask
            anchors.fill: parent
            layer.enabled: true
            visible: false

            Rectangle {
                anchors.fill: parent
                radius: tile.radius
            }
        }

        MultiEffect {
            anchors.fill: parent
            source: backdrop
            autoPaddingEnabled: false
            blurEnabled: true
            blur: 1
            blurMax: 48
            maskEnabled: true
            maskSource: roundedMask
        }

        Rectangle {
            anchors.fill: parent
            radius: tile.radius
            color: tile.isLight ? Qt.rgba(1, 1, 1, 0.55) : Qt.rgba(1, 1, 1, 0.06)
            border.color: tile.isLight ? Qt.rgba(0, 0, 0, 0.08) : Qt.rgba(1, 1, 1, 0.1)
            border.width: 1
        }

        RowLayout {
            id: tileRow
            spacing: 14
            anchors {
                left: parent.left
                right: parent.right
                verticalCenter: parent.verticalCenter
                leftMargin: 14
                rightMargin: 14
            }

            Rectangle {
                Layout.preferredWidth: 42
                Layout.preferredHeight: 42
                radius: 10
                color: tile.isLight ? Qt.rgba(0, 0, 0, 0.05) : Qt.rgba(1, 1, 1, 0.07)

                Label {
                    anchors.centerIn: parent
                    text: tile.emoji
                    font.pixelSize: 20
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2

                Label {
                    Layout.fillWidth: true
                    text: tile.title
                    font.pixelSize: 15
                    font.weight: Font.DemiBold
                    color: Material.primaryTextColor
                    elide: Text.ElideRight
                }
                Label {
                    Layout.fillWidth: true
                    text: tile.description
                    font.pixelSize: 13
                    color: Material.secondaryTextColor
                    wrapMode: Text.WordWrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                }
            }

            Label {
                visible: tile.showCheck
                text: "✓"
                font.pixelSize: 18
                font.weight: Font.Bold
                color: Material.color(Material.LightGreen)
            }
        }
    }

    background: Item {
        SPCore.RainbowGradient {
            anchors.fill: parent
            radius: 18
            running: root.visible
        }

        Rectangle {
            id: card
            anchors {
                fill: parent
                margins: 2
            }
            radius: 16
            color: SPCore.Colors.proSurface(!root.isLight)
            clip: true

            Rectangle {
                anchors.fill: parent
                radius: parent.radius
                opacity: root.isLight ? 0.25 : 0.55
                gradient: Gradient {
                    GradientStop {
                        position: 0.0
                        color: SPCore.Colors.proTint(root.isSupporter)
                    }
                    GradientStop {
                        position: 0.6
                        color: "transparent"
                    }
                }
            }

            Rectangle {
                id: glowOrb
                width: 340
                height: width
                radius: width / 2
                x: parent.width - width * 0.85
                y: (parent.height - height) / 2
                color: SPCore.Colors.proGlow(root.isSupporter)
                opacity: 0.35
                layer.enabled: true
                layer.effect: MultiEffect {
                    blurEnabled: true
                    blur: 1
                    blurMax: 64
                }

                SequentialAnimation on opacity {
                    running: root.visible
                    loops: Animation.Infinite
                    NumberAnimation {
                        to: 0.5
                        duration: 3000
                        easing.type: Easing.InOutSine
                    }
                    NumberAnimation {
                        to: 0.25
                        duration: 3000
                        easing.type: Easing.InOutSine
                    }
                }
            }

            ParticleSystem {
                id: starField
                anchors.fill: parent
                running: root.visible

                ItemParticle {
                    groups: ["streaks"]
                    fade: false
                    delegate: Rectangle {
                        width: 2
                        height: 30 + Math.random() * 90
                        radius: 1
                        rotation: 45
                        opacity: 0.25 + Math.random() * 0.55
                        gradient: Gradient {
                            GradientStop {
                                position: 0.0
                                color: "transparent"
                            }
                            GradientStop {
                                position: 1.0
                                color: root.isLight ? SPCore.Colors.proStarLight : "white"
                            }
                        }
                    }
                }

                ImageParticle {
                    groups: ["dust"]
                    source: "qrc:/qt/qml/ScreenPlay/assets/images/star.png"
                    color: root.isLight ? SPCore.Colors.proDustLight : "white"
                    alpha: 0.5
                    alphaVariation: 0.4
                }

                // A line along the top edge that runs on past the right edge, so with
                // the diagonal velocity stars enter across the full top and right sides.
                Emitter {
                    group: "streaks"
                    y: -20
                    width: parent.width + parent.height
                    height: 1
                    emitRate: 28
                    lifeSpan: 2400
                    startTime: 2400
                    velocity: AngleDirection {
                        angle: 135
                        magnitude: 900
                        magnitudeVariation: 350
                    }
                }

                Emitter {
                    group: "dust"
                    y: -20
                    width: parent.width + parent.height
                    height: 1
                    emitRate: 18
                    lifeSpan: 6000
                    startTime: 6000
                    size: 4
                    sizeVariation: 3
                    velocity: AngleDirection {
                        angle: 135
                        magnitude: 260
                        magnitudeVariation: 80
                    }
                }

                ItemParticle {
                    groups: ["emojis"]
                    delegate: Text {
                        id: flyingEmoji
                        readonly property var emojis: ["🐈", "🦄", "🍕", "☕", "🛸", "🐙", "🦆", "🍩", "👾", "🐧", "🌮", "🧦", "🥑", "🐢", "🎸", "🧀"]
                        text: emojis[Math.floor(Math.random() * emojis.length)]
                        font.pixelSize: 22 + Math.random() * 14

                        NumberAnimation on rotation {
                            from: 0
                            to: Math.random() < 0.5 ? 360 : -360
                            duration: 2500 + Math.random() * 3000
                            loops: Animation.Infinite
                        }
                    }
                }

                Emitter {
                    group: "emojis"
                    y: -40
                    width: parent.width + parent.height
                    height: 1
                    emitRate: 0.7
                    lifeSpan: 5000
                    startTime: 5000
                    velocity: AngleDirection {
                        angle: 135
                        angleVariation: 8
                        magnitude: 420
                        magnitudeVariation: 120
                    }
                }
            }
        }
    }

    contentItem: Item {
        clip: true

        RowLayout {
            spacing: 32
            anchors {
                fill: parent
                margins: 40
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 0

                Item {
                    Layout.fillHeight: true
                }

                SPCore.RainbowGradient {
                    Layout.preferredWidth: badgeLabel.implicitWidth + 28
                    Layout.preferredHeight: 28
                    radius: 14
                    running: root.visible

                    Label {
                        id: badgeLabel
                        objectName: "proPopupBadge"
                        anchors.centerIn: parent
                        text: root.isFreeBeta ? qsTr("FREE DURING BETA") : root.isSupporter ? qsTr("SCREENPLAY %1 ACTIVE").arg(root.tierName.toUpperCase()) : qsTr("SCREENPLAY PRO")
                        color: "white"
                        font.pixelSize: 12
                        font.weight: Font.Bold
                        font.letterSpacing: 1.5
                    }
                }

                Label {
                    Layout.fillWidth: true
                    Layout.topMargin: 18
                    text: root.isFreeBeta ? qsTr("ScreenPlay Pro is free during the beta") : root.isSupporter ? qsTr("Thank you for supporting ScreenPlay!") : qsTr("Keep ScreenPlay free and open source forever")
                    color: Material.primaryTextColor
                    font.pixelSize: 32
                    font.weight: Font.Bold
                    wrapMode: Text.WordWrap
                    lineHeight: 1.1
                }

                Label {
                    Layout.fillWidth: true
                    Layout.topMargin: 10
                    textFormat: Text.StyledText
                    text: root.isFreeBeta ? qsTr("All Pro features are free for everyone until the 1.0 release, and <b>will always be free on %1 Linux</b>. After that, %2 Windows and %3 macOS users can get ScreenPlay Pro to keep them, or <b>compile ScreenPlay yourself for free</b>.").arg(root.linuxIcon).arg(root.windowsIcon).arg(root.appleIcon) : root.isSupporter ? qsTr("Your %1 license keeps ScreenPlay free and open source for everyone. Enjoy everything it unlocks.").arg(root.tierName) : qsTr("Your Pro upgrade directly funds continuous development. All Pro features are <b>always free on %1 Linux</b>. %2 Windows and %3 macOS users can get ScreenPlay Pro, or <b>compile ScreenPlay yourself for free</b>.").arg(root.linuxIcon).arg(root.windowsIcon).arg(root.appleIcon)
                    color: Material.secondaryTextColor
                    font.pixelSize: 16
                    wrapMode: Text.WordWrap
                }

                Label {
                    Layout.fillWidth: true
                    Layout.topMargin: 6
                    text: qsTr("🗓️ Not a new project: ScreenPlay has been in steady development and support since its first commit in March 2017.")
                    color: Material.secondaryTextColor
                    font.pixelSize: 14
                    wrapMode: Text.WordWrap
                }

                GridLayout {
                    id: featureGrid
                    Layout.fillWidth: true
                    Layout.topMargin: 24
                    columns: root.width > 760 ? 2 : 1
                    columnSpacing: 12
                    rowSpacing: 12

                    FeatureTile {
                        emoji: "🎮"
                        title: qsTr("Interactive 3D wallpapers")
                        description: qsTr("Create and run your own Godot Engine 4 wallpapers")
                        isLight: root.isLight
                        showCheck: root.isSupporter
                        blurSource: card
                    }
                    FeatureTile {
                        emoji: "📅"
                        title: qsTr("Smart Timeline")
                        description: qsTr("Wallpapers that change with the time of day")
                        isLight: root.isLight
                        showCheck: root.isSupporter
                        blurSource: card
                    }
                    FeatureTile {
                        emoji: "⚡"
                        title: qsTr("Tune 3D rendering")
                        description: qsTr("Set the FPS, render scale and FSR upscaling of 3D wallpapers")
                        isLight: root.isLight
                        showCheck: root.isSupporter
                        blurSource: card
                    }
                    FeatureTile {
                        emoji: "💖"
                        title: qsTr("Independent open source")
                        description: qsTr("Directly supports ScreenPlay's development")
                        isLight: root.isLight
                        showCheck: root.isSupporter
                        blurSource: card
                    }
                    FeatureTile {
                        emoji: "💝"
                        Layout.columnSpan: featureGrid.columns
                        title: qsTr("One time payment")
                        description: qsTr("No subscription, yours forever")
                        isLight: root.isLight
                        showCheck: root.isSupporter
                        blurSource: card
                    }
                }

                RowLayout {
                    visible: !root.isSupporter || root.isFreeBeta
                    Layout.topMargin: 28
                    spacing: 8

                    Button {
                        visible: !root.isFreeBeta
                        text: qsTr("🚀 Get ScreenPlay Pro")
                        highlighted: true
                        onClicked: Qt.openUrlExternally("https://screen-play.app/")
                    }
                    Button {
                        flat: true
                        text: qsTr("Build it yourself for free")
                        onClicked: Qt.openUrlExternally("https://kelteseth.gitlab.io/ScreenPlayDocs/building-screenplay/")
                    }
                    Button {
                        flat: true
                        text: root.isFreeBeta ? qsTr("Close") : qsTr("Not right now")
                        onClicked: root.close()
                    }
                }

                Item {
                    Layout.fillHeight: true
                }
            }

            Item {
                Layout.preferredWidth: 240
                Layout.fillHeight: true
                visible: root.width > 760

                Image {
                    id: ship
                    width: 220
                    height: width
                    anchors.centerIn: parent
                    anchors.verticalCenterOffset: floatOffset
                    source: "qrc:/qt/qml/ScreenPlay/assets/images/rocket_3d.png"
                    fillMode: Image.PreserveAspectFit
                    smooth: true
                    mipmap: true

                    property real floatOffset: 0

                    SequentialAnimation {
                        running: root.visible
                        loops: Animation.Infinite

                        ParallelAnimation {
                            NumberAnimation {
                                target: ship
                                property: "floatOffset"
                                from: -8
                                to: 8
                                duration: 1800
                                easing.type: Easing.InOutSine
                            }
                            NumberAnimation {
                                target: ship
                                property: "rotation"
                                from: -3
                                to: 3
                                duration: 1800
                                easing.type: Easing.InOutSine
                            }
                        }
                        ParallelAnimation {
                            NumberAnimation {
                                target: ship
                                property: "floatOffset"
                                from: 8
                                to: -8
                                duration: 1800
                                easing.type: Easing.InOutSine
                            }
                            NumberAnimation {
                                target: ship
                                property: "rotation"
                                from: 3
                                to: -3
                                duration: 1800
                                easing.type: Easing.InOutSine
                            }
                        }
                    }
                }
            }
        }

        ToolButton {
            width: 36
            height: width
            icon.width: 14
            icon.height: 14
            icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/font-awsome/close.svg"
            icon.color: Material.iconColor
            onClicked: root.close()

            anchors {
                top: parent.top
                right: parent.right
                margins: 8
            }
        }
    }
}
