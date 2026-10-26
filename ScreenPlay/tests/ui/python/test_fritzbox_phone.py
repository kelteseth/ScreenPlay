# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
"""The FRITZ!Box phone: its IP phone on the account, the phone widget against a
fake FRITZ!Box that speaks SIP, and the microphone and speaker in Settings.

The fake SIP side behaves like a FRITZ!Box 7590: it asks for a digest login
on REGISTER and on every outgoing INVITE, offers G.722 (HD voice) first and
G.711 next, and sends RTP from its own port. The widget opens the real audio devices; the
ringtone is switched off so test runs stay quiet, and the voice sent to it is
quiet too.
"""
from __future__ import annotations

import asyncio
import hashlib
import math
import re
import secrets
import struct
from pathlib import Path

import pytest
from chuck import ChuckClient, ChuckError
from helpers import (
    EXAMPLE_WIDGET_FRITZBOX_PHONE,
    MANAGER,
    child_client,
    open_accounts,
    open_settings_section,
    start_example_widget,
    widget_tester_port,
)
from test_fritzbox import PASSWORD, FakeFritzBox, _add_box, _stop_widgets, _text, _wait_text

PHONE_USER = "IP-Telefon 1"
PHONE_PASSWORD = "phone-password-1"
SIP_REALM = "fritz.box"
PCMA = 8
G722 = 9
TELEPHONE_EVENT = 101
# A-law of silence; a muted microphone sends nothing else.
ALAW_SILENCE = 0xD5
# One 20 ms packet of a quiet 400 Hz tone in G.722, made with FFmpeg.
G722_TONE = bytes.fromhex(
    "fcf5f4f4f073ffb4f4feda9f5f9fd7d7dd5ebc7cbff7f5f275b277bc72dcdcdcdadedad4d6f7d9bbdff0f4f5f7f4f0f4fedb769a9d9ad8d49d5f"
    "fcfe9ff1f39feef7f7f8f5dc5ebcdb9dd5d69ffcdc9ef77fb3f572b6f6f8f4fc5cd89cdcd698d6fc7cfd9f71f6b6f3f7f6f5f9df7cdc97fb92d9"
    "dbfb97f35af3b9f4f1b577fbbb7edffdd8d6df9ad85afcb9fbbc72b86ff8f2fcf5be5cdafed7dcd4d6f9dfbb")
RTP_NAMES = {G722: "G722", PCMA: "PCMA", 0: "PCMU"}

COMPACT = {"v": "via", "f": "from", "t": "to", "i": "call-id", "m": "contact", "l": "content-length", "c": "content-type"}


def _md5(text: str) -> str:
    return hashlib.md5(text.encode()).hexdigest()  # noqa: S324 - SIP digest is MD5


def _alaw(sample: int) -> int:
    """G.711 A-law of a 16-bit sample, as in the ITU reference code."""
    value = sample >> 3
    if value >= 0:
        mask = 0xD5
    else:
        mask = 0x55
        value = -value - 1
    for segment, end in enumerate((0x1F, 0x3F, 0x7F, 0xFF, 0x1FF, 0x3FF, 0x7FF, 0xFFF)):
        if value <= end:
            quantized = (value >> 1) if segment < 2 else (value >> segment)
            return ((segment << 4) | (quantized & 0x0F)) ^ mask
    return 0x7F ^ mask


def _ip_phones(registrar_port: int) -> str:
    """X_AVM-DE_GetClients' list with two IP phones, the second ours."""
    def phone(index: int, username: str, name: str, internal: str) -> str:
        return (f"<Item><X_AVM-DE_ClientIndex>{index}</X_AVM-DE_ClientIndex>"
                f"<X_AVM-DE_ClientUsername>{username}</X_AVM-DE_ClientUsername>"
                f"<X_AVM-DE_ClientRegistrar>127.0.0.1</X_AVM-DE_ClientRegistrar>"
                f"<X_AVM-DE_ClientRegistrarPort>{registrar_port}</X_AVM-DE_ClientRegistrarPort>"
                f"<X_AVM-DE_PhoneName>{name}</X_AVM-DE_PhoneName><X_AVM-DE_ClientId></X_AVM-DE_ClientId>"
                f"<X_AVM-DE_OutGoingNumber>987654</X_AVM-DE_OutGoingNumber>"
                f"<X_AVM-DE_InComingNumbers><Item><Number>987654</Number><Type>eVoIP</Type><Index>0</Index><Name></Name></Item></X_AVM-DE_InComingNumbers>"
                f"<X_AVM-DE_ExternalRegistration>0</X_AVM-DE_ExternalRegistration>"
                f"<X_AVM-DE_InternalNumber>{internal}</X_AVM-DE_InternalNumber>"
                f"<X_AVM-DE_DelayedCallNotification>0</X_AVM-DE_DelayedCallNotification></Item>")
    return "<List>" + phone(0, "kitchen-phone", "Küche", "621") + phone(1, PHONE_USER, PHONE_USER, "620") + "</List>"


