// SPDX-License-Identifier: BSD-3-Clause
import QtQuick
import QtQuick.Layouts
import ScreenPlaySysInfo

// Live download/upload throughput for the primary network interface.
// NetworkInterface already exposes bytes-per-second, so this widget just
// formats the numbers and keeps a short rolling history for the sparklines.
Item {
    id: root
    // Design size this widget was laid out for. Every hard-coded dimension
    // below is multiplied by scaleFactor so the widget stays proportional
    // when the user resizes it.
    readonly property real designWidth: 460
    readonly property real designHeight: 260
    readonly property real scaleFactor: (width > 0 && height > 0) ? Math.min(width / designWidth, height / designHeight) : 1

    implicitWidth: designWidth
    implicitHeight: designHeight

    property color downColor: "#2ee6a6"
    property color upColor: "#ff8a5c"

    function humanRate(bytesPerSec) {
        var v = bytesPerSec;
        var units = ["B/s", "KB/s", "MB/s", "GB/s"];
        var i = 0;
        while (v >= 1024 && i < units.length - 1) {
            v /= 1024;
            i++;
        }
        return v.toFixed(v < 10 && i > 0 ? 1 : 0) + " " + units[i];
    }

    NetworkInterface {
        id: net
        onStatsChanged: {
            downGraph.push(net.downloadSpeed);
            upGraph.push(net.uploadSpeed);
        }
    }

    Rectangle {
        anchors.fill: parent
        color: "#0d1117"
        radius: Math.round(12 * root.scaleFactor)
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Math.round(22 * root.scaleFactor)
        spacing: Math.round(16 * root.scaleFactor)

        RowLayout {
            Layout.fillWidth: true
            Text {
                text: net.name !== "" ? net.name : "Network"
                color: "white"
                font.pixelSize: Math.max(1, Math.round(16 * root.scaleFactor))
                font.weight: Font.DemiBold
                elide: Text.ElideRight
                Layout.fillWidth: true
            }
            Rectangle {
                width: Math.round(10 * root.scaleFactor)
                height: width
                radius: width / 2
                color: net.isActive ? root.downColor : "#555b66"
                Layout.alignment: Qt.AlignVCenter
            }
        }

        Row {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: Math.round(16 * root.scaleFactor)
            SpeedStat {
                width: (parent.width - Math.round(16 * root.scaleFactor)) / 2
                height: parent.height
                label: "↓ Download"
                value: root.humanRate(net.downloadSpeed)
                accent: root.downColor
                graph: downGraph
            }
            SpeedStat {
                width: (parent.width - Math.round(16 * root.scaleFactor)) / 2
                height: parent.height
                label: "↑ Upload"
                value: root.humanRate(net.uploadSpeed)
                accent: root.upColor
                graph: upGraph
            }
        }
    }

    // Tiny ring buffers backing the sparklines.
    QtObject {
        id: downGraph
        property var samples: []
        function push(v) {
            var arr = samples;
            arr.push(v);
            if (arr.length > 60)
                arr.shift();
            // Reassign a new array so the samplesChanged property signal fires.
            samples = arr.slice();
        }
    }
    QtObject {
        id: upGraph
        property var samples: []
        function push(v) {
            var arr = samples;
            arr.push(v);
            if (arr.length > 60)
                arr.shift();
            // Reassign a new array so the samplesChanged property signal fires.
            samples = arr.slice();
        }
    }

    component SpeedStat: Item {
        id: stat
        property string label
        property string value
        property color accent
        property var graph

        Column {
            anchors.fill: parent
            spacing: Math.round(6 * root.scaleFactor)
            Text {
                text: stat.label
                color: stat.accent
                font.pixelSize: Math.max(1, Math.round(13 * root.scaleFactor))
            }
            Text {
                text: stat.value
                color: "white"
                font.pixelSize: Math.max(1, Math.round(26 * root.scaleFactor))
                font.weight: Font.Light
            }
            Canvas {
                id: spark
                width: stat.width
                height: Math.max(0, stat.height - Math.round(70 * root.scaleFactor))
                Connections {
                    target: stat.graph
                    function onSamplesChanged() {
                        spark.requestPaint();
                    }
                }
                onPaint: {
                    var ctx = getContext("2d");
                    ctx.reset();
                    var s = stat.graph.samples;
                    if (s.length < 2)
                        return;
                    var max = 1;
                    for (var i = 0; i < s.length; i++)
                        max = Math.max(max, s[i]);
                    ctx.beginPath();
                    for (var j = 0; j < s.length; j++) {
                        var x = j / (s.length - 1) * width;
                        var y = height - (s[j] / max) * height;
                        if (j === 0)
                            ctx.moveTo(x, y);
                        else
                            ctx.lineTo(x, y);
                    }
                    ctx.strokeStyle = stat.accent;
                    ctx.lineWidth = 2;
                    ctx.stroke();
                    ctx.lineTo(width, height);
                    ctx.lineTo(0, height);
                    ctx.closePath();
                    // Aurora fill: fade the accent down to transparent instead
                    // of a flat translucent block.
                    var c = stat.accent;
                    var rgb = Math.round(c.r * 255) + "," + Math.round(c.g * 255) + "," + Math.round(c.b * 255);
                    var grad = ctx.createLinearGradient(0, 0, 0, height);
                    grad.addColorStop(0, "rgba(" + rgb + ",0.4)");
                    grad.addColorStop(1, "rgba(" + rgb + ",0.0)");
                    ctx.fillStyle = grad;
                    ctx.fill();
                }
            }
        }
    }
}
