# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
"""Settings ▸ Accounts and the widgets that use them.

A small fake Home Assistant server and a fake Bambu Lab printer stand in for
real ones. The app runs with --isolated-appdata, which gives it and its
widget processes their own account list and password store entries, so the
user's accounts are never touched.
"""
from __future__ import annotations

import asyncio
import json
import ssl
import struct
from pathlib import Path

import pytest
from chuck import ChuckClient
from helpers import (
    EXAMPLE_WIDGET_BAMBULAB,
    EXAMPLE_WIDGET_HOME_ASSISTANT,
    MANAGER,
    child_client,
    find_index_by_example,
    widget_tester_port,
)
from websockets.asyncio.server import serve

VALID_TOKEN = "valid-token"
HA_FOLDER = "widget_home_assistant"
BAMBU_FOLDER = "widget_bambulab"
BAMBU_SERIAL = "01P00A123456789"
BAMBU_ACCESS_CODE = "12345678"
# The same self-signed certificate tst_bambulab uses.
BAMBU_CERT_DIR = Path(__file__).resolve().parents[4] / "ScreenPlayIntegrations" / "tests" / "assets"


class FakeHomeAssistant:
    """Answers auth, get_config, get_states, the registries,
    subscribe_entities and call_service like Home Assistant does."""

    def __init__(self) -> None:
        self.service_calls: list[dict] = []
        self.light_on = True
        # Set to answer service calls with this error, as Home Assistant does
        # when a device refuses.
        self.service_error: str | None = None
        # Set to leave service calls unanswered and the state unchanged, like a
        # light group whose bulbs switch but never report it.
        self.hang_calls = False
        self._held: list[tuple] = []
        self.port = 0
        self._server = None

    async def __aenter__(self) -> FakeHomeAssistant:
        self._server = await serve(self._handle, "127.0.0.1", 0)
        self.port = self._server.sockets[0].getsockname()[1]
        return self

    async def __aexit__(self, *exc: object) -> None:
        self._server.close()
        await self._server.wait_closed()

    @property
    def address(self) -> str:
        return f"127.0.0.1:{self.port}"

    async def answer_held_calls(self, error: str) -> None:
        for send, msg_id in self._held:
            await send({"id": msg_id, "type": "result", "success": False, "error": {"code": "home_assistant_error", "message": error}})
        self._held.clear()

    async def _handle(self, socket) -> None:
        async def send(message: dict) -> None:
            await socket.send(json.dumps(message))

        await send({"type": "auth_required", "ha_version": "2026.10.0"})
        subscription = 0
        async for text in socket:
            message = json.loads(text)
            kind = message.get("type")
            msg_id = message.get("id")
            if kind == "auth":
                ok = message.get("access_token") == VALID_TOKEN
                await send({"type": "auth_ok"} if ok else {"type": "auth_invalid", "message": "Invalid access token"})
            elif kind == "get_config":
                await send({"id": msg_id, "type": "result", "success": True, "result": {"location_name": "Test Home"}})
            elif kind == "get_states":
                await send({"id": msg_id, "type": "result", "success": True, "result": [
                    {"entity_id": "light.desk", "state": "on" if self.light_on else "off", "attributes": {"friendly_name": "Desk"}},
                ]})
            elif kind == "config/area_registry/list":
                await send({"id": msg_id, "type": "result", "success": True, "result": [{"area_id": "office", "name": "Office"}]})
            elif kind == "config/device_registry/list":
                await send({"id": msg_id, "type": "result", "success": True, "result": []})
            elif kind == "config/entity_registry/list_for_display":
                await send({"id": msg_id, "type": "result", "success": True, "result": {"entities": [{"ei": "light.desk", "ai": "office"}]}})
            elif kind == "subscribe_entities":
                subscription = msg_id
                await send({"id": msg_id, "type": "result", "success": True, "result": None})
                state = "on" if self.light_on else "off"
                added = {e: {"s": state, "a": {"friendly_name": "Desk"}, "lc": 1700000000} for e in message["entity_ids"] if e == "light.desk"}
                await send({"id": msg_id, "type": "event", "event": {"a": added}})
            elif kind in ("call_service", "unsubscribe_events", "ping"):
                if kind == "call_service":
                    self.service_calls.append(message)
                    if self.hang_calls:
                        self._held.append((send, msg_id))
                        continue
                    # Like Home Assistant: the state change comes before the result.
                    if "light.desk" in message.get("target", {}).get("entity_id", []):
                        self.light_on = message["service"] != "turn_off"
                        if subscription:
                            await send({"id": subscription, "type": "event", "event": {"c": {"light.desk": {"+": {"s": "on" if self.light_on else "off"}}}}})
                if kind == "ping":
                    reply = {"id": msg_id, "type": "pong"}
                elif kind == "call_service" and self.service_error:
                    reply = {"id": msg_id, "type": "result", "success": False, "error": {"code": "home_assistant_error", "message": self.service_error}}
                else:
                    reply = {"id": msg_id, "type": "result", "success": True, "result": {}}
                await send(reply)