class SipMessage:
    def __init__(self, data: bytes, source: tuple[str, int]) -> None:
        text = data.decode("utf-8", "replace")
        head, _, self.body = text.partition("\r\n\r\n")
        lines = head.split("\r\n")
        self.start = lines[0]
        self.source = source
        self.headers: list[tuple[str, str]] = []
        for line in lines[1:]:
            name, _, value = line.partition(":")
            name = name.strip().lower()
            self.headers.append((COMPACT.get(name, name), value.strip()))
        parts = self.start.split(" ", 2)
        if parts[0] == "SIP/2.0":
            self.status, self.method, self.uri = int(parts[1]), None, ""
        else:
            self.status, self.method, self.uri = None, parts[0], parts[1]

    def header(self, name: str) -> str:
        return next((value for key, value in self.headers if key == name), "")

    def all(self, name: str) -> list[str]:
        return [value for key, value in self.headers if key == name]

    @property
    def cseq_method(self) -> str:
        return self.header("cseq").split()[-1]

    def sdp_target(self) -> tuple[str, int]:
        host = re.search(r"^c=IN IP4 (\S+)", self.body, re.M).group(1)
        port = int(re.search(r"^m=audio (\d+)", self.body, re.M).group(1))
        return host, port

    def __repr__(self) -> str:
        return f"<{self.start}>"


