// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <QQmlAbstractUrlInterceptor>
#include <QString>
#include <QUrl>

namespace ScreenPlay {

/*!
    \class ScreenPlay::ShaderUrlInterceptor
    \inmodule ScreenPlayCore
    \brief Lets QML content use plain \c .frag and \c .vert shader files.

    Qt Quick only loads shaders compiled to \c .qsb. This interceptor compiles a
    local \c .frag or \c .vert file the first time QML refers to it and hands
    QML the compiled file from the cache instead. A \c .qsb path whose file is
    missing is compiled from the source next to it, so content written for the
    \c qsb tool works too.
*/
class ShaderUrlInterceptor : public QQmlAbstractUrlInterceptor {
public:
    QUrl intercept(const QUrl& url, QQmlAbstractUrlInterceptor::DataType type) override;

    static QString compiledShaderPath(const QString& sourcePath, QString* errorMessage = nullptr);
};
}