def _mqtt_string(text: bytes) -> bytes:
    return struct.pack(">H", len(text)) + text


def _mqtt_packet(header: int, body: bytes) -> bytes:
    length = len(body)
    encoded = bytearray()
    while True:
        byte = length % 128
        length //= 128
        encoded.append(byte | (0x80 if length else 0))
        if not length:
            break
    return bytes([header]) + bytes(encoded) + body


class FakeBambuPrinter:
    """A Bambu Lab printer's local MQTT broker: TLS with a self-signed
    certificate, the "bblp" login and a full report on "pushall"."""

    def __init__(self) -> None:
        self.port = 0
        self._server = None
        self._clients: list[asyncio.StreamWriter] = []
        self.report = {
            "gcode_state": "RUNNING",
            "stg_cur": 0,
            "subtask_name": "3DBenchy",
            "mc_percent": 42,
            "mc_remaining_time": 97,
            "layer_num": 61,
            "total_layer_num": 240,
            "nozzle_temper": 219.6,
            "nozzle_target_temper": 220,
            "bed_temper": 54.9,
            "bed_target_temper": 55,
            "chamber_temper": 31,
            "cooling_fan_speed": "15",
            "spd_lvl": 2,
            "ams": {"tray_now": "0", "ams": [{"id": "0", "tray": [
                {"id": "0", "tray_type": "PLA", "tray_color": "FF6A13FF", "remain": 80},
                {"id": "1", "tray_type": "PETG", "tray_color": "1F1F1FFF", "remain": 35},
                {"id": "2", "tray_type": "PLA", "tray_color": "F2F2F2FF", "remain": 100},
                {"id": "3", "tray_type": "TPU", "tray_color": "3A7BD5FF", "remain": 60},
            ]}]},
        }

    async def __aenter__(self) -> FakeBambuPrinter:
        context = ssl.create_default_context(ssl.Purpose.CLIENT_AUTH)
        context.load_cert_chain(BAMBU_CERT_DIR / "fake_printer.crt", BAMBU_CERT_DIR / "fake_printer.key")
        self._server = await asyncio.start_server(self._handle, "127.0.0.1", 0, ssl=context)
        self.port = self._server.sockets[0].getsockname()[1]
        return self

    async def __aexit__(self, *exc: object) -> None:
        self._server.close()
        await self._server.wait_closed()

    @property
    def address(self) -> str:
        return f"127.0.0.1:{self.port}"

    def _publish(self, writer: asyncio.StreamWriter, message: dict) -> None:
        body = _mqtt_string(f"device/{BAMBU_SERIAL}/report".encode()) + json.dumps(message).encode()
        writer.write(_mqtt_packet(0x30, body))

    async def update(self, **fields: object) -> None:
        """Sends a partial report, as the printer does while it prints."""
        self.report.update(fields)
        for writer in self._clients:
            self._publish(writer, {"print": fields})
            await writer.drain()

    async def _handle(self, reader: asyncio.StreamReader, writer: asyncio.StreamWriter) -> None:
        try:
            while True:
                header = (await reader.readexactly(1))[0]
                length, multiplier = 0, 1
                while True:
                    byte = (await reader.readexactly(1))[0]
                    length += (byte & 0x7F) * multiplier
                    multiplier *= 128
                    if not byte & 0x80:
                        break
                body = await reader.readexactly(length)
                kind = header >> 4
                if kind == 1:
                    # CONNECT: protocol name, level, flags, keep alive, then
                    # client id, username and password.
                    offset = 2 + struct.unpack(">H", body[:2])[0] + 1
                    flags = body[offset]
                    offset += 3
                    fields = []
                    while offset < len(body):
                        size = struct.unpack(">H", body[offset:offset + 2])[0]
                        fields.append(body[offset + 2:offset + 2 + size])
                        offset += 2 + size
                    username = fields[1] if flags & 0x80 else b""
                    password = fields[2] if flags & 0x40 else b""
                    accepted = username == b"bblp" and password == BAMBU_ACCESS_CODE.encode()
                    writer.write(bytes([0x20, 0x02, 0x00, 0x00 if accepted else 0x05]))
                elif kind == 8:
                    writer.write(bytes([0x90, 0x03]) + body[:2] + bytes([0x00]))
                elif kind == 3:
                    size = struct.unpack(">H", body[:2])[0]
                    request = json.loads(body[2 + size:])
                    if "info" in request:
                        self._publish(writer, {"info": {"command": "get_version", "module": [{"name": "ota", "product_name": "Bambu Lab P1S"}]}})
                    elif request.get("pushing", {}).get("command") == "pushall":
                        self._publish(writer, {"print": self.report})
                        if writer not in self._clients:
                            self._clients.append(writer)
                elif kind == 12:
                    writer.write(bytes([0xD0, 0x00]))
                await writer.drain()
        except (asyncio.IncompleteReadError, ConnectionError, ssl.SSLError):
            pass
        finally:
            if writer in self._clients:
                self._clients.remove(writer)
            writer.close()