class FakeSipBox(asyncio.DatagramProtocol):
    """The FRITZ!Box's SIP registrar and its end of every call."""

    def __init__(self, password: str = PHONE_PASSWORD) -> None:
        self.port = 0
        self.rtp_port = 0
        self.password = password
        self.registered: tuple[str, int] | None = None
        self.registrations = 0
        # What the box offers and answers with: HD first, as on its own
        # lines. A call out over a line without HD gets only G.711.
        self.codecs = [G722, PCMA, 0]
        self.rtp_received: list[tuple[int, bytes]] = []
        self.dtmf: list[int] = []
        self._nonce = secrets.token_hex(8)
        self._messages: asyncio.Queue[SipMessage] = asyncio.Queue()
        self._transport: asyncio.DatagramTransport | None = None
        self._rtp: asyncio.DatagramTransport | None = None
        self._tone: asyncio.Task | None = None
        self._dialog: dict | None = None

    async def __aenter__(self) -> FakeSipBox:
        loop = asyncio.get_running_loop()
        self._transport, _ = await loop.create_datagram_endpoint(lambda: self, local_addr=("127.0.0.1", 0))
        self.port = self._transport.get_extra_info("sockname")[1]
        box = self

        class Rtp(asyncio.DatagramProtocol):
            def datagram_received(self, data: bytes, addr: tuple[str, int]) -> None:
                box._on_rtp(data)

        self._rtp, _ = await loop.create_datagram_endpoint(Rtp, local_addr=("127.0.0.1", 0))
        self.rtp_port = self._rtp.get_extra_info("sockname")[1]
        return self

    async def __aexit__(self, *exc: object) -> None:
        if self._tone:
            self._tone.cancel()
        self._transport.close()
        self._rtp.close()

    # --- what the test drives ---------------------------------------------

    async def expect(self, matches, timeout_s: float = 10) -> SipMessage:
        """The next message that matches; retransmissions and others before it
        are skipped."""
        try:
            async with asyncio.timeout(timeout_s):
                while True:
                    message = await self._messages.get()
                    if matches(message):
                        return message
        except TimeoutError:
            pytest.fail("the phone never sent the expected SIP message")

    async def wait_registered(self, timeout_s: float = 15) -> None:
        for _ in range(int(timeout_s / 0.1)):
            if self.registered:
                return
            await asyncio.sleep(0.1)
        pytest.fail("the phone never registered")

    def call(self, number: str, name: str = "") -> None:
        """Rings the phone, as the box does for a call to one of its numbers."""
        host, port = self.registered
        call_id = secrets.token_hex(8) + "@127.0.0.1"
        display = f'"{name}" ' if name else ""
        self._dialog = {
            "uri": f"sip:screenplay@{host}:{port}", "target": (host, port), "call_id": call_id,
            "from": f"{display}<sip:{number}@fritz.box>;tag={secrets.token_hex(4)}",
            "to": f"<sip:screenplay@{host}:{port}>", "cseq": 1,
        }
        self._request("INVITE", self._dialog, body=self._sdp())

    def hang_up(self) -> None:
        self._dialog["cseq"] += 1
        self._request("BYE", self._dialog)

    def ring_back(self, invite: SipMessage) -> None:
        self._respond(invite, 180, "Ringing", to_tag=True)

    def accept(self, invite: SipMessage) -> None:
        self._dialog = {
            "uri": re.search(r"<([^>]+)>", invite.header("contact")).group(1), "target": invite.source,
            "call_id": invite.header("call-id"), "from": None, "to": None, "cseq": 1,
        }
        self._respond(invite, 200, "OK", to_tag=True, body=self._sdp(), contact=True)

    def busy(self, invite: SipMessage) -> None:
        self._respond(invite, 486, "Busy Here", to_tag=True)

    def send_voice(self, target: tuple[str, int], seconds: float) -> None:
        self._tone = asyncio.ensure_future(self._stream(target, seconds))

    def audio_packets(self, pt: int) -> list[bytes]:
        return [payload for received, payload in self.rtp_received if received == pt]

    # --- the protocol ---------------------------------------------------------

    def datagram_received(self, data: bytes, addr: tuple[str, int]) -> None:
        message = SipMessage(data, addr)
        if message.method == "REGISTER":
            self._on_register(message)
            return
        if message.method == "INVITE":
            if not self._authorized(message):
                self._challenge(message)
                return
            self._respond(message, 100, "Trying")
        elif message.method in ("BYE", "CANCEL"):
            self._respond(message, 200, "OK")
        elif message.status is not None and message.cseq_method == "INVITE" and message.status >= 200:
            self._ack(message)
            if self._dialog:
                to = message.header("to")
                self._dialog["to"] = to
                if message.status < 300:
                    self._dialog["uri"] = re.search(r"<([^>]+)>", message.header("contact")).group(1)
        self._messages.put_nowait(message)

    def _on_register(self, message: SipMessage) -> None:
        if not self._authorized(message):
            self._challenge(message)
            return
        contact = message.header("contact")
        expires = re.search(r"expires=(\d+)", contact)
        if expires and expires.group(1) == "0":
            self.registered = None
        else:
            host, port = re.search(r"@([\d.]+):(\d+)", contact).groups()
            self.registered = (host, int(port))
            self.registrations += 1
        self._respond(message, 200, "OK", extra=[f"Contact: {contact}"])

    def _authorized(self, message: SipMessage) -> bool:
        header = message.header("authorization")
        if not header.startswith("Digest "):
            return False
        fields = {k: quoted or plain for k, quoted, plain in re.findall(r'(\w+)=(?:"([^"]*)"|([^,\s]+))', header)}
        if fields.get("username") != PHONE_USER or fields.get("nonce") != self._nonce:
            return False
        ha1 = _md5(f"{PHONE_USER}:{SIP_REALM}:{self.password}")
        ha2 = _md5(f"{message.method}:{fields.get('uri', '')}")
        return fields.get("response") == _md5(f"{ha1}:{self._nonce}:{ha2}")

    def _challenge(self, message: SipMessage) -> None:
        self._respond(message, 401, "Unauthorized", to_tag=message.method == "INVITE",
                      extra=[f'WWW-Authenticate: Digest realm="{SIP_REALM}", nonce="{self._nonce}"'])

    def _send(self, lines: list[str], target: tuple[str, int], body: str = "") -> None:
        if body:
            lines.append("Content-Type: application/sdp")
        lines += ["User-Agent: AVM FRITZ!Box Fake", f"Content-Length: {len(body.encode())}"]
        self._transport.sendto(("\r\n".join(lines) + "\r\n\r\n" + body).encode(), target)

    def _respond(self, request: SipMessage, status: int, reason: str, *, to_tag: bool = False,
                 body: str = "", contact: bool = False, extra: list[str] | None = None) -> None:
        to = request.header("to")
        if to_tag and ";tag=" not in to:
            to += ";tag=" + self._tag_for(request)
        lines = [f"SIP/2.0 {status} {reason}"]
        lines += [f"Via: {via}" for via in request.all("via")]
        lines += [f"From: {request.header('from')}", f"To: {to}", f"Call-ID: {request.header('call-id')}",
                  f"CSeq: {request.header('cseq')}"]
        if contact:
            lines.append(f"Contact: <sip:box@127.0.0.1:{self.port}>")
        lines += extra or []
        self._send(lines, request.source, body)

    def _tag_for(self, request: SipMessage) -> str:
        # Every answer to one call carries the same tag, or the phone sees a
        # second dialog.
        return hashlib.sha1(request.header("call-id").encode()).hexdigest()[:10]  # noqa: S324

    def _request(self, method: str, dialog: dict, body: str = "") -> None:
        lines = [f"{method} {dialog['uri']} SIP/2.0",
                 f"Via: SIP/2.0/UDP 127.0.0.1:{self.port};branch=z9hG4bK{secrets.token_hex(6)}",
                 f"From: {dialog['from']}", f"To: {dialog['to']}", f"Call-ID: {dialog['call_id']}",
                 f"CSeq: {dialog['cseq']} {method}", f"Contact: <sip:box@127.0.0.1:{self.port}>", "Max-Forwards: 70"]
        self._send(lines, dialog["target"], body)

    def _ack(self, response: SipMessage) -> None:
        """ACKs the final answer to our INVITE; libre resends it until then."""
        if not self._dialog or response.header("call-id") != self._dialog["call_id"] or self._dialog["from"] is None:
            return
        uri = re.search(r"<([^>]+)>", response.header("contact")).group(1) if response.status < 300 else self._dialog["uri"]
        lines = [f"ACK {uri} SIP/2.0", f"Via: SIP/2.0/UDP 127.0.0.1:{self.port};branch=z9hG4bK{secrets.token_hex(6)}",
                 f"From: {response.header('from')}", f"To: {response.header('to')}", f"Call-ID: {response.header('call-id')}",
                 f"CSeq: {response.header('cseq').split()[0]} ACK", "Max-Forwards: 70"]
        self._send(lines, response.source)

    def _sdp(self) -> str:
        payload_types = " ".join(str(pt) for pt in self.codecs)
        rtpmaps = "".join(f"a=rtpmap:{pt} {RTP_NAMES[pt]}/8000\r\n" for pt in self.codecs)
        return ("v=0\r\no=user 1 1 IN IP4 127.0.0.1\r\ns=call\r\nc=IN IP4 127.0.0.1\r\nt=0 0\r\n"
                f"m=audio {self.rtp_port} RTP/AVP {payload_types} 101\r\na=sendrecv\r\n"
                f"{rtpmaps}a=rtpmap:101 telephone-event/8000\r\na=fmtp:101 0-15\r\n")

    def _on_rtp(self, data: bytes) -> None:
        if len(data) < 12:
            return
        pt = data[1] & 0x7F
        payload = data[12:]
        self.rtp_received.append((pt, payload))
        # RFC 4733: event, then the end bit; the end packet comes three times.
        if pt == TELEPHONE_EVENT and len(payload) >= 4 and payload[1] & 0x80:
            if not self.dtmf or self.dtmf[-1] != payload[0] or len(self.rtp_received) > self._dtmf_end + 3:
                self.dtmf.append(payload[0])
                self._dtmf_end = len(self.rtp_received)

    _dtmf_end = 0

    async def _stream(self, target: tuple[str, int], seconds: float) -> None:
        """A quiet tone, 20 ms per packet, like a voice on the line; in the
        first codec the box offered."""
        ssrc = secrets.randbits(32)
        pt = self.codecs[0]
        for packet in range(int(seconds * 50)):
            if pt == G722:
                samples = G722_TONE
            else:
                samples = bytes(_alaw(int(1500 * math.sin(2 * math.pi * 440 * (packet * 160 + i) / 8000))) for i in range(160))
            header = struct.pack("!BBHII", 0x80, pt | (0x80 if packet == 0 else 0), packet & 0xFFFF, packet * 160, ssrc)
            self._rtp.sendto(header + samples, target)
            await asyncio.sleep(0.02)


