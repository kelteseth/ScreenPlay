// SPDX-License-Identifier: BSD-3-Clause
import QtQuick
import QtQuick.Layouts
import ScreenPlaySysInfo

// Live download/upload throughput for the primary network interface.
// NetworkInterface already exposes bytes-per-second, so this widget just
// formats the numbers and keeps a short rolling history for the sparklines.
Item {
    id: root
    implicitWidth: 460
    implicitHeight: 260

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
        radius: 12
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 22
        spacing: 16

        RowLayout {
            Layout.fillWidth: true
            Text {
                text: net.name !== "" ? net.name : "Network"
                color: "white"
                font.pixelSize: 16
                font.weight: Font.DemiBold
                elide: Text.ElideRight
                Layout.fillWidth: true
            }
            Rectangle {
                width: 10
                height: 10
                radius: 5
                color: net.isActive ? root.downColor : "#555b66"
                Layout.alignment: Qt.AlignVCenter
            }
        }

        Row {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 16
            SpeedStat {
                width: (parent.width - 16) / 2
                height: parent.height
                label: "↓ Download"
                value: root.humanRate(net.downloadSpeed)
                accent: root.downColor
                graph: downGraph
            }
            SpeedStat {
                width: (parent.width - 16) / 2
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
            spacing: 6
            Text {
                text: stat.label
                color: stat.accent
                font.pixelSize: 13
            }
            Text {
                text: stat.value
                color: "white"
                font.pixelSize: 26
                font.weight: Font.Light
            }
            Canvas {
                id: spark
                width: stat.width
                height: stat.height - 70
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
