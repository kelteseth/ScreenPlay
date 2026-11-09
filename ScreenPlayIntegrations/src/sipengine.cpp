// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "sipengine.h"
#include "g722.h"

#include <QLoggingCategory>
#include <QUrl>

#include <re.h>
#include <rem.h>

#include <algorithm>
#include <cstring>
#include <string>

Q_LOGGING_CATEGORY(integrationsSip, "screenplay.integrations.sip")
// Every SIP message, off by default:
// QT_LOGGING_RULES="screenplay.integrations.sip.traffic.debug=true"
Q_LOGGING_CATEGORY(integrationsSipTraffic, "screenplay.integrations.sip.traffic", QtInfoMsg)

namespace {
constexpr uint8_t pcma = 8;
constexpr uint8_t pcmu = 0;
constexpr uint8_t g722 = 9;
constexpr int narrowRate = 8000;
// 20 ms of RTP timestamps. G.722 counts at 8 kHz too, though it samples at
// 16 kHz: a mistake in the original RTP profile that everyone kept.
constexpr uint32_t rtpFrame = 160;
constexpr const char* telephoneEventPt = "101";
constexpr uint32_t registrationSeconds = 300;
// Room for a second of audio each way; more than that is stale.
constexpr qsizetype fifoCapacity = PhoneAudioStream::voiceRate;
constexpr uint64_t dtmfMs = 120;
// The user part of our Contact; the box sends calls to it.
constexpr const char* contactUser = "screenplay";

// Frees a libre object, which libre reference counts.
struct MemDeref {
    void operator()(void* object) const { mem_deref(object); }
};
template <typename T>
using ReRef = std::unique_ptr<T, MemDeref>;

QString qtext(const pl& value)
{
    return QString::fromUtf8(value.p, static_cast<qsizetype>(value.l));
}
}

struct SipEngine::Line {
    SipEngine* engine = nullptr;
    // Released in this order by teardown(), which also closes the stack.
    ReRef<sipsess> session;
    ReRef<sipreg> registration;
    ReRef<sipsess_sock> sessions;
    ReRef<sip> stack;
    // "struct": libre also has a function named rtp_sock.
    ReRef<struct rtp_sock> rtp;
    ReRef<sdp_session> sdp;
    ReRef<telev> dtmf;
    // Owned by sdp.
    sdp_media* audio = nullptr;
    tmr sendTimer { };
    tmr dtmfTimer { };
    tmr closeTimer { };
    std::string registrar;
    std::string aor;
    std::string username;
    std::string password;
    std::string displayName;
    bool incoming = false;
    bool established = false;
    bool remoteRinging = false;
    int audioPt = -1;
    int dtmfPt = -1;
    int dtmfCode = -1;
    uint32_t timestamp = 0;
    uint32_t dtmfTimestamp = 0;
    bool firstPacket = true;
    uint64_t nextSend = 0;
    G722::Encoder g722Encoder;
    G722::Decoder g722Decoder;
    // G.711 carries 8 kHz; the fifos carry 16 kHz.
    Resampler toNarrow { PhoneAudioStream::voiceRate, narrowRate };
    Resampler toWide { narrowRate, PhoneAudioStream::voiceRate };
    std::vector<float> narrow;
    std::vector<float> resampled;

    template <typename Function>
    void notify(Function function)
    {
        QMetaObject::invokeMethod(engine, function, Qt::QueuedConnection);
    }
};

