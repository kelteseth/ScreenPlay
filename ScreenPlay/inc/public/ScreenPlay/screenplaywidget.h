// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include "ScreenPlay/screenplayexternalprocess.h"
#include "ScreenPlay/settings.h"
#include "ScreenPlay/widgetdata.h"
#include <QPoint>

namespace ScreenPlay {

class ScreenPlayWidget : public ScreenPlayExternalProcess {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("")
    Q_PROPERTY(QPoint position READ position WRITE setPosition NOTIFY positionChanged FINAL)
public:
    explicit ScreenPlayWidget(
        const QString& appID,
        const std::shared_ptr<GlobalVariables>& globalVariables,
        const WidgetData& widgetData,
        const std::shared_ptr<Settings>& settings,
        QObject* parent = nullptr);

    bool start() override;
    QCoro::Task<Result> close() override;

    QPoint position() const { return m_widgetData.position(); }
    QJsonObject getActiveSettingsJson();
    QJsonObject overviewJson();

    bool setEditMode(const bool editMode);
    bool setWidgetValue(const QString& key, const QVariant& value, const QString& category);

    // True once the widget process asked to close itself (the edit-mode close
    // button), as opposed to the manager closing it (close-all / shutdown).
    // Only a user close should be persisted to profiles.json.
    bool closedByUser() const { return m_closedByUser; }

signals:
    void positionChanged(QPoint position);
    void requestSave();

public slots:
    void setPosition(QPoint position);

protected:
    void setupSDKConnection() override;
    void onPingAliveTimeout() override;

private:
    bool sendEditMode();
    bool sendCornerRadius();
    bool sendTheme();
    bool sendValue(const QString& key, const QJsonValue& value);
    void syncAllProperties();

private:
    WidgetData m_widgetData;
    std::shared_ptr<Settings> m_settings;
    bool m_editMode { false };
    bool m_closedByUser { false };
};
}