async def _set_up_phone(app: ChuckClient, box: FakeFritzBox, sip: FakeSipBox, password: str = PHONE_PASSWORD) -> None:
    """Adds the box and makes this computer its IP phone "IP-Telefon 1"."""
    box.ip_phones = _ip_phones(sip.port)
    await open_accounts(app)
    await _add_box(app, box.address, PASSWORD)
    await app.wait("fritzBoxAccountDialog", property="visible", value=False, timeout=10000)
    await app.click("accountPhone0")
    await app.wait("fritzBoxPhoneDialog", property="opened", value=True, timeout=3000)
    await app.wait("fritzBoxPhoneChoice", property="visible", value=True, timeout=10000)
    assert (await app.get("fritzBoxPhoneChoice", props="count"))["count"] == 2
    await app.set("fritzBoxPhoneChoice", "currentIndex", 1)
    await app.click("fritzBoxPhonePassword")
    await app.keys("fritzBoxPhonePassword", text=password)
    await app.click("fritzBoxPhoneSave")
    await app.wait("fritzBoxPhoneDialog", property="visible", value=False, timeout=10000)
    await _wait_text(app, "accountDetail0", "FRITZ!Box · Phone: IP-Telefon 1 · **620")


async def _start_phone(app: ChuckClient):
    if not await start_example_widget(app, EXAMPLE_WIDGET_FRITZBOX_PHONE):
        pytest.skip("example widget not present (is example content shipped/enabled?)")
    return await widget_tester_port(app, "widget_fritzbox_phone")