async def _open_accounts(app: ChuckClient) -> None:
    await app.wait("gridView", property="visible", value=True, timeout=10000)
    await app.click("Settings")
    await app.wait("settingsAccounts", property="visible", value=True, timeout=5000)
    await app.wait("stackView", property="busy", value=False, timeout=5000)
    y = (await app.get("settingsAccounts", props="y"))["y"]
    await app.set("settingsFlickable", "contentY", y)
    await asyncio.sleep(0.3)


async def _add_server(app: ChuckClient, address: str, token: str) -> None:
    await app.click("accountsAddHomeAssistant")
    await app.wait("homeAssistantAccountDialog", property="opened", value=True, timeout=3000)
    await app.click("homeAssistantServer")
    await app.keys("homeAssistantServer", text=address)
    await app.click("homeAssistantToken")
    await app.keys("homeAssistantToken", text=token)
    await app.click("homeAssistantConnect")


@pytest.mark.asyncio
async def test_add_and_remove_home_assistant_server(harness_port: int, tmp_path: Path) -> None:
    async with FakeHomeAssistant() as server, ChuckClient(port=harness_port) as app:
        await _open_accounts(app)
        await app.wait("accountsEmpty", property="visible", value=True, timeout=3000)

        await _add_server(app, server.address, "wrong-token")
        await app.wait("homeAssistantError", property="visible", value=True, timeout=10000)
        text = (await app.get("homeAssistantError", props="text"))["text"]
        assert "did not accept" in text, text
        await app.screenshot(save_to=tmp_path / "accounts_dialog_error.png")
        print(f"screenshot: {tmp_path / 'accounts_dialog_error.png'}")

        await app.keys("homeAssistantToken", shortcut="Ctrl+A")
        await app.keys("homeAssistantToken", text=VALID_TOKEN)
        await app.click("homeAssistantConnect")
        await app.wait("homeAssistantAccountDialog", property="visible", value=False, timeout=10000)
        await app.wait("account0", property="visible", value=True, timeout=5000)
        await asyncio.sleep(0.3)
        await app.screenshot(save_to=tmp_path / "accounts_list.png")
        print(f"screenshot: {tmp_path / 'accounts_list.png'}")

        await app.click("accountRemove0")
        await app.wait("removeAccountDialog", property="opened", value=True, timeout=3000)
        await app.click("removeAccountConfirm")
        await app.wait("accountsEmpty", property="visible", value=True, timeout=5000)


