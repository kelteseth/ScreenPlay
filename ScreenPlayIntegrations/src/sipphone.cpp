// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "sipphone.h"
#include "accountstore.h"
#include "fritzboxapi.h"
#include "phoneaudio.h"
#include "phoneaudiostream.h"
#include "sipengine.h"

#include <QAudioSink>
#include <QAudioSource>
#include <QHostAddress>
#include <QHostInfo>
#include <QLoggingCategory>
#include <QRegularExpression>

#include <algorithm>

Q_LOGGING_CATEGORY(integrationsSipPhone, "screenplay.integrations.sipphone")

namespace {
// Three packets: enough to ride out the jitter of a home network.
constexpr qsizetype speakerPrebuffer = 3 * PhoneAudioStream::frameSamples;
}

/*!
    \fn void SipPhone::callEnded(const QString& reason)
    \brief The call ended; \a reason says why, like "Busy", and is empty for
           a call that simply ended.
*/

SipPhone::SipPhone(QObject* parent)
    : QObject(parent)
{
    m_levelTimer.setInterval(50);
    connect(&m_levelTimer, &QTimer::timeout, this, &SipPhone::pollLevels);
    connect(AccountStore::instance(), &AccountStore::accountsChanged, this, &SipPhone::useAccount);
    connect(PhoneAudio::instance(), &PhoneAudio::inputIdChanged, this, &SipPhone::restartAudio);
    connect(PhoneAudio::instance(), &PhoneAudio::outputIdChanged, this, &SipPhone::restartAudio);
    useAccount();
}

SipPhone::~SipPhone()
{
    stopRinging();
    stopAudio();
}

void SipPhone::setAccountId(const QString& accountId)
{
    if (m_accountId == accountId)
        return;
    m_accountId = accountId;
    emit accountIdChanged();
    useAccount();
}

void SipPhone::setMuted(bool muted)
{
    if (m_muted == muted)
        return;
    m_muted = muted;
    if (m_engine)
        m_engine->setMuted(muted);
    emit mutedChanged();
}

void SipPhone::setRingtone(bool ringtone)
{
    if (m_ringtone == ringtone)
        return;
    m_ringtone = ringtone;
    emit ringtoneChanged();
    if (!ringtone)
        stopRinging();
    else if (m_callState == CallState::Incoming)
        startRinging();
}

/*!
    \brief Follows the FRITZ!Box account named in the widget's settings, or the
           only one, and its IP phone.

    A phone set up again with a new password keeps the same registrar and
    user, so a refused registration is always retried.
*/
void SipPhone::useAccount()
{
    const QString resolved = AccountStore::instance()->resolve(FritzBoxApi::service, m_accountId);
    const QVariantMap details = AccountStore::instance()->account(resolved).value("details").toMap();
    const Phone phone {
        details.value(FritzBoxApi::Phone::registrar).toString(),
        static_cast<quint16>(details.value(FritzBoxApi::Phone::registrarPort, 5060).toUInt()),
        details.value(FritzBoxApi::Phone::username).toString(),
        details.value(FritzBoxApi::Phone::name).toString(),
        details.value(FritzBoxApi::Phone::number).toString(),
    };
    if (resolved == m_resolvedAccount && phone == m_phone && m_lineState != LineState::Failed)
        return;
    m_resolvedAccount = resolved;
    m_phone = phone;
    if (m_phoneName != phone.name || m_phoneNumber != phone.number) {
        m_phoneName = phone.name;
        m_phoneNumber = phone.number;
        emit phoneChanged();
    }
    if (m_engine) {
        hangup();
        m_engine->unregister();
    }
    ++m_lookup;
    if (resolved.isEmpty()) {
        setErrorString({ });
        setLineState(LineState::NoAccount);
        return;
    }
    if (phone.username.isEmpty() || phone.registrar.isEmpty()) {
        setErrorString({ });
        setLineState(LineState::NoPhone);
        return;
    }
    setLineState(LineState::Registering);
    const int lookup = m_lookup;
    AccountStore::instance()->readSecret(resolved, this, [this, lookup](std::optional<QJsonObject> secret) {
        if (lookup != m_lookup)
            return;
        if (!secret) {
            setErrorString("Could not read the phone's password");
            setLineState(LineState::Failed);
            return;
        }
        const QString password = secret->value(FritzBoxApi::Phone::password).toString();
        if (!QHostAddress(m_phone.registrar).isNull()) {
            registerPhone(m_phone.registrar, password);
            return;
        }
        QHostInfo::lookupHost(m_phone.registrar, this, [this, lookup, password](const QHostInfo& host) {
            if (lookup != m_lookup)
                return;
            const QList<QHostAddress> addresses = host.addresses();
            const auto it = std::ranges::find_if(addresses, [](const QHostAddress& address) { return address.protocol() == QAbstractSocket::IPv4Protocol; });
            if (it == addresses.end()) {
                setErrorString(QString("Cannot find the FRITZ!Box at %1").arg(m_phone.registrar));
                setLineState(LineState::Failed);
                return;
            }
            registerPhone(it->toString(), password);
        });
    });
}

