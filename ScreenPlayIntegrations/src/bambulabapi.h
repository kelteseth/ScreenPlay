// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <QByteArray>
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

#include <cmath>
#include <optional>

// The local MQTT interface of Bambu Lab printers. Each printer runs its own
// broker on port 8883, with a self-signed certificate, user "bblp" and the
// LAN access code from the printer's screen as password. It reports on
// device/<serial>/report and takes commands on device/<serial>/request.
namespace BambuLabApi {

inline constexpr auto service = "bambulab";
inline constexpr quint16 port = 8883;
inline constexpr auto username = "bblp";
// Printers announce themselves with SSDP NOTIFY broadcasts to this port.
inline constexpr quint16 discoveryPort = 2021;

inline QString reportTopic(const QString& serial)
{
    return QString("device/%1/report").arg(serial);
}

inline QString requestTopic(const QString& serial)
{
    return QString("device/%1/request").arg(serial);
}

// P1 and A1 printers only send what changed, so a client asks once for the
// full state. Asking often makes the P1 series stutter while printing.
inline QByteArray pushAllRequest()
{
    return R"({"pushing":{"sequence_id":"0","command":"pushall"}})";
}

inline QByteArray versionRequest()
{
    return R"({"info":{"sequence_id":"0","command":"get_version"}})";
}

// The model codes printers report in their SSDP announcement, the "model_id"
// of each machine in Bambu Studio's resources/profiles/BBL/machine. Older X1
// firmware announces the "3DPrinter-" names instead.
inline QString modelName(const QString& code)
{
    static const QHash<QString, QString> names {
        { "BL-P001", "X1 Carbon" },
        { "3DPrinter-X1-Carbon", "X1 Carbon" },
        { "BL-P002", "X1" },
        { "3DPrinter-X1", "X1" },
        { "C13", "X1E" },
        { "N6", "X2D" },
        { "C11", "P1P" },
        { "C12", "P1S" },
        { "N7", "P2S" },
        { "N1", "A1 mini" },
        { "N2S", "A1" },
        { "N9", "A2L" },
        { "O1D", "H2D" },
        { "O1E", "H2D Pro" },
        { "O1S", "H2S" },
        { "O1C2", "H2C" },
    };
    return names.value(code, code);
}

struct DiscoveredPrinter {
    QString serial;
    QString host;
    QString name;
    QString model;
};

// A NOTIFY looks like an HTTP header block: "Location" is the printer's
// address, "USN" its serial number.
inline std::optional<DiscoveredPrinter> parseDiscovery(const QByteArray& datagram)
{
    QHash<QString, QString> headers;
    for (const QByteArray& line : datagram.split('\n')) {
        const qsizetype colon = line.indexOf(':');
        if (colon > 0)
            headers.insert(QString::fromUtf8(line.left(colon)).trimmed().toLower(), QString::fromUtf8(line.mid(colon + 1)).trimmed());
    }
    if (!headers.value("nt").startsWith("urn:bambulab-com:device:3dprinter"))
        return std::nullopt;
    DiscoveredPrinter printer {
        .serial = headers.value("usn"),
        .host = headers.value("location"),
        .name = headers.value("devname.bambu.com"),
        .model = modelName(headers.value("devmodel.bambu.com")),
    };
    if (printer.serial.isEmpty() || printer.host.isEmpty())
        return std::nullopt;
    return printer;
}

// Merges a report into the state so far. Objects are merged key by key, so a
// delta that only carries the nozzle temperature keeps everything else;
// anything else, arrays included, is replaced.
inline void merge(QJsonObject& state, const QJsonObject& delta)
{
    for (auto it = delta.begin(); it != delta.end(); ++it) {
        if (it.value().isObject() && state.value(it.key()).isObject()) {
            QJsonObject child = state.value(it.key()).toObject();
            merge(child, it.value().toObject());
            state.insert(it.key(), child);
        } else {
            state.insert(it.key(), it.value());
        }
    }
}

// Several numbers arrive as strings, depending on model and firmware.
inline std::optional<double> number(const QJsonValue& value)
{
    if (value.isDouble())
        return value.toDouble();
    bool ok = false;
    const double parsed = value.toString().toDouble(&ok);
    return ok ? std::optional(parsed) : std::nullopt;
}

inline QString printState(const QString& gcodeState)
{
    if (gcodeState == "IDLE" || gcodeState == "INIT")
        return "idle";
    if (gcodeState == "PREPARE" || gcodeState == "SLICING")
        return "preparing";
    if (gcodeState == "RUNNING")
        return "printing";
    if (gcodeState == "PAUSE")
        return "paused";
    if (gcodeState == "FINISH")
        return "finished";
    if (gcodeState == "FAILED")
        return "failed";
    return { };
}

// What the printer is busy with besides printing, from "stg_cur".
inline QString stageText(int stage)
{
    static const QHash<int, QString> stages {
        { 1, "Auto bed leveling" },
        { 2, "Heatbed preheating" },
        { 3, "Vibration compensation" },
        { 4, "Changing filament" },
        { 5, "Paused" },
        { 6, "Filament runout" },
        { 7, "Heating hotend" },
        { 8, "Calibrating extrusion" },
        { 9, "Scanning bed surface" },
        { 10, "Inspecting first layer" },
        { 11, "Identifying build plate" },
        { 12, "Calibrating micro lidar" },
        { 13, "Homing toolhead" },
        { 14, "Cleaning nozzle tip" },
        { 15, "Checking extruder temperature" },
        { 16, "Paused by the user" },
        { 17, "Front cover fell off" },
        { 18, "Calibrating micro lidar" },
        { 19, "Calibrating extrusion flow" },
        { 20, "Nozzle temperature malfunction" },
        { 21, "Heatbed temperature malfunction" },
        { 22, "Unloading filament" },
        { 23, "Paused, skipped step" },
        { 24, "Loading filament" },
        { 25, "Calibrating motor noise" },
        { 26, "AMS lost" },
        { 27, "Heatbreak fan too slow" },
        { 28, "Chamber temperature error" },
        { 29, "Cooling chamber" },
        { 30, "Paused by G-code" },
        { 31, "Motor noise showoff" },
        { 32, "Nozzle covered with filament" },
        { 33, "Cutter error" },
        { 34, "First layer error" },
        { 35, "Nozzle clog" },
    };
    return stages.value(stage);
}

// "FF6A13FF" (RRGGBBAA) to "#ff6a13".
inline QString trayColor(const QString& rgba)
{
    return rgba.size() >= 6 ? "#" + rgba.left(6).toLower() : QString();
}

inline QVariantMap tray(const QJsonObject& tray, int unit, bool active)
{
    const std::optional<double> remain = number(tray.value("remain"));
    return {
        { "unit", unit },
        { "slot", tray.value("id").toString().toInt() },
        { "type", tray.value("tray_type").toString() },
        { "name", tray.value("tray_sub_brands").toString() },
        { "color", trayColor(tray.value("tray_color").toString()) },
        // -1 when the printer cannot tell, as for spools without an RFID tag.
        { "remain", remain && *remain >= 0 ? static_cast<int>(*remain) : -1 },
        { "active", active },
        { "empty", tray.value("tray_type").toString().isEmpty() },
    };
}

// The filament slots of every AMS unit, then the external spool as unit -1.
inline QVariantList trays(const QJsonObject& print)
{
    QVariantList list;
    const QJsonObject ams = print.value("ams").toObject();
    // "tray_now" counts slots across units, four per unit: 5 is unit 1 slot 1.
    // 254 is the external spool and 255 nothing loaded.
    const int now = ams.value("tray_now").toString("255").toInt();
    for (const QJsonValue& unitValue : ams.value("ams").toArray()) {
        const QJsonObject unit = unitValue.toObject();
        const int unitId = unit.value("id").toString().toInt();
        for (const QJsonValue& trayValue : unit.value("tray").toArray()) {
            const QJsonObject slot = trayValue.toObject();
            const int slotId = slot.value("id").toString().toInt();
            list.append(tray(slot, unitId, now == unitId * 4 + slotId));
        }
    }
    if (print.contains("vt_tray"))
        list.append(tray(print.value("vt_tray").toObject(), -1, now == 254));
    return list;
}

// The merged "print" object as the flat map widgets read. Numbers a printer
// does not report are left out, so QML sees them as undefined.
inline QVariantMap status(const QJsonObject& print)
{
    QVariantMap status;
    const auto insertNumber = [&](const char* key, const char* field) {
        const std::optional<double> value = number(print.value(field));
        if (value && std::isfinite(*value))
            status.insert(key, *value);
    };
    status.insert("state", printState(print.value("gcode_state").toString()));
    const std::optional<double> stage = number(print.value("stg_cur"));
    status.insert("stage", stage ? stageText(static_cast<int>(*stage)) : QString());
    status.insert("jobName", print.value("subtask_name").toString());
    insertNumber("progress", "mc_percent");
    insertNumber("remainingMinutes", "mc_remaining_time");
    insertNumber("layer", "layer_num");
    insertNumber("totalLayers", "total_layer_num");
    insertNumber("nozzleTemperature", "nozzle_temper");
    insertNumber("nozzleTarget", "nozzle_target_temper");
    insertNumber("bedTemperature", "bed_temper");
    insertNumber("bedTarget", "bed_target_temper");
    insertNumber("chamberTemperature", "chamber_temper");
    insertNumber("speedLevel", "spd_lvl");
    // The part cooling fan runs in 16 steps, 0 to 15.
    if (const std::optional<double> fan = number(print.value("cooling_fan_speed")))
        status.insert("fanSpeed", static_cast<int>(std::lround(*fan * 100.0 / 15.0)));
    for (const QJsonValue& light : print.value("lights_report").toArray()) {
        if (light.toObject().value("node").toString() == "chamber_light")
            status.insert("lightOn", light.toObject().value("mode").toString() == "on");
    }
    status.insert("errorCode", print.value("print_error").toInteger());
    status.insert("alerts", print.value("hms").toArray().size());
    status.insert("trays", trays(print));
    return status;
}

}