@pytest.mark.asyncio
async def test_widget_uses_the_only_server(harness_port: int, tmp_path: Path) -> None:
    """With one server the widget connects without anything to pick, the
    Configure page finds an area on that server, the widget shows it, and
    drops back to its note once the account is removed."""
    async with FakeHomeAssistant() as server, ChuckClient(port=harness_port) as app:
        await _open_accounts(app)
        await _add_server(app, server.address, VALID_TOKEN)
        await app.wait("account0", property="visible", value=True, timeout=10000)
        await app.wait("homeAssistantAccountDialog", property="visible", value=False, timeout=5000)

        await app.click("Installed")
        await app.wait("gridView", property="visible", value=True, timeout=10000)
        index = await find_index_by_example(app, EXAMPLE_WIDGET_HOME_ASSISTANT)
        if index is None:
            pytest.skip("example widget not present (is example content shipped/enabled?)")
        item = f"installedItem{index}"
        try:
            for _ in range(25):
                await app.hover(item)
                try:
                    await app.click("btnStartWidget", root=item)
                    break
                except Exception:
                    await asyncio.sleep(0.2)
            await app.wait(MANAGER, property="activeWidgetsCounter", value=1, timeout=20000)
            port = await widget_tester_port(app, HA_FOLDER)
            async with child_client(port) as widget:
                await widget.wait("widgetRoot", property="opacity", value=1, timeout=20000)
                await widget.wait("homeAssistant", property="connected", value=True, timeout=10000)

                # Starting a widget enters edit mode; leave it first.
                await app.wait(MANAGER, property="widgetsEditMode", value=True, timeout=5000)
                await app.click("miWidgetsEditMode")
                await app.wait(MANAGER, property="widgetsEditMode", value=False, timeout=5000)
                await app.click("ContentSettings")
                await app.wait("contentSettingsView", property="visible", value=True, timeout=5000)
                await app.wait("stackView", property="busy", value=False, timeout=5000)
                await app.click("contentSettingsTabWidgets")
                await app.wait("widgetDetailsTitle", property="text", value="Home Assistant", timeout=5000)
                # The suggestions come from the server, through the manager's
                # own connection.
                await app.click("settingListInput_entities")
                await app.keys("settingListInput_entities", text="offi")
                await app.wait("settingListMatch_entities_0", property="visible", value=True, timeout=10000)
                match = (await app.get("settingListMatch_entities_0", props="text"))["text"]
                assert match.startswith("Office"), match
                await app.screenshot(save_to=tmp_path / "configure_entity_search.png")
                print(f"screenshot: {tmp_path / 'configure_entity_search.png'}")
                await app.click("settingListMatch_entities_0")

                await widget.wait("homeAssistantEntity0", property="visible", value=True, timeout=5000)
                ids = (await widget.get("homeAssistant", props="entityIds"))["entityIds"]
                assert ids == ["area.office"], ids

                # Off and on again: the switch follows the server, and the
                # widget stays responsive throughout.
                await widget.wait("homeAssistantToggle0", property="checked", value=True, timeout=5000)
                await widget.click("homeAssistantToggle0")
                await widget.wait("homeAssistantToggle0", property="checked", value=False, timeout=5000)
                await widget.click("homeAssistantToggle0")
                await widget.wait("homeAssistantToggle0", property="checked", value=True, timeout=5000)
                assert [c["service"] for c in server.service_calls] == ["turn_off", "turn_on"], server.service_calls

                # A refused call shows its error, and the widget keeps working.
                server.service_error = "Operation aborted"
                await widget.click("homeAssistantToggle0")
                await widget.wait("homeAssistantError", property="text", value="Operation aborted", timeout=5000)
                await widget.click("homeAssistantToggle0")
                await asyncio.sleep(1)
                assert len(server.service_calls) == 4, server.service_calls
                server.service_error = None

                # A server that never confirms must not lock the switch: it
                # shows the press, and the next press still goes out.
                await widget.wait("homeAssistantToggle0", property="checked", value=True, timeout=5000)
                server.hang_calls = True
                await widget.click("homeAssistantToggle0")
                await widget.wait("homeAssistantToggle0", property="checked", value=False, timeout=5000)
                await widget.click("homeAssistantToggle0")
                await widget.wait("homeAssistantToggle0", property="checked", value=True, timeout=5000)
                assert [c["service"] for c in server.service_calls[4:]] == ["turn_off", "turn_on"], server.service_calls
                server.hang_calls = False
                await server.answer_held_calls("Operation aborted")
                await widget.wait("homeAssistantError", property="text", value="Operation aborted", timeout=5000)
                await asyncio.sleep(0.5)
                await widget.screenshot(save_to=tmp_path / "widget_connected.png")
                print(f"screenshot: {tmp_path / 'widget_connected.png'}")

                await app.click("Settings")
                await app.wait("settingsAccounts", property="visible", value=True, timeout=5000)
                await app.wait("stackView", property="busy", value=False, timeout=5000)
                y = (await app.get("settingsAccounts", props="y"))["y"]
                await app.set("settingsFlickable", "contentY", y)
                await asyncio.sleep(0.3)
                await app.click("accountRemove0")
                await app.wait("removeAccountDialog", property="opened", value=True, timeout=3000)
                await app.click("removeAccountConfirm")
                # Widget processes notice account changes within a few seconds.
                await widget.wait("homeAssistantAccountNote", property="visible", value=True, timeout=10000)
        finally:
            if (await app.get(MANAGER, props="activeWidgetsCounter"))["activeWidgetsCounter"] > 0:
                await app.invoke(MANAGER, "removeAllRunningWidgets", False)
            await app.wait(MANAGER, property="activeWidgetsCounter", value=0, timeout=20000)