async def _quiet(widget: ChuckClient) -> None:
    await widget.wait("widgetRoot", property="opacity", value=1, timeout=20000)
    await widget.set("fritzBoxPhoneLine", "ringtone", False)


async def _wait_level(widget: ChuckClient, item: str, timeout_s: float = 5) -> None:
    for _ in range(int(timeout_s / 0.05)):
        if (await widget.get(item, props="level"))["level"] > 0:
            return
        await asyncio.sleep(0.05)
    pytest.fail(f"{item} never showed any level")


async def _leave_edit_mode(app: ChuckClient) -> None:
    await app.wait(MANAGER, property="widgetsEditMode", value=True, timeout=5000)
    await app.click("miWidgetsEditMode")
    await app.wait(MANAGER, property="widgetsEditMode", value=False, timeout=5000)


@pytest.mark.asyncio
async def test_phone_setup(harness_port: int, tmp_path: Path) -> None:
    async with FakeFritzBox(call_monitor=False) as box, FakeSipBox() as sip, ChuckClient(port=harness_port) as app:
        await _set_up_phone(app, box, sip)
        await asyncio.sleep(0.3)
        await app.screenshot(save_to=tmp_path / "accounts_with_phone.png")
        print(f"screenshot: {tmp_path / 'accounts_with_phone.png'}")

        # Logging in to the box again keeps its phone.
        await _add_box(app, box.address, PASSWORD)
        await app.wait("fritzBoxAccountDialog", property="visible", value=False, timeout=10000)
        await asyncio.sleep(0.5)
        assert await _text(app, "accountDetail0") == "FRITZ!Box · Phone: IP-Telefon 1 · **620"

        await app.click("accountPhone0")
        await app.wait("fritzBoxPhoneDialog", property="opened", value=True, timeout=3000)
        await app.wait("fritzBoxPhoneChoice", property="visible", value=True, timeout=10000)
        # The phone already set up is picked.
        assert (await app.get("fritzBoxPhoneChoice", props="currentIndex"))["currentIndex"] == 1
        await app.click("fritzBoxPhoneHowToToggle")
        await app.wait("fritzBoxPhoneHowTo", property="expanded", value=True, timeout=3000)
        await asyncio.sleep(0.3)
        await app.screenshot(save_to=tmp_path / "phone_dialog.png")
        print(f"screenshot: {tmp_path / 'phone_dialog.png'}")
        await app.click("fritzBoxPhoneRemove")
        await app.wait("fritzBoxPhoneDialog", property="visible", value=False, timeout=5000)
        await _wait_text(app, "accountDetail0", "FRITZ!Box")

        # A FRITZ!Box user that may not list the phones: the name is typed in.
        box.ip_phones = "<List />"
        await app.click("accountPhone0")
        await app.wait("fritzBoxPhoneUser", property="visible", value=True, timeout=10000)
        await app.click("fritzBoxPhoneUser")
        await app.keys("fritzBoxPhoneUser", text=PHONE_USER)
        await app.click("fritzBoxPhonePassword")
        await app.keys("fritzBoxPhonePassword", text=PHONE_PASSWORD)
        await app.click("fritzBoxPhoneSave")
        await app.wait("fritzBoxPhoneDialog", property="visible", value=False, timeout=10000)
        await _wait_text(app, "accountDetail0", "FRITZ!Box · Phone: IP-Telefon 1")

        await app.click("accountRemove0")
        await app.wait("removeAccountDialog", property="opened", value=True, timeout=3000)
        await app.click("removeAccountConfirm")
        await app.wait("accountsEmpty", property="visible", value=True, timeout=5000)


