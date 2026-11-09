// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#include "ScreenPlayCore/shaderurlinterceptor.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QLoggingCategory>
#include <QSaveFile>
#include <QStandardPaths>
#include <optional>
#include <rhi/qshaderbaker.h>

Q_LOGGING_CATEGORY(shaderUrlInterceptor, "screenplay.shader")

namespace ScreenPlay {

namespace {
    std::optional<QShader::Stage> shaderStage(const QString& path)
    {
        if (path.endsWith(".frag", Qt::CaseInsensitive))
            return QShader::FragmentStage;
        if (path.endsWith(".vert", Qt::CaseInsensitive))
            return QShader::VertexStage;
        return std::nullopt;
    }
}

/*!
    \brief Redirects shader URLs in QML to compiled \c .qsb files.

    Every other URL, and any shader that fails to compile, passes through
    unchanged, so ShaderEffect still reports the problem itself.
*/
QUrl ShaderUrlInterceptor::intercept(const QUrl& url, QQmlAbstractUrlInterceptor::DataType type)
{
    if (type != QQmlAbstractUrlInterceptor::UrlString || !url.isLocalFile())
        return url;

    QString sourcePath = url.toLocalFile();
    if (sourcePath.endsWith(".qsb", Qt::CaseInsensitive)) {
        if (QFileInfo::exists(sourcePath))
            return url;
        sourcePath.chop(4);
    }
    if (!shaderStage(sourcePath) || !QFileInfo::exists(sourcePath))
        return url;

    QString errorMessage;
    const QString compiledPath = compiledShaderPath(sourcePath, &errorMessage);
    if (compiledPath.isEmpty()) {
        qCWarning(shaderUrlInterceptor).noquote() << "Could not compile" << sourcePath << "\n"
                                                  << errorMessage;
        return url;
    }
    return QUrl::fromLocalFile(compiledPath);
}

/*!
    \brief Compiles the shader at \a sourcePath into the cache and returns the
    path of the \c .qsb file, or an empty string on failure with the reason in
    \a errorMessage.

    The cache file name is a hash of the path, size and modification time, so
    an edited shader compiles again and an unchanged one is reused across
    restarts. The targets match what \c qt_add_shaders builds by default.
*/
QString ShaderUrlInterceptor::compiledShaderPath(const QString& sourcePath, QString* errorMessage)
{
    const auto stage = shaderStage(sourcePath);
    const QFileInfo sourceInfo(sourcePath);
    if (!stage || !sourceInfo.isFile()) {
        if (errorMessage)
            *errorMessage = QStringLiteral("Not a .frag or .vert file");
        return { };
    }

    const QByteArray key = sourceInfo.absoluteFilePath().toUtf8() + '|'
        + QByteArray::number(sourceInfo.size()) + '|'
        + QByteArray::number(sourceInfo.lastModified().toMSecsSinceEpoch()) + '|'
        + QT_VERSION_STR;
    const QString cacheDir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/shaders";
    const QString cachePath = cacheDir + "/"
        + QString::fromLatin1(QCryptographicHash::hash(key, QCryptographicHash::Sha1).toHex())
        + ".qsb";
    if (QFileInfo::exists(cachePath))
        return cachePath;

    QShaderBaker baker;
    baker.setSourceFileName(sourceInfo.absoluteFilePath(), *stage);
    baker.setGeneratedShaders({
        { QShader::SpirvShader, QShaderVersion(100) },
        { QShader::GlslShader, QShaderVersion(100, QShaderVersion::GlslEs) },
        { QShader::GlslShader, QShaderVersion(120) },
        { QShader::GlslShader, QShaderVersion(150) },
        { QShader::HlslShader, QShaderVersion(50) },
        { QShader::MslShader, QShaderVersion(12) },
    });
    // Qt Quick may batch the items a vertex shader draws, which needs the
    // batchable variant next to the standard one.
    if (*stage == QShader::VertexStage)
        baker.setGeneratedShaderVariants({ QShader::StandardShader, QShader::BatchableVertexShader });
    else
        baker.setGeneratedShaderVariants({ QShader::StandardShader });

    const QShader shader = baker.bake();
    if (!shader.isValid()) {
        if (errorMessage)
            *errorMessage = baker.errorMessage();
        return { };
    }

    if (!QDir().mkpath(cacheDir)) {
        if (errorMessage)
            *errorMessage = QStringLiteral("Could not create %1").arg(cacheDir);
        return { };
    }
    QSaveFile file(cachePath);
    if (!file.open(QIODevice::WriteOnly) || file.write(shader.serialized()) < 0 || !file.commit()) {
        if (errorMessage)
            *errorMessage = QStringLiteral("Could not write %1: %2").arg(cachePath, file.errorString());
        return { };
    }
    return cachePath;
}
}