namespace {
using Line = SipEngine::Line;

int authHandler(char** username, char** password, const char*, void* arg)
{
    auto* line = static_cast<Line*>(arg);
    const int err = str_dup(username, line->username.c_str());
    return err ? err : str_dup(password, line->password.c_str());
}

void traceHandler(bool tx, enum sip_transp, const sa*, const sa*, const uint8_t* packet, size_t length, void*)
{
    qCDebug(integrationsSipTraffic).noquote() << (tx ? ">>" : "<<") << QString::fromUtf8(reinterpret_cast<const char*>(packet), static_cast<qsizetype>(length));
}

void endCall(Line& line)
{
    tmr_cancel(&line.sendTimer);
    tmr_cancel(&line.dtmfTimer);
    line.session.reset();
    line.incoming = false;
    line.established = false;
    line.remoteRinging = false;
    line.audioPt = -1;
    line.dtmfPt = -1;
    line.dtmfCode = -1;
}

void teardown(Line& line)
{
    endCall(line);
    tmr_cancel(&line.closeTimer);
    line.registration.reset();
    if (line.sessions) {
        sipsess_close_all(line.sessions.get());
        line.sessions.reset();
    }
    if (line.stack) {
        sip_close(line.stack.get(), true);
        line.stack.reset();
    }
    line.audio = nullptr;
    line.sdp.reset();
    line.rtp.reset();
    line.dtmf.reset();
}

// The best codec both sides offered: G.722 whenever the box has it, which it
// does on its own lines and for HD calls through the provider.
void pickFormats(Line& line)
{
    line.audioPt = -1;
    for (const char* name : { "G722", "PCMA", "PCMU" }) {
        if (const sdp_format* format = sdp_media_rformat(line.audio, name)) {
            line.audioPt = format->pt;
            break;
        }
    }
    const sdp_format* dtmf = sdp_media_rformat(line.audio, telev_rtpfmt);
    line.dtmfPt = dtmf ? dtmf->pt : -1;
    qCDebug(integrationsSip) << "Codec" << line.audioPt << "DTMF" << line.dtmfPt;
}

void sendRtp(Line& line, const sa* target, bool marker, int pt, uint32_t timestamp, mbuf* packet)
{
    packet->pos = RTP_HEADER_SIZE;
    const int err = rtp_send(line.rtp.get(), target, false, marker, static_cast<uint8_t>(pt), timestamp, tmr_jiffies_rt_usec(), packet);
    if (err)
        qCDebug(integrationsSip) << "RTP send failed:" << err;
}

// Runs every 20 ms during a call. Scheduled against the clock rather than
// the last run, since timers on Windows fire up to 16 ms late.
void sendAudio(void* arg)
{
    auto& line = *static_cast<Line*>(arg);
    const uint64_t now = tmr_jiffies();
    line.nextSend += 20;
    if (line.nextSend + 200 < now)
        line.nextSend = now;
    tmr_start(&line.sendTimer, line.nextSend > now ? line.nextSend - now : 0, sendAudio, &line);

    const sa* target = sdp_media_raddr(line.audio);
    if (!sa_isset(target, SA_ALL) || line.audioPt < 0)
        return;

    int16_t samples[PhoneAudioStream::frameSamples] { };
    const qsizetype got = line.engine->microphone().pop(samples, PhoneAudioStream::frameSamples);
    if (got < PhoneAudioStream::frameSamples || line.engine->muted())
        std::fill(std::begin(samples) + (line.engine->muted() ? 0 : got), std::end(samples), int16_t(0));

    ReRef<mbuf> packet(mbuf_alloc(RTP_HEADER_SIZE + rtpFrame));
    if (!packet)
        return;

    // A key press goes out instead of the audio while it lasts.
    if (line.dtmfPt >= 0 && !telev_is_empty(line.dtmf.get())) {
        packet->pos = packet->end = RTP_HEADER_SIZE;
        bool marker = false;
        if (telev_poll(line.dtmf.get(), &marker, packet.get()) == 0 && packet->end > RTP_HEADER_SIZE) {
            if (marker)
                line.dtmfTimestamp = line.timestamp;
            sendRtp(line, target, marker, line.dtmfPt, line.dtmfTimestamp, packet.get());
            line.timestamp += rtpFrame;
            return;
        }
    }

    packet->pos = packet->end = RTP_HEADER_SIZE;
    if (line.audioPt == g722) {
        uint8_t encoded[rtpFrame];
        line.g722Encoder.encode(samples, encoded);
        mbuf_write_mem(packet.get(), encoded, rtpFrame);
    } else {
        float wide[PhoneAudioStream::frameSamples];
        std::ranges::transform(samples, wide, [](int16_t sample) { return static_cast<float>(sample); });
        line.toNarrow.process(wide, PhoneAudioStream::frameSamples, line.resampled);
        line.narrow.insert(line.narrow.end(), line.resampled.begin(), line.resampled.end());
        // The resampler's first output is short by its delay.
        if (line.narrow.size() < rtpFrame)
            line.narrow.insert(line.narrow.begin(), rtpFrame - line.narrow.size(), 0.0f);
        for (size_t i = 0; i < rtpFrame; ++i) {
            const auto sample = static_cast<int16_t>(std::lround(std::clamp(line.narrow[i], -32768.0f, 32767.0f)));
            mbuf_write_u8(packet.get(), line.audioPt == pcmu ? g711_pcm2ulaw(sample) : g711_pcm2alaw(sample));
        }
        line.narrow.erase(line.narrow.begin(), line.narrow.begin() + rtpFrame);
    }
    sendRtp(line, target, line.firstPacket, line.audioPt, line.timestamp, packet.get());
    line.firstPacket = false;
    line.timestamp += rtpFrame;
}

// Also during ringing: the box plays the ringback tone or an announcement
// before the call is answered.
void receiveRtp(const sa*, const rtp_header* header, mbuf* packet, void* arg)
{
    auto& line = *static_cast<Line*>(arg);
    // Up to 60 ms, the longest packets a FRITZ!Box sends.
    const auto count = std::min<size_t>(mbuf_get_left(packet), 3 * rtpFrame);
    const std::span bytes(mbuf_buf(packet), count);
    int16_t samples[3 * PhoneAudioStream::frameSamples];
    if (header->pt == g722) {
        line.g722Decoder.decode(bytes, samples);
        line.engine->speaker().push(samples, static_cast<qsizetype>(count * 2));
        return;
    }
    if (header->pt != pcma && header->pt != pcmu)
        return;
    float narrow[3 * rtpFrame];
    std::ranges::transform(bytes, narrow, [&](uint8_t byte) {
        return static_cast<float>(header->pt == pcmu ? g711_ulaw2pcm(byte) : g711_alaw2pcm(byte));
    });
    line.toWide.process(narrow, static_cast<qsizetype>(count), line.resampled);
    const qsizetype wide = std::min<qsizetype>(static_cast<qsizetype>(line.resampled.size()), std::size(samples));
    for (qsizetype i = 0; i < wide; ++i)
        samples[i] = static_cast<int16_t>(std::lround(std::clamp(line.resampled[static_cast<size_t>(i)], -32768.0f, 32767.0f)));
    line.engine->speaker().push(samples, wide);
}

void startMedia(Line& line)
{
    pickFormats(line);
    line.firstPacket = true;
    line.g722Encoder = { };
    line.g722Decoder = { };
    line.toNarrow = Resampler(PhoneAudioStream::voiceRate, narrowRate);
    line.toWide = Resampler(narrowRate, PhoneAudioStream::voiceRate);
    line.narrow.clear();
    line.nextSend = tmr_jiffies();
    sendAudio(&line);
}

int offerHandler(mbuf** description, const sip_msg* message, void* arg)
{
    auto& line = *static_cast<Line*>(arg);
    const int err = sdp_decode(line.sdp.get(), message->mb, true);
    if (err)
        return err;
    if (line.established)
        pickFormats(line);
    return sdp_encode(description, line.sdp.get(), false);
}

int answerHandler(const sip_msg* message, void* arg)
{
    auto& line = *static_cast<Line*>(arg);
    return sdp_decode(line.sdp.get(), message->mb, false);
}

int descriptionHandler(mbuf** description, const sa*, const sa*, void* arg)
{
    auto& line = *static_cast<Line*>(arg);
    return sdp_encode(description, line.sdp.get(), true);
}

void progressHandler(const sip_msg* message, void* arg)
{
    auto& line = *static_cast<Line*>(arg);
    if ((message->scode == 180 || message->scode == 183) && !line.remoteRinging) {
        line.remoteRinging = true;
        line.notify([engine = line.engine]() { emit engine->remoteRinging(); });
    }
}

void establishedHandler(const sip_msg*, void* arg)
{
    auto& line = *static_cast<Line*>(arg);
    line.established = true;
    line.incoming = false;
    startMedia(line);
    line.notify([engine = line.engine]() { emit engine->callConnected(); });
}

void closeHandler(int err, const sip_msg* message, void* arg)
{
    auto& line = *static_cast<Line*>(arg);
    const int status = message ? message->scode : 0;
    const QString reason = message ? qtext(message->reason) : (err && err != ECONNRESET ? QString::fromLocal8Bit(std::strerror(err)) : QString());
    qCDebug(integrationsSip) << "Call closed:" << err << status << reason;
    endCall(line);
    line.notify([engine = line.engine, status, reason]() { emit engine->callEnded(status, reason); });
}

void connectHandler(const sip_msg* message, void* arg)
{
    auto& line = *static_cast<Line*>(arg);
    if (line.session) {
        sip_treply(nullptr, line.stack.get(), message, 486, "Busy Here");
        return;
    }
    if (const int err = sdp_decode(line.sdp.get(), message->mb, true)) {
        qCWarning(integrationsSip) << "Unusable call offer:" << err;
        sip_treply(nullptr, line.stack.get(), message, 488, "Not Acceptable Here");
        return;
    }
    sipsess* session = nullptr;
    const int err = sipsess_accept(&session, line.sessions.get(), message, 180, "Ringing", REL100_DISABLED, contactUser, "application/sdp", nullptr,
        authHandler, &line, false, offerHandler, answerHandler, establishedHandler, nullptr, nullptr, closeHandler, &line, nullptr);
    if (err) {
        qCWarning(integrationsSip) << "Cannot take the call:" << err;
        return;
    }
    line.session.reset(session);
    line.incoming = true;
    line.engine->speaker().clear();
    line.engine->microphone().clear();
    QString number = QUrl::fromPercentEncoding(QByteArray(message->from.uri.user.p, static_cast<qsizetype>(message->from.uri.user.l)));
    QString name = qtext(message->from.dname).remove('"').trimmed();
    if (name == number)
        name.clear();
    line.notify([engine = line.engine, number, name]() { emit engine->incomingCall(number, name); });
}

void registrationHandler(int err, const sip_msg* message, void* arg)
{
    auto& line = *static_cast<Line*>(arg);
    const int status = message ? message->scode : 0;
    const bool registered = !err && status >= 200 && status < 300;
    QString reason;
    if (message)
        reason = qtext(message->reason);
    else if (err)
        reason = QString::fromLocal8Bit(std::strerror(err));
    if (!registered)
        qCWarning(integrationsSip) << "Registration failed:" << err << status << reason;
    line.notify([engine = line.engine, registered, status, reason]() { emit engine->registrationChanged(registered, status, reason); });
}

void stopDtmf(void* arg)
{
    auto& line = *static_cast<Line*>(arg);
    if (line.dtmfCode >= 0)
        telev_send(line.dtmf.get(), line.dtmfCode, true);
    line.dtmfCode = -1;
}

int setUp(Line& line, const SipEngine::Account& account)
{
    const std::string registrar = account.registrar.toStdString();
    sa target { };
    int err = sa_set_str(&target, registrar.c_str(), account.port);
    if (err)
        return err;
    // The address the box is reached on, which with several network
    // adapters is not necessarily the default one.
    sa local { };
    if (net_dst_source_addr_get(&target, &local))
        net_default_source_addr_get(sa_af(&target), &local);
    sa_set_port(&local, 0);

    line.registrar = account.port == 5060 ? registrar : registrar + ":" + std::to_string(account.port);
    line.username = account.username.toStdString();
    line.password = account.password.toStdString();
    line.displayName = account.displayName.toStdString();
    // "IP-Telefon 1" is a valid FRITZ!Box user name, but not a valid SIP URI.
    line.aor = "sip:" + QUrl::toPercentEncoding(account.username, "-_.!~*'()&=+$,;?/").toStdString() + "@" + line.registrar;

    sip* stack = nullptr;
    err = sip_alloc(&stack, nullptr, 32, 32, 32, "ScreenPlay", nullptr, nullptr);
    if (err)
        return err;
    line.stack.reset(stack);
    sip_set_trace_handler(stack, traceHandler);
    err = sip_transp_add(stack, SIP_TRANSP_UDP, &local);
    if (err)
        return err;
    sipsess_sock* sessions = nullptr;
    err = sipsess_listen(&sessions, stack, 32, connectHandler, &line);
    if (err)
        return err;
    line.sessions.reset(sessions);

    struct rtp_sock* rtp = nullptr;
    err = rtp_listen(&rtp, IPPROTO_UDP, &local, 10000, 40000, true, receiveRtp, nullptr, &line);
    if (err)
        return err;
    line.rtp.reset(rtp);
    sdp_session* sdp = nullptr;
    err = sdp_session_alloc(&sdp, &local);
    if (err)
        return err;
    line.sdp.reset(sdp);
    err = sdp_media_add(&line.audio, sdp, "audio", sa_port(rtp_local(rtp)), "RTP/AVP");
    if (!err)
        err = sdp_format_add(nullptr, line.audio, false, "9", "G722", narrowRate, 1, nullptr, nullptr, nullptr, false, nullptr);
    if (!err)
        err = sdp_format_add(nullptr, line.audio, false, "8", "PCMA", 8000, 1, nullptr, nullptr, nullptr, false, nullptr);
    if (!err)
        err = sdp_format_add(nullptr, line.audio, false, "0", "PCMU", 8000, 1, nullptr, nullptr, nullptr, false, nullptr);
    if (!err)
        err = sdp_format_add(nullptr, line.audio, false, telephoneEventPt, telev_rtpfmt, 8000, 1, nullptr, nullptr, nullptr, false, "0-15");
    if (err)
        return err;
    telev* dtmf = nullptr;
    err = telev_alloc(&dtmf, 20);
    if (err)
        return err;
    line.dtmf.reset(dtmf);

    const std::string registrarUri = "sip:" + line.registrar;
    sipreg* registration = nullptr;
    err = sipreg_alloc(&registration, stack, registrarUri.c_str(), line.aor.c_str(), line.displayName.c_str(), line.aor.c_str(), registrationSeconds,
        contactUser, nullptr, 0, 0, authHandler, &line, false, registrationHandler, &line, nullptr, nullptr);
    if (err)
        return err;
    line.registration.reset(registration);
    return sipreg_send(registration);
}
}