@pytest.mark.asyncio
async def test_phone_incoming_call(harness_port: int, tmp_path: Path) -> None:
    async with FakeFritzBox(call_monitor=False) as box, FakeSipBox() as sip, ChuckClient(port=harness_port) as app:
        await _set_up_phone(app, box, sip)
        port = await _start_phone(app)
        try:
            async with child_client(port) as widget:
                await _quiet(widget)
                await sip.wait_registered()
                await widget.wait("fritzBoxPhone", property="registered", value=True, timeout=15000)
                await _wait_text(widget, "fritzBoxPhoneHeader", PHONE_USER)
                await _leave_edit_mode(app)

                # Anna calls; the box sends only her number, her name comes
                # from its phone book, where it is written +49 30 1234567.
                sip.call("0301234567")
                await sip.expect(lambda m: m.status == 180)
                await widget.wait("fritzBoxPhoneState", property="text", value="Incoming call", timeout=5000)
                await _wait_text(widget, "fritzBoxPhoneRemoteName", "Anna Berger", timeout_s=10)
                assert await _text(widget, "fritzBoxPhoneRemoteNumber") == "0301234567"
                await asyncio.sleep(0.8)
                await widget.screenshot(save_to=tmp_path / "phone_incoming.png")
                print(f"screenshot: {tmp_path / 'phone_incoming.png'}")

                await widget.click("fritzBoxPhoneAnswer")
                ok = await sip.expect(lambda m: m.status == 200 and m.cseq_method == "INVITE")
                assert "G722/8000" in ok.body, ok.body
                await _wait_text(widget, "fritzBoxPhoneState", lambda text: text.startswith("0:0"))
                sip.send_voice(ok.sdp_target(), 3)
                await _wait_level(widget, "fritzBoxPhoneVoice")
                await asyncio.sleep(0.5)
                await widget.screenshot(save_to=tmp_path / "phone_connected.png")
                print(f"screenshot: {tmp_path / 'phone_connected.png'}")
                # HD voice: the microphone goes out as G.722, 20 ms per packet.
                sent = sip.audio_packets(G722)
                assert len(sent) > 20, len(sent)
                assert all(len(payload) == 160 for payload in sent)
                assert not sip.audio_packets(PCMA)

                # Anna hangs up.
                sip.hang_up()
                await sip.expect(lambda m: m.status == 200 and m.cseq_method == "BYE")
                await _wait_text(widget, "fritzBoxPhoneState", lambda text: text.startswith("Call ended · 0:0"))
                await widget.wait("fritzBoxPhoneCallView", property="visible", value=False, timeout=6000)
                assert (await widget.get("fritzBoxPhoneMute", props="muted"))["muted"] is False

                # Ben calls with his name, and is declined.
                sip.call("01715550123", "Ben Krüger")
                await widget.wait("fritzBoxPhoneState", property="text", value="Incoming call", timeout=5000)
                assert await _text(widget, "fritzBoxPhoneRemoteName") == "Ben Krüger"
                await widget.wait("fritzBoxPhoneCallView", property="opacity", value=1, timeout=3000)
                await widget.click("fritzBoxPhoneDecline")
                await sip.expect(lambda m: m.status == 486)
                await widget.wait("fritzBoxPhoneCallView", property="visible", value=False, timeout=6000)
        finally:
            await _stop_widgets(app)
        # Closing the widget takes the phone off the box.
        for _ in range(50):
            if sip.registered is None:
                break
            await asyncio.sleep(0.1)
        assert sip.registered is None


