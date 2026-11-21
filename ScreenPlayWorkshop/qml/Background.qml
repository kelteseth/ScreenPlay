import QtQuick
import QtQuick.Controls.Material
import QtQuick.Effects
import QtQuick.Shapes
import ScreenPlayCore as SPCore

Rectangle {
    id: root

    /*! Exposes the stable committed image for external ShaderEffectSource
        consumers such as the ImageBlurContainer. */
    property alias image: bgCurrent.imageItem

    property string backgroundImage: ""
    property int imageOffsetTop: 0
    property int stackViewDepth: 0

    /*! True while a crossfade transition between two background images is
        running. Bind ImageBlurContainer.backgroundTransitioning to this so
        the blur stays up-to-date during the animation. */
    readonly property bool transitioning: transitionAnim.running || introAnim.running

    property real introScale: 1
    property real introOffset: 0
    // Scales the vignette gradient; smaller pulls the vignette further in.
    property real vignetteReveal: 1
    // What the banner image fades into at its bottom edge, and what the page
    // shows below it.
    readonly property color baseColor: Material.theme === Material.Dark ? SPCore.Colors.workshopDark : Material.backgroundColor

    function startTransition() {
        if (bgNext.source === "")
            return
        if (bgCurrent.source === "")
            introAnim.restart()
        else
            transitionAnim.restart()
    }

    function commitNext() {
        bgCurrent.source = bgNext.source
        bgCurrent.opacity = 1
        bgNext.opacity = 0
        bgNext.source = ""
    }

    onStackViewDepthChanged: {
        root.state = stackViewDepth > 1 ? "backgroundBlur" : "backgroundImage"
    }

    color: root.baseColor
    onImageOffsetTopChanged: {
        if ((imageOffsetTop * -1) >= 200) {
            root.state = "backgroundColor"
        } else {
            if (root.state !== "backgroundImage")
                root.state = "backgroundImage"
        }
    }

    onBackgroundImageChanged: {
        if (backgroundImage === "") {
            transitionAnim.stop()
            introAnim.stop()
            root.introScale = 1
            root.introOffset = 0
            root.vignetteReveal = 1
            bgNext.source = ""
            bgNext.opacity = 0
            bgCurrent.source = ""
            bgCurrent.opacity = 0
            root.state = ""
            return
        }
        // A changed source starts the fade from onStatusChanged once the image
        // has loaded, so remote images don't fade in on an empty frame.
        const unchanged = bgNext.source === backgroundImage
        bgNext.source = backgroundImage
        if (unchanged && bgNext.imageItem.status === Image.Ready)
            root.startTransition()
        if (root.state === "")
            root.state = "backgroundImage"
    }

    /*! \brief Pure visual container: a single image with a gradient overlay.
        All transition logic lives in Background.qml which manages two
        instances (bgCurrent / bgNext) and switches between them. */
    component FadeImage: Item {
        id: fadeRoot

        property string source: ""
        // Exposes the inner Image for MultiEffect sourcing.
        property alias imageItem: img
        required property int offsetTop
        required property color fadeColor

        Image {
            id: img

            height: img.sourceSize.height
            source: fadeRoot.source
            mipmap: true

            anchors {
                top: parent.top
                topMargin: fadeRoot.offsetTop
                left: parent.left
                right: parent.right
            }

            Rectangle {
                anchors.fill: parent
                z: 4

                gradient: Gradient {
                    GradientStop {
                        position: 0
                        color: Qt.alpha(fadeRoot.fadeColor, 0)
                    }

                    GradientStop {
                        position: 0.4
                        color: Qt.alpha(fadeRoot.fadeColor, 0)
                    }

                    GradientStop {
                        position: 0.75
                        color: Qt.alpha(fadeRoot.fadeColor, 0.5)
                    }

                    GradientStop {
                        position: 1
                        color: fadeRoot.fadeColor
                    }
                }
            }
        }
    }

    Image {
        id: maskSource

        visible: false
        source: "qrc:/qt/qml/ScreenPlayWorkshop/assets/images/mask_workshop.png"
    }

    // Only rendered through the effect layers below, which composite it into
    // a sharp centre, a blurred ring and the mood color at the window edges.
    Item {
        id: imageStack

        visible: false
        anchors.fill: parent

        // Stable committed layer. Always holds the last fully-transitioned image.
        FadeImage {
            id: bgCurrent

            offsetTop: root.imageOffsetTop
            fadeColor: root.baseColor
            opacity: 0
            scale: root.introScale
            anchors.fill: parent

            transform: Translate {
                y: root.introOffset
            }
        }

        // Incoming layer. Fades in over bgCurrent during a transition.
        FadeImage {
            id: bgNext

            offsetTop: root.imageOffsetTop
            fadeColor: root.baseColor
            opacity: 0
            scale: root.introScale
            anchors.fill: parent

            transform: Translate {
                y: root.introOffset
            }
        }
    }

    Connections {
        target: bgNext.imageItem

        function onStatusChanged() {
            const status = bgNext.imageItem.status
            if (status === Image.Ready || status === Image.Error)
                root.startTransition()
        }
    }

    ShaderEffectSource {
        id: vignetteSource

        sourceItem: imageStack
        textureSize: Qt.size(Math.max(1, imageStack.width / 2), Math.max(1, imageStack.height / 2))
        visible: false
        anchors.fill: imageStack
    }

    Item {
        id: vignetteMask

        visible: false
        layer.enabled: true
        anchors.fill: parent

        // A disk drawn as a circle in a square and squashed, so it follows the
        // window's aspect ratio and fades out towards the corners.
        Shape {
            id: vignetteShape

            width: vignetteMask.width
            height: vignetteMask.width
            y: (vignetteMask.height - height) / 2

            transform: Scale {
                origin.x: vignetteShape.width / 2
                origin.y: vignetteShape.height / 2
                yScale: vignetteMask.height / Math.max(1, vignetteMask.width)
            }

            ShapePath {
                strokeWidth: -1

                fillGradient: RadialGradient {
                    centerX: vignetteShape.width / 2
                    centerY: vignetteShape.height / 2
                    centerRadius: vignetteShape.width * Math.SQRT1_2
                    focalX: centerX
                    focalY: centerY
                    focalRadius: 0

                    // Edge midpoints sit at 0.71, the corners at 1.
                    GradientStop {
                        position: 0.55 * root.vignetteReveal
                        color: "white"
                    }

                    GradientStop {
                        position: root.vignetteReveal
                        color: "transparent"
                    }
                }

                PathRectangle {
                    width: vignetteShape.width
                    height: vignetteShape.height
                }
            }
        }
    }

    // A 16x9 render of the image with mipmapping is effectively its average
    // color per region: the mood the vignette tints the edges with.
    ShaderEffectSource {
        id: moodSource

        sourceItem: imageStack
        textureSize: Qt.size(16, 9)
        visible: false
        anchors.fill: imageStack
    }

    // The vignette color everything fades into towards the edges. Contrast
    // drives it away from mid grey (dark images get darker edges, light ones
    // lighter) and saturation deepens colored ones.
    MultiEffect {
        id: moodField

        anchors.fill: imageStack
        source: moodSource
        visible: root.backgroundImage !== ""
        autoPaddingEnabled: false
        blurEnabled: true
        blurMax: 64
        blur: 1
        saturation: 0.35
        contrast: 0.25
        brightness: -0.05
        z: 1
    }

    // MultiEffect maps mask alpha through
    // smoothstep(min * (1 + spread) - spread, min * (1 + spread), alpha),
    // which sets the band of the disk gradient each layer fades out over.
    MultiEffect {
        id: edgeBlur

        anchors.fill: imageStack
        source: vignetteSource
        visible: root.backgroundImage !== ""
        // Without padding the blur clamps to the image border instead of
        // fading into transparent, which would leave a dark rim on light images.
        autoPaddingEnabled: false
        blurEnabled: true
        blurMax: 32
        blur: 1
        maskEnabled: true
        maskSource: vignetteMask
        // Fades out where the disk alpha drops from 0.3 to 0.
        maskThresholdMin: 0.23
        maskSpreadAtMin: 0.3
        z: 2
    }

    MultiEffect {
        id: sharpCenter

        anchors.fill: imageStack
        source: imageStack
        visible: root.backgroundImage !== ""
        autoPaddingEnabled: false
        maskEnabled: true
        maskSource: vignetteMask
        // Fades out where the disk alpha drops from 0.8 to 0.4.
        maskThresholdMin: 0.57
        maskSpreadAtMin: 0.4
        z: 3
    }

    // Persistent blur used by backgroundBlur / backgroundColor states.
    MultiEffect {
        id: blur

        anchors.fill: imageStack
        source: bgCurrent.imageItem
        blurEnabled: true
        blurMax: 64
        blur: 0.25
        autoPaddingEnabled: true
        opacity: 0
        z: 4
    }

    // Tint overlay for backgroundColor / backgroundBlur states.
    Rectangle {
        id: bgColor

        color: root.baseColor
        opacity: 0
        anchors.fill: parent
        z: 5
    }

    // NumberAnimation, not OpacityAnimator: animators run on the render thread
    // and the effect layers sampling imageStack only saw the final value.
    ParallelAnimation {
        id: transitionAnim

        NumberAnimation {
            target: bgCurrent
            property: "opacity"
            from: bgCurrent.opacity
            to: 0
            duration: 400
        }

        NumberAnimation {
            target: bgNext
            property: "opacity"
            from: 0
            to: 1
            duration: 400
        }

        onFinished: root.commitNext()
    }

    ParallelAnimation {
        id: introAnim

        NumberAnimation {
            target: bgNext
            property: "opacity"
            from: 0
            to: 1
            duration: 700
            easing.type: Easing.OutCubic
        }

        NumberAnimation {
            target: root
            property: "introOffset"
            from: 24
            to: 0
            duration: 1100
            easing.type: Easing.OutQuint
        }

        NumberAnimation {
            target: root
            property: "introScale"
            from: 0.94
            to: 1
            duration: 1100
            easing.type: Easing.OutQuint
        }

        NumberAnimation {
            target: root
            property: "vignetteReveal"
            from: 0.74
            to: 1
            duration: 1300
            easing.type: Easing.OutCubic
        }

        onFinished: root.commitNext()
    }

    states: [
        State {
            name: ""

            PropertyChanges {
                target: bgColor
                opacity: 0
            }

            PropertyChanges {
                target: blur
                opacity: 0
            }
        },
        State {
            name: "backgroundImage"

            PropertyChanges {
                target: bgColor
                opacity: 0
            }

            PropertyChanges {
                target: blur
                opacity: 0
                blur: 0.25
            }
        },
        State {
            name: "backgroundColor"

            PropertyChanges {
                target: bgColor
                opacity: 0.4
            }

            PropertyChanges {
                target: blur
                opacity: 1
                blur: 0.25
            }
        },
        State {
            name: "backgroundBlur"

            PropertyChanges {
                target: bgColor
                opacity: 0.5
            }

            PropertyChanges {
                target: blur
                opacity: 1
                blur: 1.0
            }
        }
    ]
    transitions: [
        Transition {
            from: ""
            to: "backgroundImage"
            reversible: true

            PropertyAnimation {
                targets: [bgColor, blur]
                duration: 500
                easing.type: Easing.InOutQuart
                property: "opacity"
            }
        },
        Transition {
            from: "backgroundImage"
            to: "backgroundColor"
            reversible: true

            PropertyAnimation {
                targets: [bgColor, blur]
                duration: 600
                easing.type: Easing.InOutQuad
                property: "opacity"
            }
        },
        Transition {
            from: "backgroundImage"
            to: "backgroundBlur"
            reversible: true

            PropertyAnimation {
                targets: [bgColor, blur]
                duration: 120
                easing.type: Easing.InOutQuart
                property: "opacity"
            }

            PropertyAnimation {
                target: blur
                duration: 120
                easing.type: Easing.InOutQuart
                property: "blur"
            }
        }
    ]
}
