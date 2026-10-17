# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
"""Settings ▸ Accounts and the widgets that use them.

A small fake Home Assistant server stands in for a real one. The app runs
with --isolated-appdata, which gives it and its widget processes their own
account list and password store entries, so the user's accounts are never
touched.
"""
from __future__ import annotations

import asyncio
import json
from pathlib import Path

import pytest
from chuck import ChuckClient
from helpers import (
    EXAMPLE_WIDGET_HOME_ASSISTANT,
    MANAGER,
    child_client,
    find_index_by_example,
    widget_tester_port,
)
from websockets.asyncio.server import serve

VALID_TOKEN = "valid-token"
HA_FOLDER = "widget_home_assistant"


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