void SipPhone::registerPhone(const QString& registrarAddress, const QString& password)
{
    if (!m_engine) {
        m_engine = std::make_unique<SipEngine>();
        m_engine->setMuted(m_muted);
        connect(m_engine.get(), &SipEngine::registrationChanged, this, &SipPhone::onRegistrationChanged);
        connect(m_engine.get(), &SipEngine::incomingCall, this, &SipPhone::onIncomingCall);
        connect(m_engine.get(), &SipEngine::remoteRinging, this, [this]() {
            if (m_callState == CallState::Dialing)
                setCallState(CallState::Ringing);
        });
        connect(m_engine.get(), &SipEngine::callConnected, this, [this]() {
            stopRinging();
            m_connectedSince = QDateTime::currentDateTime();
            setCallState(CallState::Connected);
            startAudio();
        });
        connect(m_engine.get(), &SipEngine::callEnded, this, &SipPhone::onCallEnded);
    }
    m_engine->registerAccount({ registrarAddress, m_phone.port, m_phone.username, password, m_phone.name });
}

void SipPhone::onRegistrationChanged(bool registered, int status, const QString& reason)
{
    if (registered) {
        setErrorString({ });
        setLineState(LineState::Registered);
        return;
    }
    if (status == 401 || status == 403 || status == 407)
        setErrorString(QString("The FRITZ!Box did not accept the password of the IP phone \"%1\". Set it again in ScreenPlay ▸ Settings ▸ Accounts.").arg(m_phone.username));
    else if (status == 0)
        setErrorString(QString("The FRITZ!Box at %1 does not answer").arg(m_phone.registrar));
    else
        setErrorString(QString("The FRITZ!Box refused the IP phone: %1 %2").arg(status).arg(reason));
    setLineState(LineState::Failed);
}

void SipPhone::dial(const QString& number)
{
    QString digits = number;
    digits.remove(QRegularExpression(R"([^0-9*#+])"));
    if (digits.isEmpty() || !m_engine || m_lineState != LineState::Registered || m_callState != CallState::Idle)
        return;
    m_remoteNumber = digits;
    m_remoteName.clear();
    m_connectedSince = { };
    setCallState(CallState::Dialing);
    m_engine->dial(digits);
    // The box plays the ringback tone or an announcement before the call
    // is answered.
    startAudio();
}

void SipPhone::answer()
{
    if (m_engine && m_callState == CallState::Incoming)
        m_engine->answer();
}

void SipPhone::hangup()
{
    if (!m_engine || m_callState == CallState::Idle)
        return;
    m_engine->hangup();
}

/*!
    \brief Sends the tone of a keypad key during a call: \a digit is 0-9,
           \c * or \c #.
*/
void SipPhone::sendDigit(const QString& digit)
{
    if (m_engine && m_callState == CallState::Connected && digit.size() == 1)
        m_engine->sendDigit(digit.front());
}

void SipPhone::onIncomingCall(const QString& number, const QString& name)
{
    m_remoteNumber = number;
    m_remoteName = name;
    m_connectedSince = { };
    setCallState(CallState::Incoming);
    startRinging();
}

void SipPhone::onCallEnded(int status, const QString& reason)
{
    if (m_callState == CallState::Idle)
        return;
    stopRinging();
    stopAudio();
    QString text;
    switch (status) {
    case 0:
    case 200:
    case 487:
        break;
    case 486:
    case 600:
        text = "Busy";
        break;
    case 603:
        text = "Declined";
        break;
    case 408:
    case 480:
        text = "No answer";
        break;
    case 404:
    case 484:
        text = "Number not reachable";
        break;
    default:
        text = reason.isEmpty() ? QString("Call failed (%1)").arg(status) : reason;
        break;
    }
    qCDebug(integrationsSipPhone) << "Call ended:" << status << reason;
    setMuted(false);
    setCallState(CallState::Idle);
    emit callEnded(text);
}

void SipPhone::setLineState(LineState state)
{
    if (m_lineState == state)
        return;
    m_lineState = state;
    emit lineStateChanged();
}

void SipPhone::setErrorString(const QString& errorString)
{
    if (m_errorString == errorString)
        return;
    m_errorString = errorString;
    emit errorStringChanged();
}