/*!
    \fn void SipEngine::registrationChanged(bool registered, int status, const QString& reason)
    \brief The box answered the registration with \a status and \a reason,
           or did not answer at all (\a status 0).
*/

/*!
    \fn void SipEngine::callEnded(int status, const QString& reason)
    \brief The call ended with the SIP answer \a status and its \a reason;
           \a status is 0 when we hung up or the other side did.
*/

SipEngine::SipEngine(QObject* parent)
    : QObject(parent)
    , m_microphone(fifoCapacity)
    , m_speaker(fifoCapacity)
    , m_line(std::make_unique<Line>())
{
    m_line->engine = this;
    std::promise<int> ready;
    std::future<int> started = ready.get_future();
    m_thread = std::thread(&SipEngine::run, this, std::move(ready));
    if (const int err = started.get()) {
        qCCritical(integrationsSip) << "Cannot start the SIP stack:" << err;
        m_thread.join();
    }
}

/*!
    \brief Unregisters first, so the box stops ringing a phone that is gone,
           and gives that a moment to go out.
*/
SipEngine::~SipEngine()
{
    if (!m_thread.joinable())
        return;
    post([](Line& line) {
        endCall(line);
        if (line.registration && sipreg_registered(line.registration.get()))
            line.registration.reset();
        tmr_start(&line.closeTimer, line.stack ? 300 : 0, [](void* arg) {
            teardown(*static_cast<Line*>(arg));
            re_cancel(); }, &line);
    });
    m_thread.join();
}

