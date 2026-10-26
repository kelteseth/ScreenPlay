# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
"""The FRITZ!Box account and its two widgets, against a fake FRITZ!Box.

The fake answers TR-064 like a real box: SOAP behind HTTP digest login, the
host list, call list and phone book as files named in its answers, and the
call monitor on port 1012. Its answers name the box as 192.168.178.1, as a
real box names itself, so the app has to keep using the address it was given.
"""
from __future__ import annotations

import asyncio
import hashlib
import re
import secrets
from datetime import datetime, timedelta
from pathlib import Path
from urllib.parse import parse_qs, urlsplit
from xml.sax.saxutils import escape

import pytest
from chuck import ChuckClient, ChuckError
from helpers import (
    EXAMPLE_WIDGET_FRITZBOX_CALLS,
    EXAMPLE_WIDGET_FRITZBOX_NETWORK,
    MANAGER,
    child_client,
    choose_add_account,
    open_accounts,
    start_example_widget,
    widget_tester_port,
)

USER = "screenplay"
PASSWORD = "secret-password"
REALM = "F!Box SOAP-Auth"
SID = "8a1f4c2e9b7d6035"
MODEL = "FRITZ!Box 7590 AX"
CALL_MONITOR_PORT = 1012


def _md5(text: str) -> str:
    return hashlib.md5(text.encode()).hexdigest()  # noqa: S324 - HTTP digest is MD5


def _call(call_id: int, kind: int, number: str, name: str, minutes_ago: int, duration: str) -> dict:
    """A call list entry. kind: 1 incoming, 2 missed, 3 outgoing."""
    date = (datetime.now() - timedelta(minutes=minutes_ago)).strftime("%d.%m.%y %H:%M")
    remote = {"Called": number, "Caller": "SIP: 987654"} if kind == 3 else {"Caller": number, "Called": "SIP: 987654"}
    return {"Id": call_id, "Type": kind, "Name": name, "Device": "FRITZ!Fon C6", "Date": date, "Duration": duration, **remote}