@pytest.mark.asyncio
async def test_phone_outgoing_call(harness_port: int, tmp_path: Path) -> None:
    async with FakeFritzBox(call_monitor=False) as box, FakeSipBox() as sip, ChuckClient(port=harness_port) as app:
        await _set_up_phone(app, box, sip)
        port = await _start_phone(app)
        try:
            async with child_client(port) as widget:
                await _quiet(widget)
                await widget.wait("fritzBoxPhone", property="registered", value=True, timeout=15000)
                await _leave_edit_mode(app)
                await _wait_text(widget, "fritzBoxPhoneCallName0", "Anna Berger", timeout_s=10)
                await asyncio.sleep(0.5)
                # The frame the widget's preview.png is taken from.
                await widget.screenshot(save_to=tmp_path / "fritzbox_phone_preview.png")
                print(f"screenshot: {tmp_path / 'fritzbox_phone_preview.png'}")

                await widget.click("fritzBoxPhoneTabKeypad")
                for digit in "01715550123":
                    await widget.click("fritzBoxPhoneKey" + digit)
                assert await _text(widget, "fritzBoxPhoneNumber") == "01715550123"
                # The phone book knows the number.
                await widget.wait("fritzBoxPhoneSuggestion0", property="visible", value=True, timeout=3000)
                await widget.screenshot(save_to=tmp_path / "phone_keypad.png")
                print(f"screenshot: {tmp_path / 'phone_keypad.png'}")

                await widget.click("fritzBoxPhoneDial")
                invite = await sip.expect(lambda m: m.method == "INVITE")
                assert invite.uri == f"sip:01715550123@127.0.0.1:{sip.port}", invite.uri
                await widget.wait("fritzBoxPhoneState", property="text", value="Calling…", timeout=5000)
                assert await _text(widget, "fritzBoxPhoneRemoteName") == "Ben Krüger"
                # The phone offers HD voice first.
                assert re.search(r"^m=audio \d+ RTP/AVP 9 ", invite.body, re.M), invite.body
                sip.ring_back(invite)
                await widget.wait("fritzBoxPhoneState", property="text", value="Ringing…", timeout=5000)
                # A mobile phone on the other end: the box answers with A-law.
                sip.codecs = [PCMA]
                sip.accept(invite)
                # Not the ACK to the login challenge before it.
                await sip.expect(lambda m: m.method == "ACK" and m.header("cseq").split()[0] == invite.header("cseq").split()[0])
                await _wait_text(widget, "fritzBoxPhoneState", lambda text: text.startswith("0:0"))
                sip.send_voice(invite.sdp_target(), 3)
                await _wait_level(widget, "fritzBoxPhoneVoice")
                await asyncio.sleep(0.5)
                sent = sip.audio_packets(PCMA)
                assert len(sent) > 20, len(sent)
                assert all(len(payload) == 160 for payload in sent)

                await widget.click("fritzBoxPhoneMute")
                await widget.wait("fritzBoxPhoneMute", property="muted", value=True, timeout=3000)
                await asyncio.sleep(0.4)
                sent = len(sip.audio_packets(PCMA))
                await asyncio.sleep(0.5)
                muted = sip.audio_packets(PCMA)[sent:]
                assert len(muted) > 10, len(muted)
                assert all(set(payload) == {ALAW_SILENCE} for payload in muted)
                await widget.click("fritzBoxPhoneMute")

                # A key on the call's keypad goes out as a tone (RFC 4733).
                await widget.click("fritzBoxPhoneCallKeypad")
                await widget.wait("fritzBoxPhoneCallKeypadGrid", property="visible", value=True, timeout=3000)
                await asyncio.sleep(0.3)
                await widget.screenshot(save_to=tmp_path / "phone_call_keypad.png")
                print(f"screenshot: {tmp_path / 'phone_call_keypad.png'}")
                await widget.click("fritzBoxPhoneToneKey5")
                for _ in range(40):
                    if sip.dtmf:
                        break
                    await asyncio.sleep(0.05)
                assert sip.dtmf == [5], sip.dtmf

                await widget.click("fritzBoxPhoneHangup")
                await sip.expect(lambda m: m.method == "BYE")
                await widget.wait("fritzBoxPhoneCallView", property="visible", value=False, timeout=6000)

                # Calling back from the list; the line is busy.
                await widget.click("fritzBoxPhoneTabRecent")
                await widget.click("fritzBoxPhoneCall0")
                invite = await sip.expect(lambda m: m.method == "INVITE")
                assert invite.uri.startswith("sip:0301234567@"), invite.uri
                sip.busy(invite)
                await widget.wait("fritzBoxPhoneState", property="text", value="Busy", timeout=5000)
                await widget.wait("fritzBoxPhoneCallView", property="visible", value=False, timeout=6000)
        finally:
            await _stop_widgets(app)