async def _add_printer(app: ChuckClient, address: str, access_code: str) -> None:
    await app.click("accountsAddBambuLab")
    await app.wait("bambuLabAccountDialog", property="opened", value=True, timeout=3000)
    await app.click("bambuLabHost")
    await app.keys("bambuLabHost", text=address)
    await app.click("bambuLabSerial")
    await app.keys("bambuLabSerial", text=BAMBU_SERIAL)
    await app.click("bambuLabAccessCode")
    await app.keys("bambuLabAccessCode", text=access_code)
    await app.click("bambuLabConnect")


@pytest.mark.asyncio
async def test_add_bambu_lab_printer(harness_port: int, tmp_path: Path) -> None:
    async with FakeBambuPrinter() as printer, ChuckClient(port=harness_port) as app:
        await _open_accounts(app)
        await app.wait("accountsEmpty", property="visible", value=True, timeout=3000)

        await _add_printer(app, printer.address, "87654321")
        await app.wait("bambuLabError", property="visible", value=True, timeout=10000)
        text = (await app.get("bambuLabError", props="text"))["text"]
        assert "did not accept" in text, text
        await app.screenshot(save_to=tmp_path / "bambulab_dialog_error.png")
        print(f"screenshot: {tmp_path / 'bambulab_dialog_error.png'}")

        await app.keys("bambuLabAccessCode", shortcut="Ctrl+A")
        await app.keys("bambuLabAccessCode", text=BAMBU_ACCESS_CODE)
        await app.click("bambuLabConnect")
        await app.wait("bambuLabAccountDialog", property="visible", value=False, timeout=10000)
        await app.wait("account0", property="visible", value=True, timeout=5000)
        await asyncio.sleep(0.3)
        await app.screenshot(save_to=tmp_path / "bambulab_accounts_list.png")
        print(f"screenshot: {tmp_path / 'bambulab_accounts_list.png'}")

        await app.click("accountRemove0")
        await app.wait("removeAccountDialog", property="opened", value=True, timeout=3000)
        await app.click("removeAccountConfirm")
        await app.wait("accountsEmpty", property="visible", value=True, timeout=5000)