class FakeFritzBox:
    def __init__(self, call_monitor: bool = True) -> None:
        self.port = 0
        self.down_rate = 12_500_000
        self.up_rate = 2_500_000
        self.actions: list[str] = []
        # Earlier samples of the online monitor, newest first.
        self._down = [9_000_000, 4_000_000, 15_000_000, 6_000_000] * 5
        self._up = [1_500_000, 800_000, 2_000_000, 1_000_000] * 5
        # The box fills in names from its phone book; Anna's number is stored
        # differently there, so only the app's own lookup finds her.
        self.calls = [
            _call(3, 2, "0301234567", "", 10, "0:00"),
            _call(2, 3, "01715550123", "Ben Krüger", 95, "0:12"),
            _call(1, 1, "0899876543", "", 60 * 26, "0:04"),
        ]
        # The IP phones the box lists over X_VoIP, see test_fritzbox_phone.py.
        self.ip_phones = "<List />"
        self._call_monitor = call_monitor
        self._monitor_clients: list[asyncio.StreamWriter] = []
        self._servers: list[asyncio.Server] = []
        self._connections: set[asyncio.StreamWriter] = set()
        self._nonce = secrets.token_hex(8)

    async def __aenter__(self) -> FakeFritzBox:
        server = await asyncio.start_server(self._handle_http, "127.0.0.1", 0)
        self.port = server.sockets[0].getsockname()[1]
        self._servers.append(server)
        if self._call_monitor:
            try:
                self._servers.append(await asyncio.start_server(self._handle_monitor, "127.0.0.1", CALL_MONITOR_PORT))
            except OSError as error:
                await self.__aexit__()
                pytest.skip(f"cannot listen on the call monitor port {CALL_MONITOR_PORT}: {error}")
        return self

    async def __aexit__(self, *exc: object) -> None:
        await self.stop()

    async def stop(self) -> None:
        """Goes away like a box that is switched off. The app keeps its
        connections open, and wait_closed() waits for every one of them, so
        they are closed here first."""
        for server in self._servers:
            server.close()
        for writer in list(self._connections):
            writer.close()
        for server in self._servers:
            await asyncio.wait_for(server.wait_closed(), timeout=5)
        self._servers.clear()

    @property
    def address(self) -> str:
        return f"127.0.0.1:{self.port}"

    async def wait_for_call_monitor(self, timeout_s: float = 10) -> None:
        for _ in range(int(timeout_s / 0.1)):
            if self._monitor_clients:
                return
            await asyncio.sleep(0.1)
        pytest.fail("the app never connected to the call monitor")

    async def monitor(self, *fields: object) -> None:
        line = datetime.now().strftime("%d.%m.%y %H:%M:%S") + ";" + ";".join(str(f) for f in fields) + ";\r\n"
        for writer in self._monitor_clients:
            writer.write(line.encode())
            await writer.drain()

    async def _handle_monitor(self, reader: asyncio.StreamReader, writer: asyncio.StreamWriter) -> None:
        self._connections.add(writer)
        self._monitor_clients.append(writer)
        try:
            await reader.read()
        except ConnectionError:
            pass
        finally:
            self._monitor_clients.remove(writer)
            self._connections.discard(writer)
            writer.close()

    def _authorized(self, method: str, header: str) -> bool:
        if not header.startswith("Digest "):
            return False
        fields = {k: quoted or plain for k, quoted, plain in re.findall(r'(\w+)=(?:"([^"]*)"|([^,\s]+))', header)}
        if fields.get("username") != USER or fields.get("nonce") != self._nonce:
            return False
        ha1 = _md5(f"{USER}:{REALM}:{PASSWORD}")
        ha2 = _md5(f"{method}:{fields.get('uri', '')}")
        if "qop" in fields:
            expected = _md5(f"{ha1}:{self._nonce}:{fields.get('nc')}:{fields.get('cnonce')}:{fields['qop']}:{ha2}")
        else:
            expected = _md5(f"{ha1}:{self._nonce}:{ha2}")
        return fields.get("response") == expected

    def _soap(self, service: str, action: str, arguments: dict) -> dict | tuple[int, str]:
        """The answer to a SOAP action, or (errorCode, errorDescription)."""
        own = "http://192.168.178.1:49000"
        name = service.split(":")[-2]
        if name == "DeviceInfo" and action == "GetInfo":
            return {"NewModelName": MODEL, "NewSerialNumber": "3CA62F001122", "NewSoftwareVersion": "164.08.00"}
        # Like a FRITZ!Box 7590 with FRITZ!OS 8: the samples come newest
        # first, in bytes per second, and there is no GetAddonInfos on TR-064.
        if name == "WANCommonInterfaceConfig" and action == "X_AVM-DE_GetOnlineMonitor":
            self._down.insert(0, self.down_rate)
            self._up.insert(0, self.up_rate)
            del self._down[20:], self._up[20:]
            return {"NewTotalNumberSyncGroups": 1, "NewSyncGroupName": "sync_ata", "NewSyncGroupMode": "ATA",
                    "Newmax_ds": 31_250_000, "Newmax_us": 6_250_000,
                    "Newds_current_bps": ",".join(map(str, self._down)), "Newus_current_bps": ",".join(map(str, self._up)),
                    "Newmc_current_bps": ",".join("0" * 20)}
        # The internet connection is the PPP one; this box has no
        # WANIPConnection at all.
        if name == "WANPPPConnection" and action == "GetStatusInfo":
            return {"NewConnectionStatus": "Connected", "NewUptime": 3 * 86400 + 4 * 3600 + 120}
        if name == "WANPPPConnection" and action == "GetExternalIPAddress":
            return {"NewExternalIPAddress": "203.0.113.7"}
        if name == "Hosts" and action == "X_AVM-DE_GetHostListPath":
            return {"NewX_AVM-DE_HostListPath": f"/devicehostlist.lua?sid={SID}"}
        if name == "X_AVM-DE_OnTel" and action == "GetCallList":
            return {"NewCallListURL": f"{own}/calllist.lua?sid={SID}"}
        if name == "X_AVM-DE_OnTel" and action == "GetPhonebookList":
            return {"NewPhonebookList": "0"}
        if name == "X_AVM-DE_OnTel" and action == "GetPhonebook" and arguments.get("NewPhonebookID") == "0":
            return {"NewPhonebookURL": f"{own}/phonebook.lua?sid={SID}&pbid=0", "NewPhonebookName": "Telefonbuch"}
        if name == "X_VoIP" and action == "X_AVM-DE_GetClients":
            return {"NewX_AVM-DE_ClientList": self.ip_phones}
        return 401, "Invalid Action"

    def _file(self, path: str) -> str | None:
        if path == "/devicehostlist.lua":
            hosts = [("desktop", "Ethernet", 1), ("phone", "802.11", 1), ("laptop", "802.11", 1), ("tv", "802.11", 0)]
            items = "".join(f"<Item><HostName>{n}</HostName><InterfaceType>{t}</InterfaceType><Active>{a}</Active></Item>" for n, t, a in hosts)
            return f'<?xml version="1.0"?><List>{items}</List>'
        if path == "/calllist.lua":
            calls = "".join("<Call>" + "".join(f"<{k}>{escape(str(v))}</{k}>" for k, v in call.items()) + "</Call>" for call in self.calls)
            return f'<?xml version="1.0" encoding="UTF-8"?><root><timestamp>1</timestamp>{calls}</root>'
        if path == "/phonebook.lua":
            contacts = [("Anna Berger", "+49 30 1234567"), ("Ben Krüger", "0171 5550123")]
            body = "".join(f'<contact><person><realName>{n}</realName></person><telephony><number type="home">{p}</number></telephony></contact>' for n, p in contacts)
            return f'<?xml version="1.0" encoding="utf-8"?><phonebooks><phonebook name="Telefonbuch">{body}</phonebook></phonebooks>'
        return None

    async def _handle_http(self, reader: asyncio.StreamReader, writer: asyncio.StreamWriter) -> None:
        self._connections.add(writer)
        def respond(status: str, body: str = "", headers: dict | None = None) -> None:
            data = body.encode()
            head = [f"HTTP/1.1 {status}", f"Content-Length: {len(data)}", 'Content-Type: text/xml; charset="utf-8"']
            head += [f"{k}: {v}" for k, v in (headers or {}).items()]
            writer.write(("\r\n".join(head) + "\r\n\r\n").encode() + data)

        try:
            while True:
                line = await reader.readline()
                if not line:
                    break
                method, target, _ = line.decode().split(" ", 2)
                headers: dict[str, str] = {}
                while (header := await reader.readline()) not in (b"\r\n", b"\n", b""):
                    key, value = header.decode().split(":", 1)
                    headers[key.strip().lower()] = value.strip()
                body = await reader.readexactly(int(headers.get("content-length", "0")))
                url = urlsplit(target)
                if method == "GET":
                    content = self._file(url.path) if parse_qs(url.query).get("sid") == [SID] else None
                    respond("200 OK", content) if content is not None else respond("404 Not Found")
                elif not self._authorized(method, headers.get("authorization", "")):
                    challenge = f'Digest realm="{REALM}", nonce="{self._nonce}", algorithm=MD5, qop="auth"'
                    respond("401 Unauthorized", headers={"WWW-Authenticate": challenge})
                else:
                    service, action = headers.get("soapaction", "").strip('"').split("#")
                    self.actions.append(action)
                    request = body.decode()
                    arguments = dict(re.findall(r"<(New\w+)>([^<]*)</\1>", request))
                    answer = self._soap(service, action, arguments)
                    envelope = '<?xml version="1.0"?><s:Envelope xmlns:s="http://schemas.xmlsoap.org/soap/envelope/" s:encodingStyle="http://schemas.xmlsoap.org/soap/encoding/"><s:Body>{}</s:Body></s:Envelope>'
                    if isinstance(answer, tuple):
                        fault = f'<s:Fault><faultcode>s:Client</faultcode><faultstring>UPnPError</faultstring><detail><UPnPError xmlns="urn:dslforum-org:control-1-0"><errorCode>{answer[0]}</errorCode><errorDescription>{answer[1]}</errorDescription></UPnPError></detail></s:Fault>'
                        respond("500 Internal Server Error", envelope.format(fault))
                    else:
                        values = "".join(f"<{k}>{escape(str(v))}</{k}>" for k, v in answer.items())
                        respond("200 OK", envelope.format(f'<u:{action}Response xmlns:u="{service}">{values}</u:{action}Response>'))
                await writer.drain()
        except (asyncio.IncompleteReadError, ConnectionError):
            pass
        finally:
            self._connections.discard(writer)
            writer.close()