void SipPhone::setCallState(CallState state)
{
    m_callState = state;
    emit callChanged();
}

void SipPhone::setAudioErrorString(const QString& errorString)
{
    if (m_audioErrorString == errorString)
        return;
    m_audioErrorString = errorString;
    emit audioErrorStringChanged();
}

/*!
    \brief Opens the picked microphone and speaker for the call.

    A call without a microphone or speaker still goes on; audioErrorString
    says which one is missing.
*/
void SipPhone::startAudio()
{
    if (m_speakerSink && m_micSource)
        return;
    stopAudio();
    QStringList errors;
    const QAudioDevice input = PhoneAudio::instance()->inputDevice();
    if (!input.isNull()) {
        const QAudioFormat format = PhoneAudioStream::formatFor(input);
        m_micStream = std::make_unique<MicStream>(format, &m_engine->microphone());
        m_micStream->open(QIODevice::WriteOnly);
        m_micSource = std::make_unique<QAudioSource>(input, format);
        m_micSource->start(m_micStream.get());
        if (m_micSource->error() != QtAudio::NoError) {
            qCWarning(integrationsSipPhone) << "Cannot open" << input.description() << m_micSource->error();
            errors.append(QString("Cannot open %1").arg(input.description()));
        }
    } else {
        errors.append("No microphone found");
    }
    const QAudioDevice output = PhoneAudio::instance()->outputDevice();
    if (!output.isNull()) {
        const QAudioFormat format = PhoneAudioStream::formatFor(output);
        m_speakerStream = std::make_unique<SpeakerStream>(format, &m_engine->speaker(), speakerPrebuffer);
        m_speakerStream->open(QIODevice::ReadOnly);
        m_speakerSink = std::make_unique<QAudioSink>(output, format);
        // Small, so the other side is not heard late.
        m_speakerSink->setBufferSize(format.bytesForDuration(80000));
        m_speakerSink->start(m_speakerStream.get());
        if (m_speakerSink->error() != QtAudio::NoError) {
            qCWarning(integrationsSipPhone) << "Cannot open" << output.description() << m_speakerSink->error();
            errors.append(QString("Cannot play on %1").arg(output.description()));
        }
    } else {
        errors.append("No speaker found");
    }
    setAudioErrorString(errors.join(". "));
    m_levelTimer.start();
}

void SipPhone::stopAudio()
{
    m_levelTimer.stop();
    m_micSource.reset();
    m_micStream.reset();
    m_speakerSink.reset();
    m_speakerStream.reset();
    setAudioErrorString({ });
    if (m_micLevel != 0 || m_speakerLevel != 0) {
        m_micLevel = 0;
        m_speakerLevel = 0;
        emit levelsChanged();
    }
}

/*!
    \brief Switches a call or the ringtone over to the devices just picked in
           ScreenPlay.
*/
void SipPhone::restartAudio()
{
    if (m_micSource || m_speakerSink) {
        stopAudio();
        startAudio();
    }
    if (m_ringSink) {
        stopRinging();
        startRinging();
    }
}

void SipPhone::startRinging()
{
    if (!m_ringtone || m_ringSink)
        return;
    const QAudioDevice output = PhoneAudio::instance()->outputDevice();
    if (output.isNull())
        return;
    const QAudioFormat format = PhoneAudioStream::formatFor(output);
    m_ringStream = std::make_unique<ToneStream>(format, ToneStream::ringtone(), ToneStream::ringtoneLength(), true);
    m_ringStream->open(QIODevice::ReadOnly);
    m_ringSink = std::make_unique<QAudioSink>(output, format);
    m_ringSink->start(m_ringStream.get());
}

void SipPhone::stopRinging()
{
    m_ringSink.reset();
    m_ringStream.reset();
}

void SipPhone::pollLevels()
{
    // Rise at once and fall slowly, so the rings around the caller breathe
    // with the voice instead of flickering.
    const auto level = [](qreal current, float peak) { return std::max<qreal>(peak, current * 0.82); };
    const qreal mic = m_micStream && !m_muted ? level(m_micLevel, m_micStream->takePeak()) : 0;
    const qreal speaker = m_speakerStream ? level(m_speakerLevel, m_speakerStream->takePeak()) : 0;
    if (qFuzzyCompare(mic + 1, m_micLevel + 1) && qFuzzyCompare(speaker + 1, m_speakerLevel + 1))
        return;
    m_micLevel = mic < 0.002 ? 0 : mic;
    m_speakerLevel = speaker < 0.002 ? 0 : speaker;
    emit levelsChanged();
}

#include "moc_sipphone.cpp"