@pytest.mark.asyncio
async def test_bambu_lab_widget_shows_the_print(harness_port: int, tmp_path: Path) -> None:
    async with FakeBambuPrinter() as printer, ChuckClient(port=harness_port) as app:
        await _open_accounts(app)
        await _add_printer(app, printer.address, BAMBU_ACCESS_CODE)
        await app.wait("bambuLabAccountDialog", property="visible", value=False, timeout=10000)

        await app.click("Installed")
        await app.wait("gridView", property="visible", value=True, timeout=10000)
        index = await find_index_by_example(app, EXAMPLE_WIDGET_BAMBULAB)
        if index is None:
            pytest.skip("example widget not present (is example content shipped/enabled?)")
        item = f"installedItem{index}"
        try:
            for _ in range(25):
                await app.hover(item)
                try:
                    await app.click("btnStartWidget", root=item)
                    break
                except Exception:
                    await asyncio.sleep(0.2)
            await app.wait(MANAGER, property="activeWidgetsCounter", value=1, timeout=20000)
            port = await widget_tester_port(app, BAMBU_FOLDER)
            async with child_client(port) as widget:
                await widget.wait("widgetRoot", property="opacity", value=1, timeout=20000)
                await widget.wait("bambuLab", property="connected", value=True, timeout=15000)
                await widget.wait("bambuLabState", property="text", value="Printing", timeout=10000)
                job = (await widget.get("bambuLabJob", props="text"))["text"]
                assert job == "3DBenchy", job
                progress = (await widget.get("bambuLabProgress", props="text"))["text"]
                assert progress == "42%", progress
                await app.wait(MANAGER, property="widgetsEditMode", value=True, timeout=5000)
                await app.click("miWidgetsEditMode")
                await app.wait(MANAGER, property="widgetsEditMode", value=False, timeout=5000)
                assert (await widget.get("bambuLabToolhead", props="visible"))["visible"]

                async def layout() -> tuple:
                    speed = await widget.get("bambuLabSpeed", props="x,y")
                    progress = await widget.get("bambuLabProgress", props="x,y")
                    boat = await widget.get("bambuLabPrint", props="width,height")
                    return speed["x"], speed["y"], progress["x"], progress["y"], boat["width"], boat["height"]

                before = await layout()
                # The boat grows with the printed layers, not the percentage.
                # Changing readings and stage text must not move anything.
                for layer, percent in ((61, 42), (180, 76)):
                    if layer != printer.report["layer_num"]:
                        await printer.update(layer_num=layer, mc_percent=percent, mc_remaining_time=4, stg_cur=4,
                                             nozzle_temper=99.4, bed_temper=9.0, cooling_fan_speed="0")
                        await widget.wait("bambuLabProgress", property="text", value=f"{percent}%", timeout=5000)
                    await asyncio.sleep(0.8)
                    assert await layout() == before
                    fraction = (await widget.get("bambuLabPrint", props="fraction"))["fraction"]
                    assert abs(fraction - layer / 240) < 0.01, fraction
                    await widget.screenshot(save_to=tmp_path / f"bambulab_widget_{percent}.png")
                    print(f"screenshot: {tmp_path / f'bambulab_widget_{percent}.png'}")

                await printer.update(stg_cur=0, nozzle_temper=219.6, bed_temper=54.9, cooling_fan_speed="15")
                await widget.wait("bambuLabStage", property="visible", value=False, timeout=5000)
                await asyncio.sleep(0.3)
                assert await layout() == before
                # The frame the widget's preview.png is taken from.
                await widget.screenshot(save_to=tmp_path / "bambulab_widget_preview.png")
                print(f"screenshot: {tmp_path / 'bambulab_widget_preview.png'}")

                await printer.update(gcode_state="FINISH", layer_num=240, mc_percent=100, mc_remaining_time=0)
                await widget.wait("bambuLabState", property="text", value="Finished", timeout=5000)
                await asyncio.sleep(0.8)
                assert (await widget.get("bambuLabPrint", props="fraction"))["fraction"] == 1
                assert not (await widget.get("bambuLabToolhead", props="visible"))["visible"]
                await widget.screenshot(save_to=tmp_path / "bambulab_widget_finished.png")
                print(f"screenshot: {tmp_path / 'bambulab_widget_finished.png'}")
        finally:
            if (await app.get(MANAGER, props="activeWidgetsCounter"))["activeWidgetsCounter"] > 0:
                await app.invoke(MANAGER, "removeAllRunningWidgets", False)
            await app.wait(MANAGER, property="activeWidgetsCounter", value=0, timeout=20000)