async def _add_box(app: ChuckClient, address: str, password: str) -> None:
    await choose_add_account(app, "accountsAddFritzBox")
    await app.wait("fritzBoxAccountDialog", property="opened", value=True, timeout=3000)
    await app.click("fritzBoxHost")
    await app.keys("fritzBoxHost", shortcut="Ctrl+A")
    await app.keys("fritzBoxHost", text=address)
    await app.click("fritzBoxUser")
    await app.keys("fritzBoxUser", shortcut="Ctrl+A")
    await app.keys("fritzBoxUser", text=USER)
    await app.click("fritzBoxPassword")
    await app.keys("fritzBoxPassword", text=password)
    await app.click("fritzBoxConnect")


async def _add_box_and_start(app: ChuckClient, box: FakeFritzBox, example: int) -> None:
    await open_accounts(app)
    await _add_box(app, box.address, PASSWORD)
    await app.wait("fritzBoxAccountDialog", property="visible", value=False, timeout=10000)
    if not await start_example_widget(app, example):
        pytest.skip("example widget not present (is example content shipped/enabled?)")


async def _stop_widgets(app: ChuckClient) -> None:
    if (await app.get(MANAGER, props="activeWidgetsCounter"))["activeWidgetsCounter"] > 0:
        await app.invoke(MANAGER, "removeAllRunningWidgets", False)
    await app.wait(MANAGER, property="activeWidgetsCounter", value=0, timeout=20000)


