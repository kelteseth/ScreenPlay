// SPDX-License-Identifier: BSD-3-Clause
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import QtQuick.Controls.Material
import ScreenPlaySysInfo

Item {
    id: root
    // Design size this widget was laid out for. Every hard-coded dimension
    // below is multiplied by scaleFactor so the widget stays proportional
    // when the user resizes it.
    readonly property real designWidth: 1200
    readonly property real designHeight: 600
    readonly property real scaleFactor: (width > 0 && height > 0) ? Math.min(width / designWidth, height / designHeight) : 1

    implicitWidth: designWidth
    implicitHeight: designHeight

    Material.theme: Material.Dark
    Material.accent: Material.DeepOrange

    property color accentColor: Material.secondaryTextColor
    property string fontFamily: "Arial"
    property int fontPointSize: Math.max(1, Math.round(14 * root.scaleFactor))

    SysInfo {
        id: sysInfo
    }

    IpAddress {
        id: ipAddress
    }

    function stringListToString(list) {
        let out = ""
        for (var i = 0; i < list.length; i++) {
            out += "\n" + list[i]
        }
        return out
    }

    RowLayout {
        id: wrapper
        spacing: Math.round(40 * root.scaleFactor)
        anchors.centerIn: parent
        ColumnLayout {
            id: wrapperLeft
            Layout.preferredWidth: Math.round(500 * root.scaleFactor)

            ColumnLayout {
                spacing: Math.round(10 * root.scaleFactor)
                Item {
                    Layout.fillWidth: true
                }
                Text {
                    text: "Private Addresses"
                    color: root.accentColor
                    font {
                        pointSize: Math.max(1, Math.round(24 * root.scaleFactor))
                        family: root.fontFamily
                    }
                }
                Text {
                    text: root.stringListToString(ipAddress.privateIpV4AddressList)
                    color: root.accentColor
                    font {
                        pointSize: Math.max(1, Math.round(16 * root.scaleFactor))
                        family: "Fira Code"
                    }
                }
                Text {
                    text: root.stringListToString(ipAddress.privateIpV6AddressList)
                    color: root.accentColor
                    font {
                        pointSize: Math.max(1, Math.round(16 * root.scaleFactor))
                        family: "Fira Code"
                    }
                }
                Item {
                    Layout.fillWidth: true
                }

                Rectangle {
                    color: root.accentColor
                    Layout.preferredHeight: Math.max(1, Math.round(3 * root.scaleFactor))
                    Layout.fillWidth: true
                }
                Item {
                    Layout.fillWidth: true
                }
                Text {
                    text: "Public Addresses"
                    color: root.accentColor
                    font {
                        pointSize: Math.max(1, Math.round(24 * root.scaleFactor))
                        family: root.fontFamily
                    }
                }

                Text {
                    text: ipAddress.publicIpV4Address
                    color: root.accentColor
                    font {
                        pointSize: Math.max(1, Math.round(16 * root.scaleFactor))
                        family: root.fontFamily
                    }
                }
                Text {
                    text: ipAddress.publicIpV6Address
                    color: root.accentColor
                    font {
                        pointSize: Math.max(1, Math.round(16 * root.scaleFactor))
                        family: root.fontFamily
                    }
                }
            }
        }
        Rectangle {
            color: root.accentColor
            Layout.preferredHeight: Math.round(600 * root.scaleFactor)
            width: Math.max(1, Math.round(3 * root.scaleFactor))
        }
        ColumnLayout {
            id: wrapperRight
            spacing: Math.round(20 * root.scaleFactor)
            Layout.preferredWidth: Math.round(500 * root.scaleFactor)
            Text {
                id: txtGPU
                text: "GPU"
                color: root.accentColor
                font.family: root.fontFamily
                font.pointSize: Math.max(1, Math.round(36 * root.scaleFactor))
                horizontalAlignment: Text.AlignHCenter
            }

            RowLayout {
                Text {
                    text: sysInfo.gpu.vendor
                    color: root.accentColor
                    horizontalAlignment: Text.AlignHCenter
                    font {
                        pointSize: Math.max(1, Math.round(16 * root.scaleFactor))
                        family: "Fira Code"
                    }
                }
                Text {
                    text: sysInfo.gpu.name
                    color: root.accentColor
                    horizontalAlignment: Text.AlignHCenter
                    font {
                        pointSize: Math.max(1, Math.round(16 * root.scaleFactor))
                        family: root.fontFamily
                    }
                }
            }

            Text {
                id: txtUptime
                text: "UPTIME"
                color: root.accentColor
                font.family: root.fontFamily
                font.pointSize: Math.max(1, Math.round(36 * root.scaleFactor))
                horizontalAlignment: Text.AlignHCenter
            }

            RowLayout {
                id: valuesLayout
                spacing: Math.round(20 * root.scaleFactor)
                Text {
                    text: "DAYS " + sysInfo.uptime.days
                    color: root.accentColor
                    font.family: root.fontFamily
                    font.pointSize: root.fontPointSize
                }
                Text {
                    text: "HOURS " + sysInfo.uptime.hours
                    color: root.accentColor
                    font.family: root.fontFamily
                    font.pointSize: root.fontPointSize
                }
                Text {
                    text: "MINUTES " + sysInfo.uptime.minutes
                    color: root.accentColor
                    font.family: root.fontFamily
                    font.pointSize: root.fontPointSize
                }

                Text {
                    id: txtSeconds
                    text: "SECONDS " + sysInfo.uptime.seconds
                    color: root.accentColor
                    font.family: root.fontFamily
                    font.pointSize: root.fontPointSize
                }
            }
            Text {
                id: txtCPU
                text: "CPU"
                color: root.accentColor
                font.family: root.fontFamily
                font.pointSize: Math.max(1, Math.round(36 * root.scaleFactor))
                horizontalAlignment: Text.AlignHCenter
            }
            RowLayout {
                spacing: Math.round(10 * root.scaleFactor)
                Layout.preferredWidth: Math.round(300 * root.scaleFactor)
                Text {
                    id: txtCPUValue
                    text: Math.floor(sysInfo.cpu.usage)
                    color: root.accentColor
                    font.family: root.fontFamily
                    font.pointSize: root.fontPointSize
                    width: Math.round(70 * root.scaleFactor)
                }
                ProgressBar {
                    from: 0
                    to: 100
                    value: Math.floor(sysInfo.cpu.usage)
                    Layout.fillWidth: true
                }
            }

            Text {
                id: txtStorage
                text: "STORAGE"
                color: root.accentColor
                font.family: root.fontFamily
                font.pointSize: Math.max(1, Math.round(36 * root.scaleFactor))
                horizontalAlignment: Text.AlignHCenter
            }

            ListView {
                id: storageListView
                Layout.fillWidth: true
                Layout.preferredHeight: Math.round(100 * root.scaleFactor)
                model: sysInfo.storage
                delegate: Item {
                    width: Math.round(500 * root.scaleFactor)
                    height: Math.round(40 * root.scaleFactor)
                    RowLayout {
                        spacing: Math.round(10 * root.scaleFactor)
                        width: Math.round(500 * root.scaleFactor)

                        Text {
                            id: txtStorageName
                            text: name
                            color: root.accentColor
                            font.family: root.fontFamily
                            font.pointSize: root.fontPointSize
                            width: Math.round(70 * root.scaleFactor)
                        }
                        ProgressBar {
                            from: 0
                            to: bytesTotal
                            value: bytesAvailable
                            Layout.fillWidth: true
                        }
                    }
                }
            }
        }
    }
}