void SipEngine::run(std::promise<int> ready)
{
    int err = libre_init();
    if (!err)
        err = mqueue_alloc(&m_queue, &SipEngine::onQueue, this);
    ready.set_value(err);
    if (err) {
        libre_close();
        return;
    }
    tmr_init(&m_line->sendTimer);
    tmr_init(&m_line->dtmfTimer);
    tmr_init(&m_line->closeTimer);
    re_main(nullptr);
    teardown(*m_line);
    m_queue = static_cast<mqueue*>(mem_deref(m_queue));
    libre_close();
}

void SipEngine::onQueue(int, void* data, void* arg)
{
    std::unique_ptr<std::function<void(Line&)>> task(static_cast<std::function<void(Line&)>*>(data));
    (*task)(*static_cast<SipEngine*>(arg)->m_line);
}

void SipEngine::post(std::function<void(Line&)> task)
{
    if (!m_thread.joinable() || !m_queue) {
        qCWarning(integrationsSip) << "The SIP stack is not running";
        return;
    }
    auto data = std::make_unique<std::function<void(Line&)>>(std::move(task));
    if (mqueue_push(m_queue, 0, data.get()) == 0)
        data.release();
}

void SipEngine::registerAccount(const Account& account)
{
    post([account](Line& line) {
        teardown(line);
        if (const int err = setUp(line, account)) {
            qCWarning(integrationsSip) << "Cannot register at" << account.registrar << err;
            teardown(line);
            const QString reason = QString::fromLocal8Bit(std::strerror(err));
            line.notify([engine = line.engine, reason]() { emit engine->registrationChanged(false, 0, reason); });
        }
    });
}