async def _text(client: ChuckClient, name: str) -> str:
    return (await client.get(name, props="text"))["text"]


async def _wait_text(client: ChuckClient, name: str, matches, timeout_s: float = 5) -> str:
    """Wait for an item's text, looking the item up again each time: the call
    list's rows are rebuilt whenever the list changes, which ends a chuck
    wait on one of them."""
    if isinstance(matches, str):
        expected = matches
        matches = lambda text: text == expected  # noqa: E731
    text = ""
    for _ in range(int(timeout_s / 0.1)):
        try:
            text = await _text(client, name)
        except ChuckError:
            text = ""
        if matches(text):
            return text
        await asyncio.sleep(0.1)
    pytest.fail(f"{name} never matched, last text: {text!r}")


@pytest.mark.asyncio
async def test_add_fritzbox(harness_port: int, tmp_path: Path) -> None:
    async with FakeFritzBox(call_monitor=False) as box, ChuckClient(port=harness_port) as app:
        await open_accounts(app)
        await app.wait("accountsEmpty", property="visible", value=True, timeout=3000)
        await app.click("accountsAdd")
        await app.wait("accountsAddMenu", property="opened", value=True, timeout=3000)
        await asyncio.sleep(0.3)
        await app.screenshot(save_to=tmp_path / "accounts_add_menu.png")
        print(f"screenshot: {tmp_path / 'accounts_add_menu.png'}")
        await app.keys(key="Escape")
        await app.wait("accountsAddMenu", property="visible", value=False, timeout=3000)

        await choose_add_account(app, "accountsAddFritzBox")
        await app.wait("fritzBoxAccountDialog", property="opened", value=True, timeout=3000)
        await app.click("fritzBoxHowToToggle")
        await app.wait("fritzBoxHowTo", property="expanded", value=True, timeout=3000)
        await asyncio.sleep(0.3)
        await app.screenshot(save_to=tmp_path / "fritzbox_dialog_howto.png")
        print(f"screenshot: {tmp_path / 'fritzbox_dialog_howto.png'}")
        await app.keys("fritzBoxHost", key="Escape")
        await app.wait("fritzBoxAccountDialog", property="visible", value=False, timeout=3000)

        await _add_box(app, box.address, "wrong-password")
        await app.wait("fritzBoxError", property="visible", value=True, timeout=15000)
        text = await _text(app, "fritzBoxError")
        assert "did not accept" in text, text
        await app.screenshot(save_to=tmp_path / "fritzbox_dialog_error.png")
        print(f"screenshot: {tmp_path / 'fritzbox_dialog_error.png'}")

        await app.keys("fritzBoxPassword", shortcut="Ctrl+A")
        await app.keys("fritzBoxPassword", text=PASSWORD)
        await app.click("fritzBoxConnect")
        await app.wait("fritzBoxAccountDialog", property="visible", value=False, timeout=10000)
        await app.wait("account0", property="visible", value=True, timeout=5000)
        assert await _text(app, "accountName0") == MODEL
        await asyncio.sleep(0.3)
        await app.screenshot(save_to=tmp_path / "fritzbox_accounts_list.png")
        print(f"screenshot: {tmp_path / 'fritzbox_accounts_list.png'}")

        await app.click("accountRemove0")
        await app.wait("removeAccountDialog", property="opened", value=True, timeout=3000)
        await app.click("removeAccountConfirm")
        await app.wait("accountsEmpty", property="visible", value=True, timeout=5000)


