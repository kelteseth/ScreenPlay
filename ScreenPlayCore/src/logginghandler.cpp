// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#include "ScreenPlayCore/logginghandler.h"
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QLoggingCategory>
#include <QMutex>
#include <QStandardPaths>
#include <QSysInfo>
#include <QUrl>
#include <cstdio>
#include <fmt/color.h>
#include <iostream>

#include "CMakeVariables.h"

Q_LOGGING_CATEGORY(coreLogging, "screenplay.core.logging")

#ifdef Q_OS_WINDOWS
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#endif

/*!
    \class ScreenPlayCore::LoggingHandler
    \brief The LoggingHandler class writes logs to the console and a log file.
*/

namespace ScreenPlayCore {
QString LoggingHandler::m_logFileName;
bool LoggingHandler::s_verbose = false;

LoggingHandler::LoggingHandler(const QString& logFileName)
    : QObject()
{
#ifdef Q_OS_WINDOWS
    // Enable UTF-8 support
    SetConsoleOutputCP(CP_UTF8);
    // This is a QtCreator workaround and crashes std::fmt
    // when running standalone.
    if (!SCREENPLAY_DEPLOY_VERSION) {
        // QtCreator has issues with fmt prints
        // https://bugreports.qt.io/browse/QTCREATORBUG-3994
        setvbuf(stdout, NULL, _IONBF, 0);
    }
#endif

    QLoggingCategory::setFilterRules(filterRules());
    if (SCREENPLAY_DEPLOY_VERSION) {
        qSetMessagePattern("[%{time dd.MM.yyyy h:mm:ss.zzz} %{if-debug}Debug%{endif}%{if-info}Info%{endif}%{if-warning}Warning%{endif}%{if-critical}Critical%{endif}%{if-fatal}Fatal%{endif}] %{file}:%{line} - %{message}");
    } else {
        qSetMessagePattern("[%{time yy.MM.dd HH:mm:ss.zzz}] %{if-category}%{category}.%{endif}%{type} | %{function} | %{message}\n   Loc: [%{file}:%{line}]");
    }

    qInstallMessageHandler(LoggingHandler::loggingMessageHandler);
    std::expected<void, QString> started;
    {
        const auto lock = std::lock_guard(logFileMutex());
        m_logFileName = logFileName;
        started = start();
    }
    // Logged only after unlocking: the message handler takes the same mutex.
    if (!started)
        qCCritical(coreLogging) << started.error();

    removeOldLogFiles();
}

/*!
    \brief Sets which messages are logged. Deploy builds log no debug messages;
    \a verbose is the override from the settings that turns them back on, apart
    from the traffic categories, which can contain passwords. QT_LOGGING_RULES
    is applied after this, so it still wins for a single run.
 */
void LoggingHandler::setVerbose(bool verbose)
{
    s_verbose = verbose;
    QLoggingCategory::setFilterRules(filterRules());
}

bool LoggingHandler::verbose()
{
    return s_verbose;
}

QString LoggingHandler::filterRules()
{
    QStringList rules;
    if (SCREENPLAY_DEPLOY_VERSION)
        rules.append("*.debug=false");
    if (s_verbose)
        rules.append({ "screenplay.*.debug=true", "default.debug=true", "qml.debug=true", "*.traffic.debug=false" });
    return rules.join('\n');
}

/*!
    \brief For wallpaper and widget processes, which have no log file of their
    own: ScreenPlaySDK sends their messages to the main app, and whatever is
    logged while they are not connected goes to stderr, which the main app
    reads as well. Started on their own they simply log to the console.
 */
void LoggingHandler::installForChildProcess()
{
    QLoggingCategory::setFilterRules(filterRules());
    qInstallMessageHandler([](QtMsgType type, const QMessageLogContext& context, const QString& message) {
        const QByteArray line = (toString(type) + " " + QString(context.category) + ": " + message).toUtf8();
        std::fprintf(stderr, "%s\n", line.constData());
        std::fflush(stderr);
    });
}

LoggingHandler::~LoggingHandler()
{
    const auto lock = std::lock_guard(logFileMutex());
    stop();
}

/*!
    \brief Opens the log file. Runs with the log file mutex held, so it returns
    the error instead of logging it.
 */
std::expected<void, QString> LoggingHandler::start()
{
    Q_ASSERT(!m_logFileName.isEmpty());

    const QString logDirPath = logDirectoryPath();
    QDir directory;
    if (!directory.mkpath(logDirPath))
        return std::unexpected(QString("Unable to create logging path at: %1").arg(logDirPath));

    directory = QDir(logDirPath);

    QString filePath;
    for (++logFileCounter(); logFileCounter() < 1000; ++logFileCounter()) {
        const auto dateTime = QDateTime::currentDateTime().toString("yy-MM-dd");
        const auto fileName = QString { "%1-%2-%3.log" }.arg(dateTime).arg(m_logFileName).arg(QString::number(logFileCounter()));
        filePath = directory.path() + "/" + fileName;
        auto file = QFile { filePath };
        if (!file.exists())
            break;
        if (file.size() <= m_maxFileSize)
            break;
    }

    logFile().setFileName(filePath);
    const auto isOpen = logFile().open(QIODevice::Append | QIODevice::Text);
    if (!isOpen)
        return std::unexpected(QString("Unable to open log file %1: %2").arg(logFile().fileName(), logFile().errorString()));

    const auto now = QLocale().toString(QDateTime::currentDateTime(), QLocale::FormatType::ShortFormat);
    const auto message = QString { "[%1] Start logging\n" }.arg(now);
    logFile().write(message.toStdString().c_str());
    return { };
}

void LoggingHandler::stop()
{
    const auto now = QLocale().toString(QDateTime::currentDateTime(), QLocale::FormatType::ShortFormat);
    const auto message = QString { "[%1] Stop logging\n\n" }.arg(now);
    logFile().write(message.toStdString().c_str());
    logFile().close();
}

QString LoggingHandler::logDirectoryPath()
{
#ifdef Q_OS_MACOS
    return QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/Logs";
#else
    return QStandardPaths::writableLocation(QStandardPaths::TempLocation) + "/ScreenPlay/Logs";
#endif
}

/*!
    \brief Deletes log files nothing has written to for 30 days, so they do not
    pile up.
 */
void LoggingHandler::removeOldLogFiles()
{
    const QDateTime cutoff = QDateTime::currentDateTime().addDays(-m_maxLogFileAgeDays);
    const QFileInfoList logFiles = QDir(logDirectoryPath()).entryInfoList({ "*.log" }, QDir::Files);
    for (const QFileInfo& fileInfo : logFiles) {
        if (fileInfo.lastModified() >= cutoff)
            continue;
        // Another ScreenPlay process starting at the same time may have removed it already.
        if (!QFile::remove(fileInfo.absoluteFilePath()) && QFile::exists(fileInfo.absoluteFilePath()))
            qCWarning(coreLogging) << "Unable to remove old log file" << fileInfo.absoluteFilePath();
    }
}

/*!
    \brief Deletes every log file and empties the one in use. Returns \c false
    if a file could not be removed.
 */
bool LoggingHandler::clearLogs()
{
    const auto lock = std::lock_guard(logFileMutex());
    bool cleared = true;
    const QString current = QFileInfo(logFile().fileName()).absoluteFilePath();
    const QFileInfoList logFiles = QDir(logDirectoryPath()).entryInfoList({ "*.log" }, QDir::Files);
    for (const QFileInfo& fileInfo : logFiles) {
        if (fileInfo.absoluteFilePath() == current)
            continue;
        cleared = QFile::remove(fileInfo.absoluteFilePath()) && cleared;
    }
    if (logFile().isOpen())
        cleared = logFile().resize(0) && cleared;
    return cleared;
}

std::mutex& LoggingHandler::logFileMutex()
{
    static std::mutex mutex;
    return mutex;
}

size_t& LoggingHandler::logFileCounter()
{
    static size_t counter = 0;
    return counter;
}

QFile& LoggingHandler::logFile()
{
    static QFile file;
    return file;
}

/*!
    \brief Returns a formatted logging line.

    Format: "[<DATETIME>]|<CATEGORY>.<TYPE>|<FILENAME>:<LINENUMBER>|<FUNCTION>|<MESSAGE>\n"

    If possible, this format should not be changed, otherwise the subsequent parsing of the log file will be very difficult.
 */
QString LoggingHandler::logLine(QtMsgType type, const QMessageLogContext& context, const QString& message)
{
    const auto now = QDateTime::currentDateTime().toString("dd.MM.yy HH:mm:ss.zzz");
    const auto filename = extractFileName(context);
    const auto function = extractFunction(context);
    auto category = QString(context.category);
    if (category == "default")
        category = "";

    return QString("[%1] %2.%3 | %4:%5 | %6 | %7\n")
        .arg(now, category, toString(type), filename, QString::number(context.line), function, message);
}

QString LoggingHandler::toString(QtMsgType type)
{
    switch (type) {
    case QtDebugMsg:
        return "Debug";
    case QtWarningMsg:
        return "Warning";
    case QtCriticalMsg:
        return "Critical";
    case QtFatalMsg:
        return "Fatal";
    case QtInfoMsg:
        return "Info";
    default:
        return "?";
    }
}

QString LoggingHandler::extractFileName(const QMessageLogContext& context)
{
    auto file = QString(context.file);
    return file.mid(file.lastIndexOf("\\")).remove("\\");
}

/*!
    \brief Removes all the unreadable type stuff from the function information in \a context.
 */
QString LoggingHandler::extractFunction(const QMessageLogContext& context)
{
    auto func = QString(context.function);

    auto from = -1;
    if (from < 0) {
        static const QString search { "__thiscall" };
        from = func.indexOf(search);
        if (from >= 0) {
            from += search.length();
        }
    }
    if (from < 0) {
        static const QString search { "__cdecl" };
        from = func.indexOf(search);
        if (from >= 0) {
            from += search.length();
        }
    }
    if (from < 0) {
        from = 0;
    }

    auto to = func.indexOf("(", from);
    if (to < 0)
        return func;

    auto length = to - from;
    return func.mid(from, length).trimmed();
}

/*!
 * \brief LoggingHandler::writeToConsole
 * std::flush is used to fix QtCreator not printing output.
 */
void LoggingHandler::writeToConsole(QtMsgType type, const QMessageLogContext& context, const QString& message)
{
    constexpr auto darkMode = true;
    auto color = fmt::color::black;
    QString typeIndicator;

    switch (type) {
    case QtDebugMsg:
        color = fmt::color::green;
        typeIndicator = "Debug";
        break;
    case QtWarningMsg:
        color = fmt::color::orange;
        typeIndicator = "Warning";
        break;
    case QtCriticalMsg:
        color = fmt::color::magenta;
        typeIndicator = "Critical";
        break;
    case QtFatalMsg:
        color = fmt::color::red;
        typeIndicator = "Fatal";
        break;
    default:
        color = darkMode ? fmt::color::gray : fmt::color::black;
        typeIndicator = "Info";
        break;
    }

    const auto now = QDateTime::currentDateTime().toString("dd.MM.yyyy h:mm:ss.zzz");
    const auto filename = extractFileName(context);
    const auto function = extractFunction(context);
    const auto line = context.line;
    auto category = QString(context.category);
    if (category == "default")
        category = "";

    try {
        if (SCREENPLAY_DEPLOY_VERSION) {
            fmt::print(
                "[{}] {} {}:{} - {}\n",
                fmt::styled(now.toStdString(), fmt::emphasis::bold),
                fmt::styled(typeIndicator.toStdString(), fg(color)),
                function.toStdString(),
                line,
                message.toStdString());
        } else {
            // Release builds carry no source location, so there is nothing to print.
            std::string location;
            if (context.file)
                location = fmt::format("\n   Loc: [{}:{}]", context.file, line);

            const auto nowStr = now.toStdString();
            const auto typeStr = typeIndicator.toStdString();
            const auto categoryStr = category.toStdString();
            const auto msgStr = message.toStdString();

            if (!category.isEmpty()) {
                fmt::print(
                    "[{}] {}.{} - {}{}\n",
                    fmt::styled(nowStr, fmt::emphasis::bold),
                    categoryStr,
                    fmt::styled(typeStr, fg(color)),
                    msgStr,
                    location);
            } else {
                fmt::print(
                    "[{}] {} - {}{}\n",
                    fmt::styled(nowStr, fmt::emphasis::bold),
                    fmt::styled(typeStr, fg(color)),
                    msgStr,
                    location);
            }
        }
    } catch (const std::exception& e) {
        // Fallback logging in case fmt::print fails
        std::cout << "[" << now.toStdString() << "] "
                  << typeIndicator.toStdString() << " - "
                  << message.toStdString() << "\n   Loc: ["
                  << (context.file ? context.file : "unknown") << ":"
                  << line << "]\n"
                  << "Logging error details: " << e.what() << std::endl;
    }
}

void LoggingHandler::writeToFile(const QString& line)
{
    std::lock_guard lock(logFileMutex());
    if (logFile().isOpen()) {
        checkLogRotation();
        logFile().write(line.toStdString().c_str());
        // Wallpaper and widget processes are usually ended without running
        // destructors, and a crash never runs them; unflushed lines would be
        // exactly the ones explaining why the process died.
        logFile().flush();
    }
}

/*!
    \brief Opens a new log file if the current log file becomes too large.
 */
void LoggingHandler::checkLogRotation()
{
    if (logFile().size() <= m_maxFileSize)
        return;

    logFile().write("Maximum file size reached. A new log file is used\n");
    stop();
    // Runs inside the message handler with the mutex held, so qCCritical would deadlock.
    if (const auto started = start(); !started)
        std::cerr << started.error().toStdString() << std::endl;
}

void LoggingHandler::loggingMessageHandler(QtMsgType type, const QMessageLogContext& context, const QString& message)
{
    const QString line = LoggingHandler::logLine(type, context, message);
    LoggingHandler::writeToConsole(type, context, message);
    LoggingHandler::writeToFile(line);
}
}

#include "moc_logginghandler.cpp"