@pytest.mark.asyncio
async def test_phone_wrong_password(harness_port: int) -> None:
    async with FakeFritzBox(call_monitor=False) as box, FakeSipBox() as sip, ChuckClient(port=harness_port) as app:
        await _set_up_phone(app, box, sip, password="not-the-password")
        port = await _start_phone(app)
        try:
            async with child_client(port) as widget:
                await widget.wait("fritzBoxPhoneNote", property="visible", value=True, timeout=20000)
                note = await _wait_text(widget, "fritzBoxPhoneNote", lambda text: "did not accept the password" in text, timeout_s=20)
                assert PHONE_USER in note, note
        finally:
            await _stop_widgets(app)


@pytest.mark.asyncio
async def test_phone_audio_settings(harness_port: int, tmp_path: Path) -> None:
    async with ChuckClient(port=harness_port) as app:
        await open_settings_section(app, "settingsPhone")
        # The system's default devices come first.
        inputs = (await app.get("phoneInput", props="count"))["count"]
        outputs = (await app.get("phoneOutput", props="count"))["count"]
        assert inputs >= 1 and outputs >= 1
        assert (await app.get("phoneInput", props="currentText"))["currentText"].startswith("System default")
        if inputs == 1 or outputs == 1:
            pytest.skip("no microphone or speaker on this machine")

        await app.click("phoneMicTest")
        await app.wait("phoneMicTest", property="text", value="Stop", timeout=3000)
        await asyncio.sleep(1)
        await app.screenshot(save_to=tmp_path / "phone_settings.png")
        print(f"screenshot: {tmp_path / 'phone_settings.png'}")
        await app.click("phoneMicTest")
        await app.wait("phoneMicTest", property="text", value="Test microphone", timeout=3000)
        assert (await app.get("phoneMicLevel", props="level"))["level"] == 0

        await app.click("phoneSpeakerTest")
        await app.wait("phoneSpeakerTest", property="text", value="Playing…", timeout=3000)
        await app.wait("phoneSpeakerTest", property="text", value="Play a sound", timeout=6000)

        await app.click("phoneEchoTest")
        await app.wait("phoneEchoProgress", property="visible", value=True, timeout=3000)
        await app.wait("phoneEchoProgress", property="indeterminate", value=True, timeout=6000)
        await app.wait("phoneEchoProgress", property="visible", value=False, timeout=10000)
        assert await _text(app, "phoneAudioError") == ""

        # Another microphone is kept, and the widgets read it from there.
        await app.set("phoneInput", "currentIndex", 1)
        await app.invoke("phoneInput", "activated", 1)
        picked = (await app.get("phoneInput", props="currentValue"))["currentValue"]
        assert picked != ""
        await app.set("phoneInput", "currentIndex", 0)
        await app.invoke("phoneInput", "activated", 0)
        assert (await app.get("phoneInput", props="currentValue"))["currentValue"] == ""