@pytest.mark.asyncio
async def test_fritzbox_network_widget(harness_port: int, tmp_path: Path) -> None:
    async with FakeFritzBox(call_monitor=False) as box, ChuckClient(port=harness_port) as app:
        await _add_box_and_start(app, box, EXAMPLE_WIDGET_FRITZBOX_NETWORK)
        try:
            port = await widget_tester_port(app, "widget_fritzbox_network")
            async with child_client(port) as widget:
                await widget.wait("widgetRoot", property="opacity", value=1, timeout=20000)
                await widget.wait("fritzBoxNetwork", property="connected", value=True, timeout=15000)
                await widget.wait("fritzBoxDownRate", property="text", value="100", timeout=10000)
                assert await _text(widget, "fritzBoxUpRate") == "20"
                # The box has no WANIPConnection; the PPP one is the internet
                # connection.
                await widget.wait("fritzBoxExternalIp", property="text", value="203.0.113.7", timeout=10000)
                assert await _text(widget, "fritzBoxOnline") == "Online"
                assert await _text(widget, "fritzBoxUptime") == "3 d 4 h"
                await widget.wait("fritzBoxDevices", property="text", value="3 · 2 Wi-Fi", timeout=10000)
                # A network widget never asks for calls.
                assert not any(a.startswith("GetCall") or a.startswith("GetPhonebook") for a in box.actions), box.actions

                await app.wait(MANAGER, property="widgetsEditMode", value=True, timeout=5000)
                await app.click("miWidgetsEditMode")
                await app.wait(MANAGER, property="widgetsEditMode", value=False, timeout=5000)
                for down, up in ((31_250_000, 1_250_000), (18_750_000, 4_000_000), (25_000_000, 3_000_000)):
                    box.down_rate, box.up_rate = down, up
                    await widget.wait("fritzBoxDownRate", property="text", value=str(down * 8 // 1_000_000), timeout=8000)
                await asyncio.sleep(0.5)
                # The frame the widget's preview.png is taken from.
                await widget.screenshot(save_to=tmp_path / "fritzbox_network_preview.png")
                print(f"screenshot: {tmp_path / 'fritzbox_network_preview.png'}")

                # A box that goes away: the widget says so instead of showing
                # its last readings.
                await box.stop()
                await widget.wait("fritzBoxNote", property="visible", value=True, timeout=20000)
                note = await _text(widget, "fritzBoxNote")
                assert "Cannot reach the FRITZ!Box" in note, note
                await widget.screenshot(save_to=tmp_path / "fritzbox_network_unreachable.png")
                print(f"screenshot: {tmp_path / 'fritzbox_network_unreachable.png'}")
        finally:
            await _stop_widgets(app)


@pytest.mark.asyncio
async def test_fritzbox_calls_widget(harness_port: int, tmp_path: Path) -> None:
    async with FakeFritzBox() as box, ChuckClient(port=harness_port) as app:
        await _add_box_and_start(app, box, EXAMPLE_WIDGET_FRITZBOX_CALLS)
        try:
            port = await widget_tester_port(app, "widget_fritzbox_calls")
            async with child_client(port) as widget:
                await widget.wait("widgetRoot", property="opacity", value=1, timeout=20000)
                await widget.wait("fritzBoxCalls", property="connected", value=True, timeout=15000)
                await box.wait_for_call_monitor()
                await widget.wait("fritzBoxMonitorHint", property="visible", value=False, timeout=5000)
                # The box left Anna's name out; the phone book has her number
                # as +49 30 1234567.
                await _wait_text(widget, "fritzBoxCallName0", "Anna Berger", timeout_s=10)
                assert await _text(widget, "fritzBoxCallName1") == "Ben Krüger"
                assert await _text(widget, "fritzBoxCallName2") == "0899876543"
                # Only the missed call of the last 24 hours counts.
                await widget.wait("fritzBoxMissed", property="visible", value=True, timeout=5000)
                assert await _text(widget, "fritzBoxMissed") == "1 missed"
                assert "X_AVM-DE_GetOnlineMonitor" not in box.actions, box.actions

                await app.wait(MANAGER, property="widgetsEditMode", value=True, timeout=5000)
                await app.click("miWidgetsEditMode")
                await app.wait(MANAGER, property="widgetsEditMode", value=False, timeout=5000)

                # Ben calls: the call monitor sends only his number.
                await box.monitor("RING", 0, "01715550123", "987654", "SIP0")
                await widget.wait("fritzBoxActiveCall", property="visible", value=True, timeout=5000)
                assert await _text(widget, "fritzBoxActiveName") == "Ben Krüger"
                state = await _text(widget, "fritzBoxActiveState")
                assert state.startswith("Incoming call"), state
                await asyncio.sleep(0.6)
                await widget.screenshot(save_to=tmp_path / "fritzbox_calls_ringing.png")
                print(f"screenshot: {tmp_path / 'fritzbox_calls_ringing.png'}")

                await box.monitor("CONNECT", 0, 10, "01715550123")
                state = await _wait_text(widget, "fritzBoxActiveState", lambda text: text.startswith("On the phone"))
                assert state.endswith("· 01715550123"), state
                # The call's duration counts up.
                await _wait_text(widget, "fritzBoxActiveState", lambda text: "· 0:02 ·" in text)
                await widget.screenshot(save_to=tmp_path / "fritzbox_calls_connected.png")
                print(f"screenshot: {tmp_path / 'fritzbox_calls_connected.png'}")

                # Hanging up ends the card, and the box's call list, which
                # now has the call on top, is read again.
                box.calls.insert(0, _call(4, 1, "01715550123", "Ben Krüger", 0, "0:03"))
                await box.monitor("DISCONNECT", 0, 185)
                await widget.wait("fritzBoxActiveCall", property="visible", value=False, timeout=5000)
                await _wait_text(widget, "fritzBoxCallName0", "Ben Krüger", timeout_s=10)
                await _wait_text(widget, "fritzBoxCallName1", "Anna Berger")

                # An outgoing call without a phone book entry.
                await box.monitor("CALL", 1, 10, "987654", "040555666", "SIP0")
                await widget.wait("fritzBoxActiveName", property="text", value="040555666", timeout=5000)
                assert await _text(widget, "fritzBoxActiveState") == "Calling…"
                await box.monitor("DISCONNECT", 1, 0)
                await widget.wait("fritzBoxActiveCall", property="visible", value=False, timeout=5000)
                await asyncio.sleep(2)
                # The frame the widget's preview.png is taken from.
                await widget.screenshot(save_to=tmp_path / "fritzbox_calls_preview.png")
                print(f"screenshot: {tmp_path / 'fritzbox_calls_preview.png'}")
        finally:
            await _stop_widgets(app)


@pytest.mark.asyncio
async def test_fritzbox_calls_without_call_monitor(harness_port: int) -> None:
    """A box whose call monitor is off still shows its call list, with a hint
    how to turn the monitor on."""
    async with FakeFritzBox(call_monitor=False) as box, ChuckClient(port=harness_port) as app:
        await _add_box_and_start(app, box, EXAMPLE_WIDGET_FRITZBOX_CALLS)
        try:
            port = await widget_tester_port(app, "widget_fritzbox_calls")
            async with child_client(port) as widget:
                await widget.wait("fritzBoxCalls", property="connected", value=True, timeout=20000)
                await _wait_text(widget, "fritzBoxCallName0", "Anna Berger", timeout_s=10)
                await widget.wait("fritzBoxMonitorHint", property="visible", value=True, timeout=10000)
        finally:
            await _stop_widgets(app)