void SipEngine::unregister()
{
    post([](Line& line) { teardown(line); });
}

void SipEngine::dial(const QString& number)
{
    post([number](Line& line) {
        if (!line.sessions || line.session)
            return;
        line.engine->speaker().clear();
        line.engine->microphone().clear();
        const std::string target = "sip:" + QUrl::toPercentEncoding(number, "*#+").toStdString() + "@" + line.registrar;
        sipsess* session = nullptr;
        const int err = sipsess_connect(&session, line.sessions.get(), target.c_str(), line.displayName.c_str(), line.aor.c_str(), contactUser, nullptr, 0,
            "application/sdp", authHandler, &line, false, nullptr, descriptionHandler, offerHandler, answerHandler, progressHandler, establishedHandler,
            nullptr, nullptr, closeHandler, &line, nullptr);
        if (err) {
            qCWarning(integrationsSip) << "Cannot call" << number << err;
            const QString reason = QString::fromLocal8Bit(std::strerror(err));
            line.notify([engine = line.engine, reason]() { emit engine->callEnded(0, reason); });
            return;
        }
        line.session.reset(session);
    });
}

void SipEngine::answer()
{
    post([](Line& line) {
        if (!line.session || !line.incoming)
            return;
        mbuf* description = nullptr;
        int err = sdp_encode(&description, line.sdp.get(), false);
        ReRef<mbuf> owned(description);
        if (!err)
            err = sipsess_answer(line.session.get(), 200, "OK", description, nullptr);
        if (err)
            qCWarning(integrationsSip) << "Cannot answer:" << err;
    });
}

/*!
    \brief Ends the call, rejects a ringing one, or stops dialing.
*/
void SipEngine::hangup()
{
    post([](Line& line) {
        if (!line.session)
            return;
        // Releasing the session sends BYE for a call, or CANCEL while
        // dialing; a call that is still ringing here needs an answer.
        if (line.incoming && !line.established)
            sipsess_reject(line.session.get(), 486, "Busy Here", nullptr);
        endCall(line);
        line.notify([engine = line.engine]() { emit engine->callEnded(0, { }); });
    });
}

void SipEngine::sendDigit(QChar digit)
{
    const int code = telev_digit2code(digit.toLatin1());
    if (code < 0)
        return;
    post([code](Line& line) {
        if (!line.established || line.dtmfPt < 0)
            return;
        stopDtmf(&line);
        telev_send(line.dtmf.get(), code, false);
        line.dtmfCode = code;
        tmr_start(&line.dtmfTimer, dtmfMs, stopDtmf, &line);
    });
}

#include "moc_sipengine.cpp"
