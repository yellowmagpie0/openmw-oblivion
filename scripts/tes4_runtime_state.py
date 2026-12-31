#!/usr/bin/env python3
"""Read, write, mutate, and compare OpenMW's native TES4 save state.

This module intentionally understands only the versioned ``T4ST`` envelope.
All unrelated OpenMW save records are copied byte-for-byte when a state is
rewritten, making it suitable for process-restart acceptance tests and failure
fixtures without depending on proprietary game data.
"""

from __future__ import annotations

import copy
import json
import math
import struct

from pathlib import Path
from typing import Any

try:
    from . import tes4_crime_contracts as crime_io
except ImportError:
    import tes4_crime_contracts as crime_io


MAGIC = b"OMW4STATE"
CURRENT_VERSION = 139
SUPPORTED_VERSIONS = set(range(1, CURRENT_VERSION + 1))
MAX_COLLECTION = 1_000_000
MAX_STRING = 16 * 1024 * 1024
MAX_PAYLOAD = 256 * 1024 * 1024
CHUNK_SIZE = 60 * 1024
DEFAULT_MIGRATION_RACE = "content:oblivion.esm:000907"
DEFAULT_MIGRATION_CLASS = "content:oblivion.esm:0230e6"


class RuntimeStateError(RuntimeError):
    pass


def _trap_contact_order(contact: dict[str, Any]) -> tuple:
    return (*contact["reference"].split(":"), contact["body_record"], *contact["actor"].split(":"))


def _global_identity(value: Any) -> tuple[str, str, int]:
    """Parse non-null global keys like ESM::FormKey::deserialize on this host.

    Old envelopes may use unpadded hex or mixed-case content names. Preserve
    their wire text, but compare the identities after native normalization.
    This deliberately differs from the canonical-only native actor ledger.
    """
    parts = value.split(":") if isinstance(value, str) else []
    if len(parts) != 3:
        raise RuntimeStateError("Invalid TES4 runtime-state global FormKey")
    kind, namespace, number = parts
    if (kind not in ("content", "dynamic") or not number
            or any(char not in "0123456789abcdefABCDEF" for char in number)):
        raise RuntimeStateError("Invalid TES4 runtime-state global FormKey")
    serial = int(number, 16)
    if not 0 < serial <= (0xffffff if kind == "content" else 0xffffffffffffffff):
        raise RuntimeStateError("Null or overflowing TES4 runtime-state global FormKey")
    if kind == "content":
        namespace = namespace.rsplit("/", 1)[-1]
        namespace = "".join(chr(ord(char) + 32) if "A" <= char <= "Z" else char for char in namespace)
    if not namespace:
        raise RuntimeStateError("Empty TES4 runtime-state global FormKey namespace")
    return kind, namespace, serial


class _Reader:
    def __init__(self, data: bytes):
        if len(data) > MAX_PAYLOAD:
            raise RuntimeStateError("TES4 runtime-state payload exceeds the size limit")
        self.data = data
        self.offset = 0

    def take(self, size: int) -> bytes:
        if size < 0 or self.offset + size > len(self.data):
            raise RuntimeStateError("Truncated TES4 runtime-state payload")
        result = self.data[self.offset : self.offset + size]
        self.offset += size
        return result

    def unpack(self, fmt: str) -> Any:
        size = struct.calcsize(fmt)
        return struct.unpack(fmt, self.take(size))[0]

    def count(self) -> int:
        value = self.unpack("<I")
        if value > MAX_COLLECTION:
            raise RuntimeStateError("TES4 runtime-state collection exceeds the size limit")
        return value

    def string(self) -> str:
        size = self.unpack("<I")
        if size > MAX_STRING:
            raise RuntimeStateError("TES4 runtime-state string exceeds the size limit")
        try:
            return self.take(size).decode("utf-8")
        except UnicodeDecodeError as error:
            raise RuntimeStateError("TES4 runtime-state string is not UTF-8") from error


class _Writer:
    def __init__(self):
        self.parts: list[bytes] = []

    def add(self, data: bytes) -> None:
        self.parts.append(data)

    def pack(self, fmt: str, value: Any) -> None:
        self.add(struct.pack(fmt, value))

    def string(self, value: str) -> None:
        data = value.encode("utf-8")
        if len(data) > MAX_STRING:
            raise RuntimeStateError("TES4 runtime-state string exceeds the size limit")
        self.pack("<I", len(data))
        self.add(data)

    def finish(self) -> bytes:
        result = b"".join(self.parts)
        if len(result) > MAX_PAYLOAD:
            raise RuntimeStateError("TES4 runtime-state payload exceeds the size limit")
        return result


def _position(reader: _Reader) -> list[float]:
    value = [reader.unpack("<f") for _ in range(6)]
    if not all(math.isfinite(item) for item in value):
        raise RuntimeStateError("TES4 runtime-state position is not finite")
    return value


def _write_position(writer: _Writer, value: list[float]) -> None:
    if len(value) != 6 or not all(math.isfinite(item) for item in value):
        raise RuntimeStateError("Invalid TES4 runtime-state position")
    for item in value:
        writer.pack("<f", item)


def _calendar(reader: _Reader) -> list[int | float]:
    value: list[int | float] = [reader.unpack("<i"), reader.unpack("<i"), reader.unpack("<i"), reader.unpack("<d")]
    if not _valid_calendar(value):
        raise RuntimeStateError("Invalid TES4 runtime-state schedule calendar")
    return value


def _write_calendar(writer: _Writer, value: list[int | float]) -> None:
    if (len(value) != 4 or not _valid_calendar(value)
            or not 0 <= int(value[1]) < 12 or not 1 <= int(value[2]) <= 31
            or not math.isfinite(float(value[3])) or not 0.0 <= float(value[3]) < 24.0):
        raise RuntimeStateError("Invalid TES4 runtime-state schedule calendar")
    writer.pack("<i", int(value[0]))
    writer.pack("<i", int(value[1]))
    writer.pack("<i", int(value[2]))
    writer.pack("<d", float(value[3]))


def _is_leap_year(year: int) -> bool:
    return year % 4 == 0 and (year % 100 != 0 or year % 400 == 0)


def _days_in_month(year: int, month: int) -> int:
    days = (31, 29 if _is_leap_year(year) else 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31)
    return days[month] if 0 <= month < len(days) else 0


def _valid_calendar(value: Any) -> bool:
    if not isinstance(value, list) or len(value) != 4:
        return False
    try:
        year, month, day = int(value[0]), int(value[1]), int(value[2])
        hour = float(value[3])
    except (TypeError, ValueError, OverflowError):
        return False
    if not 0 <= month < 12 or not 1 <= day <= _days_in_month(year, month):
        return False
    return math.isfinite(hour) and 0.0 <= hour < 24.0


def _value(reader: _Reader) -> bool | int | float | str:
    kind = reader.unpack("<B")
    if kind == 1:
        value = reader.unpack("<B")
        if value > 1:
            raise RuntimeStateError(
                f"Invalid TES4 runtime-state boolean {value} at payload offset {reader.offset - 1}"
            )
        return bool(value)
    if kind == 2:
        return reader.unpack("<q")
    if kind == 3:
        value = reader.unpack("<d")
        if not math.isfinite(value):
            raise RuntimeStateError("TES4 runtime-state value is not finite")
        return value
    if kind == 4:
        return reader.string()
    raise RuntimeStateError(f"Unknown TES4 runtime-state value type {kind}")


def _write_value(writer: _Writer, value: bool | int | float | str) -> None:
    if isinstance(value, bool):
        writer.pack("<B", 1)
        writer.pack("<B", int(value))
    elif isinstance(value, int):
        writer.pack("<B", 2)
        writer.pack("<q", value)
    elif isinstance(value, float):
        if not math.isfinite(value):
            raise RuntimeStateError("TES4 runtime-state value is not finite")
        writer.pack("<B", 3)
        writer.pack("<d", value)
    elif isinstance(value, str):
        writer.pack("<B", 4)
        writer.string(value)
    else:
        raise RuntimeStateError(f"Unsupported TES4 runtime-state value {value!r}")


def _script_value(reader: _Reader) -> dict[str, Any] | None:
    kind = reader.unpack("<B")
    if kind == 0:
        return None
    if kind == 1:
        return {"type": "number", "value": reader.unpack("<q")}
    if kind == 2:
        value = reader.unpack("<d")
        if not math.isfinite(value):
            raise RuntimeStateError("TES4 runtime-state script value is not finite")
        return {"type": "number", "value": value}
    if kind == 3:
        return {"type": "string", "value": reader.string()}
    if kind == 4:
        return {"type": "reference", "value": reader.string()}
    raise RuntimeStateError(f"Unknown TES4 runtime-state script value type {kind}")


def _write_script_value(writer: _Writer, value: dict[str, Any] | None) -> None:
    if value is None:
        writer.pack("<B", 0)
        return
    kind, item = value.get("type"), value.get("value")
    if kind == "number" and isinstance(item, int):
        writer.pack("<B", 1)
        writer.pack("<q", item)
    elif kind == "number" and isinstance(item, float):
        if not math.isfinite(item):
            raise RuntimeStateError("TES4 runtime-state script value is not finite")
        writer.pack("<B", 2)
        writer.pack("<d", item)
    elif kind == "string":
        writer.pack("<B", 3)
        writer.string(str(item))
    elif kind == "reference":
        writer.pack("<B", 4)
        writer.string(str(item))
    else:
        raise RuntimeStateError(f"Unsupported TES4 runtime-state script value {value!r}")


def _read_ownership_extras(reader: _Reader, value: dict[str, Any]) -> None:
    present = reader.unpack("<B")
    if present > 1:
        raise RuntimeStateError("Invalid TES4 ownership rank presence flag")
    value["ownership_rank"] = reader.unpack("<i") if present else None
    value["ownership_global"] = reader.string()


def _write_ownership_extras(writer: _Writer, value: dict[str, Any]) -> None:
    rank = value.get("ownership_rank")
    writer.pack("<B", int(rank is not None))
    if rank is not None:
        writer.pack("<i", rank)
    writer.string(value.get("ownership_global", "null"))


def _validate_ownership_extras(value: dict[str, Any], version: int) -> None:
    rank = value.get("ownership_rank")
    global_ = value.get("ownership_global", "null")
    if version < 41 and (rank is not None or global_ != "null"):
        raise RuntimeStateError("Native ownership extras require runtime-state version41")
    if rank is not None and (type(rank) is not int or not -2147483648 <= rank <= 2147483647):
        raise RuntimeStateError("Invalid TES4 native ownership rank")
    if global_ != "null" and _global_identity(global_)[0] != "content":
        raise RuntimeStateError("Native ownership global requires a content FormKey")


def _validate_drop_relations(value: dict[str, Any], version: int) -> None:
    dropper, items = value.get("dropper"), value.get("dropped_items")
    if version < 47 and (dropper is not None or items is not None):
        raise RuntimeStateError("Native drop relations require runtime-state version47")

    def key(identity: Any) -> None:
        kind, namespace, serial = _global_identity(identity)
        width = 6 if kind == "content" else 16
        if identity != f"{kind}:{namespace}:{serial:0{width}x}":
            raise RuntimeStateError("Invalid native drop relation identity")

    if dropper is not None:
        key(dropper)
    if items is not None:
        if not isinstance(items, list) or len(items) > MAX_COLLECTION:
            raise RuntimeStateError("Invalid native dropped item list")
        seen = set()
        for item in items:
            key(item)
            if item in seen:
                raise RuntimeStateError("Duplicate native dropped item identity")
            seen.add(item)


def _read_drop_relations(reader: _Reader, value: dict[str, Any]) -> None:
    present = reader.unpack("<B")
    if present > 1:
        raise RuntimeStateError("Invalid native dropper presence flag")
    value["dropper"] = reader.string() if present else None
    present = reader.unpack("<B")
    if present > 1:
        raise RuntimeStateError("Invalid native dropped-list presence flag")
    value["dropped_items"] = [reader.string() for _ in range(reader.count())] if present else None


def _write_drop_relations(writer: _Writer, value: dict[str, Any]) -> None:
    dropper, items = value.get("dropper"), value.get("dropped_items")
    writer.pack("<B", int(dropper is not None))
    if dropper is not None:
        writer.string(dropper)
    writer.pack("<B", int(items is not None))
    if items is not None:
        writer.pack("<I", len(items))
        for item in items:
            writer.string(item)


def _inventory(reader: _Reader, version: int) -> list[dict[str, Any]]:
    result = []
    for _ in range(reader.count()):
        item: dict[str, Any] = {"base": reader.string(), "count": reader.unpack("<i")}
        if version >= 109 and item["count"] < 0:
            item["negative_count"] = True
            item["count"] = -item["count"]
        if version >= 4:
            item.update({
                "condition": reader.unpack("<f" if version >= 24 else "<i"),
                "charge": reader.unpack("<f"),
                "equipped_slots": reader.unpack("<I"),
                "hotkey": reader.unpack("<b"),
                "owner": reader.string(),
                "remaining_usage_time": reader.unpack("<f"),
            })
            if version >= 41:
                _read_ownership_extras(reader, item)
            if version >= 48:
                present = reader.unpack("<B")
                if present > 1:
                    raise RuntimeStateError("Invalid inventory scale presence flag")
                item["extra_scale"] = reader.unpack("<f") if present else None
            if version >= 83:
                present = reader.unpack("<B")
                if present > 1: raise RuntimeStateError("Invalid bound item source presence")
                item["bound_source"] = {"spell": reader.string(), "effect_index": reader.unpack("<I")} if present else None
            if version >= 97:
                present = reader.unpack("<B")
                if present > 1: raise RuntimeStateError("Invalid inventory script identity presence")
                item["script_owner"] = reader.string() if present else None
            if version >= 104:
                poison = reader.string()
                item["weapon_poison"] = None if poison == "null" else poison
            if version >= 135:
                level = reader.unpack("<B")
                if level:
                    item["soul_level"] = level
        result.append(item)
    return result


def _write_inventory(writer: _Writer, value: list[dict[str, Any]], version: int) -> None:
    writer.pack("<I", len(value))
    for item in value:
        writer.string(str(item["base"]))
        count = int(item["count"])
        writer.pack("<i", -count if item.get("negative_count") else count)
        if version >= 4:
            writer.pack("<f" if version >= 24 else "<i",
                        float(item.get("condition", -1)) if version >= 24
                        else int(item.get("condition", -1)))
            writer.pack("<f", float(item.get("charge", -1.0)))
            writer.pack("<I", int(item.get("equipped_slots", 0)))
            writer.pack("<b", int(item.get("hotkey", -1)))
            writer.string(str(item.get("owner", "null")))
            writer.pack("<f", float(item.get("remaining_usage_time", -1.0)))
            if version >= 41:
                _write_ownership_extras(writer, item)
            if version >= 48:
                scale = item.get("extra_scale")
                writer.pack("<B", int(scale is not None))
                if scale is not None:
                    writer.pack("<f", scale)
            if version >= 83:
                source = item.get("bound_source")
                writer.pack("<B", int(source is not None))
                if source is not None:
                    writer.string(source["spell"]); writer.pack("<I", source["effect_index"])
            if version >= 97:
                owner = item.get("script_owner")
                writer.pack("<B", int(owner is not None))
                if owner is not None: writer.string(owner)
            if version >= 104:
                writer.string(item.get("weapon_poison") or "null")
            if version >= 135:
                writer.pack("<B", item.get("soul_level", 0))


def _finite_float(reader: _Reader, label: str) -> float:
    value = reader.unpack("<f")
    if not math.isfinite(value) or value < 0.0:
        raise RuntimeStateError(f"Invalid TES4 runtime-state {label}")
    return value


def _read_actor_ai(reader: _Reader, version: int) -> dict[str, Any]:
    actor = {
        "actor": reader.string(),
        "base": reader.string(),
        "package": reader.string(),
        "script_package": reader.string(),
        "target": reader.string(),
        "target_base": reader.string(),
        "cell": reader.string(),
        "pathgrid": reader.string(),
        "door": reader.string(),
        "destination_cell": reader.string(),
        "last_valid_cell": reader.string(),
        "action_item": reader.string(),
        "last_transition_door": reader.string(),
        "companion_group": reader.string(),
        "companion_side_with": reader.string(),
        "mount": reader.string(),
        "rider": reader.string(),
        "schedule_window": None,
        "condition_result": 0,
    }
    has_schedule_window = reader.unpack("<B")
    if has_schedule_window > 1:
        raise RuntimeStateError("Invalid TES4 runtime-state actor schedule-window flag")
    if has_schedule_window:
        actor["schedule_window"] = {
            "start": _calendar(reader),
            "end": _calendar(reader),
            "duration_hours": reader.unpack("<d"),
        }
        if (not math.isfinite(float(actor["schedule_window"]["duration_hours"]))
                or float(actor["schedule_window"]["duration_hours"]) < 0.0):
            raise RuntimeStateError("Invalid TES4 runtime-state actor schedule window")
    actor["condition_result"] = reader.unpack("<B")
    if int(actor["condition_result"]) > 3:
        raise RuntimeStateError("Invalid TES4 runtime-state actor condition result")
    actor["destination_position"] = _position(reader)
    actor["last_valid_position"] = _position(reader)
    actor.update({
        "source": reader.unpack("<B"),
        "package_type": reader.unpack("<B"),
        "procedure": reader.unpack("<H"),
        "phase": reader.unpack("<B"),
        "tier": reader.unpack("<B"),
        "boundary": reader.unpack("<B"),
        "list_index": reader.unpack("<I"),
        "path_node": reader.unpack("<I"),
        "repath_attempts": reader.unpack("<I"),
        "formation_index": reader.unpack("<i"),
        "selection_generation": reader.unpack("<Q"),
        "route_generation": reader.unpack("<Q"),
        "transition_generation": reader.unpack("<Q"),
        "action_timer": _finite_float(reader, "actor action timer"),
        "duration_remaining": _finite_float(reader, "actor duration"),
        "no_progress_seconds": _finite_float(reader, "actor no-progress timer"),
        "door_cooldown": _finite_float(reader, "actor door cooldown"),
        "low_process_timer": _finite_float(reader, "actor low-process timer"),
        "next_low_process_tick": _finite_float(reader, "actor next low-process tick"),
    })
    restrained, reserved, has_destination = reader.unpack("<B"), reader.unpack("<B"), reader.unpack("<B")
    if restrained > 1 or reserved > 1 or has_destination > 1:
        raise RuntimeStateError("Invalid TES4 runtime-state actor AI flags")
    actor["restrained"] = bool(restrained)
    actor["action_reserved"] = bool(reserved)
    actor["has_destination"] = bool(has_destination)
    if version >= 7:
        door_animation_started = reader.unpack("<B")
        if door_animation_started > 1:
            raise RuntimeStateError("Invalid TES4 actor AI door-animation flag")
        actor["door_animation_started"] = bool(door_animation_started)
    actor["interruption_reason"] = reader.string()
    return actor


def _validate_ai(state: dict[str, Any]) -> None:
    actors = state.get("actor_ai", [])
    seen: set[str] = set()
    actor_ai_by_key: dict[str, dict[str, Any]] = {}
    procedure_for_type = {index: index + 1 for index in range(13)}
    for actor in actors:
        required = ("actor", "base", "cell")
        if any(str(actor.get(key, "null")) == "null" for key in required):
            raise RuntimeStateError("Invalid TES4 runtime-state actor AI identity")
        actor_key = str(actor["actor"])
        if actor_key in seen:
            raise RuntimeStateError(f"Duplicate TES4 runtime-state actor AI identity {actor_key}")
        seen.add(actor_key)
        actor_ai_by_key[actor_key] = actor
        if (str(actor.get("companion_side_with", "null")) == actor_key):
            raise RuntimeStateError("TES4 actor companion side-with points to itself")
        source = int(actor.get("source", 0))
        package_type = int(actor.get("package_type", 255))
        procedure = int(actor.get("procedure", 0))
        if source == 0:
            if (str(actor.get("package", "null")) != "null"
                    or package_type != 255 or procedure != 0):
                raise RuntimeStateError("TES4 idle actor AI state contains a package")
        elif source in (1, 2):
            if str(actor.get("package", "null")) == "null" or package_type not in procedure_for_type:
                raise RuntimeStateError("TES4 active actor AI state has an invalid package identity")
            if procedure != procedure_for_type[package_type]:
                raise RuntimeStateError("TES4 active actor AI state has an invalid package procedure")
        if source == 2 and str(actor.get("script_package", "null")) == "null":
            raise RuntimeStateError("TES4 script-owned actor AI state has no script package")
        if source not in (0, 1, 2):
            raise RuntimeStateError("Invalid TES4 runtime-state actor AI source")
        if str(actor.get("pathgrid", "null")) == "null" and int(actor.get("path_node", 0)) != 0:
            raise RuntimeStateError("TES4 actor AI state has a node without a pathgrid")
        if (int(actor.get("repath_attempts", 0)) > 8
                or int(actor.get("formation_index", -1)) < -1
                or len(str(actor.get("interruption_reason", ""))) > 1024):
            raise RuntimeStateError("Invalid TES4 actor AI counters")
        if not 0 <= int(actor.get("condition_result", 0)) <= 3:
            raise RuntimeStateError("Invalid TES4 runtime-state actor condition result")
        schedule_window = actor.get("schedule_window")
        if schedule_window is not None:
            if not isinstance(schedule_window, dict):
                raise RuntimeStateError("Invalid TES4 runtime-state actor schedule window")
            for key in ("start", "end"):
                calendar = schedule_window.get(key)
                if not _valid_calendar(calendar):
                    raise RuntimeStateError("Invalid TES4 runtime-state actor schedule window")
            duration = float(schedule_window.get("duration_hours", 0.0))
            if not math.isfinite(duration) or duration < 0.0:
                raise RuntimeStateError("Invalid TES4 runtime-state actor schedule window")
        for key in (
            "action_timer", "duration_remaining", "no_progress_seconds", "door_cooldown", "low_process_timer",
            "next_low_process_tick",
        ):
            value = float(actor.get(key, 0.0))
            if not math.isfinite(value) or value < 0.0:
                raise RuntimeStateError("Invalid TES4 actor AI timer")
        if bool(actor.get("has_destination", False)) and str(actor.get("destination_cell", "null")) == "null":
            raise RuntimeStateError("TES4 actor AI destination has no destination cell")
        if bool(actor.get("door_animation_started", False)) and (
            int(state["schema_version"]) < 7
            or int(actor.get("phase", 0)) != 3
            or str(actor.get("door", "null")) == "null"
        ):
            raise RuntimeStateError("Invalid TES4 actor AI door-animation state")
        if not 0 <= int(actor.get("source", 0)) <= 2 or not 0 <= int(actor.get("package_type", 255)) <= 255:
            raise RuntimeStateError("Invalid TES4 actor AI enum")
        if not 0 <= int(actor.get("procedure", 0)) <= 13 or not 0 <= int(actor.get("phase", 0)) <= 12:
            raise RuntimeStateError("Invalid TES4 actor AI phase enum")
        if not 0 <= int(actor.get("tier", 0)) <= 1 or not 0 <= int(actor.get("boundary", 0)) <= 3:
            raise RuntimeStateError("Invalid TES4 actor AI process enum")

    points = state.get("path_points", [])
    point_keys: set[tuple[str, int]] = set()
    for point in points:
        key = (str(point.get("pathgrid", "null")), int(point.get("node", 0)))
        if key[0] == "null" or key in point_keys:
            raise RuntimeStateError("Invalid or duplicate TES4 path-point overlay")
        point_keys.add(key)

    companions = state.get("companions", [])
    companion_pairs: set[tuple[str, str]] = set()
    edges: dict[str, list[str]] = {}
    for relation in companions:
        leader, member = str(relation.get("leader", "null")), str(relation.get("member", "null"))
        group = str(relation.get("group", leader))
        side_with = str(relation.get("side_with", "null"))
        if (leader == "null" or member == "null" or group == "null" or leader == member
                or (leader, member) in companion_pairs
                or (side_with != "null" and side_with == leader)
                or int(relation.get("formation_index", -1)) < -1):
            raise RuntimeStateError("Invalid or duplicate TES4 companion relation")
        companion_pairs.add((leader, member))
        edges.setdefault(leader, []).append(member)
        member_state = actor_ai_by_key.get(member)
        if member_state is not None:
            if ((str(member_state.get("target", "null")) != "null"
                 and str(member_state.get("target")) != leader)
                    or (str(member_state.get("companion_group", "null")) != "null"
                        and str(member_state.get("companion_group")) != group)
                    or str(member_state.get("companion_side_with", "null")) != side_with):
                raise RuntimeStateError("TES4 companion relation is not reciprocal in actor AI state")
    visiting: set[str] = set()
    visited: set[str] = set()

    def visit(key: str) -> None:
        if key in visiting:
            raise RuntimeStateError("TES4 companion relations contain a cycle")
        if key in visited:
            return
        visiting.add(key)
        for member in edges.get(key, []):
            visit(member)
        visiting.remove(key)
        visited.add(key)

    for leader in sorted(edges):
        visit(leader)

    # A previous rider's XHRS history does not occupy the saddle.
    occupied_horses: set[str] = set()
    riders: set[str] = set()
    for relation in state.get("mounts", []):
        horse, rider = str(relation.get("horse", "null")), str(relation.get("rider", "null"))
        mounted = bool(relation.get("mounted", False))
        if (horse == "null" or rider == "null" or horse == rider
                or (mounted and horse in occupied_horses) or rider in riders):
            raise RuntimeStateError("Invalid or duplicate TES4 mount relation")
        riders.add(rider)
        horse_state = actor_ai_by_key.get(horse)
        rider_state = actor_ai_by_key.get(rider)
        if mounted:
            occupied_horses.add(horse)
            if ((horse_state is not None and str(horse_state.get("rider", "null")) != rider)
                    or (rider_state is not None and str(rider_state.get("mount", "null")) != horse)):
                raise RuntimeStateError("TES4 mounted relation is not reciprocal in actor AI state")
        elif ((horse_state is not None and str(horse_state.get("rider", "null")) == rider)
              or (rider_state is not None and str(rider_state.get("mount", "null")) == horse)):
            raise RuntimeStateError("TES4 inactive mount relation has active actor AI state")

    for key, actor in actor_ai_by_key.items():
        mount = str(actor.get("mount", "null"))
        rider = str(actor.get("rider", "null"))
        horse_state = actor_ai_by_key.get(mount)
        rider_state = actor_ai_by_key.get(rider)
        if horse_state is not None and str(horse_state.get("rider", "null")) != key:
            raise RuntimeStateError("TES4 actor mount state is not reciprocal")
        if rider_state is not None and str(rider_state.get("mount", "null")) != key:
            raise RuntimeStateError("TES4 actor rider state is not reciprocal")

    detection_pairs: set[tuple[str, str]] = set()
    for vector in state.get("detection_vectors", []):
        observer = str(vector.get("observer", "null"))
        target = str(vector.get("target", "null"))
        score = float(vector.get("score", 0.0))
        line_of_sight = bool(vector.get("line_of_sight", False))
        if (observer == "null" or target == "null" or observer == target
                or (observer, target) in detection_pairs
                or not math.isfinite(score) or not 0.0 <= score <= 100.0
                or (bool(vector.get("detected", False)) and not line_of_sight)):
            raise RuntimeStateError("Invalid or duplicate TES4 detection vector")
        detection_pairs.add((observer, target))


def _validate_daily_packages(state: dict[str, Any]) -> None:
    entries = state.get("daily_package_completions", [])
    if not isinstance(entries, list) or len(entries) > MAX_COLLECTION:
        raise RuntimeStateError("Invalid daily package completion list")
    if state.get("schema_version", 1) < 89 and entries:
        raise RuntimeStateError("Daily package completions require runtime schema89")
    actors = {a["actor"] for a in state.get("actor_ai", [])}
    previous = None
    for entry in entries:
        if not isinstance(entry, dict):
            raise RuntimeStateError("Invalid daily package completion entry")
        actor, package, day = entry.get("actor"), entry.get("package"), entry.get("day")
        if (not isinstance(actor, str) or actor not in actors or not _canonical_content_key(package)
                or not _valid_calendar(day) or day[3] != 0):
            raise RuntimeStateError("Invalid daily package completion identity or day")
        pair = (_global_identity(actor), _global_identity(package))
        if previous is not None and pair <= previous:
            raise RuntimeStateError("Noncanonical daily package completion identities")
        previous = pair


def _validate_basic_state(state: dict[str, Any]) -> None:
    """Validate the common envelope and the pre-M14 state shared by C++.

    The Python tool is also used to inspect saves produced by the engine, so
    this deliberately mirrors the C++ RuntimeState::validate checks instead
    of relying on a successful struct.pack as validation.
    """

    abilities = state.get("player_scripted_abilities", [])
    if (not isinstance(abilities, list) or len(abilities) > MAX_COLLECTION
            or (abilities and state["schema_version"] < 114)
            or any(not _canonical_content_key(spell) for spell in abilities)
            or abilities != sorted(set(abilities), key=_global_identity)):
        raise RuntimeStateError("Invalid player scripted abilities")
    quest_books = state.get("quest_book_flags", {})
    if (not isinstance(quest_books, dict) or len(quest_books) > MAX_COLLECTION
            or (quest_books and state["schema_version"] < 110)
            or any(not _canonical_content_key(key) or type(value) is not bool for key, value in quest_books.items())):
        raise RuntimeStateError("Invalid quest book overrides")
    item_values = state.get("item_values", {})
    if (not isinstance(item_values, dict) or len(item_values) > MAX_COLLECTION
            or (item_values and state["schema_version"] < 137)
            or any(not _canonical_content_key(key) or type(value) is not int or not 0 <= value <= 0x7fffffff
                   for key, value in item_values.items())):
        raise RuntimeStateError("Invalid item value overrides")
    hidden_quest_items = state.get("hide_player_quest_items", False)
    if type(hidden_quest_items) is not bool or (hidden_quest_items and state["schema_version"] < 138):
        raise RuntimeStateError("Invalid hidden quest items flag")
    cell_names = state.get("cell_display_names", {})
    if (not isinstance(cell_names, dict) or len(cell_names) > MAX_COLLECTION
            or (cell_names and state["schema_version"] < 139)
            or any(not _canonical_content_key(cell) or not isinstance(name, str)
                   or "\0" in name or len(name.encode("utf-8")) > MAX_STRING for cell, name in cell_names.items())):
        raise RuntimeStateError("Invalid cell display name overrides")
    public_cells = state.get("cell_public_flags", {})
    if (not isinstance(public_cells, dict) or len(public_cells) > MAX_COLLECTION
            or (public_cells and state["schema_version"] < 116)
            or any(not _canonical_content_key(key) or type(flag) is not bool for key, flag in public_cells.items())):
        raise RuntimeStateError("Invalid cell public overrides")
    cell_owners = state.get("cell_owners", {})
    if (not isinstance(cell_owners, dict) or len(cell_owners) > MAX_COLLECTION
            or (cell_owners and state["schema_version"] < 127)
            or any(not _canonical_content_key(cell) or not _canonical_content_key(owner)
                   for cell, owner in cell_owners.items())):
        raise RuntimeStateError("Invalid cell owner overrides")
    pending_resets = state.get("pending_interior_resets", [])
    if (not isinstance(pending_resets, list) or len(pending_resets) > MAX_COLLECTION
            or (pending_resets and state["schema_version"] < 128)
            or any(not _canonical_content_key(cell) for cell in pending_resets)
            or pending_resets != sorted(set(pending_resets), key=_global_identity)):
        raise RuntimeStateError("Invalid pending interior resets")
    spell_overrides = state.get("player_spell_overrides", {})
    if (not isinstance(spell_overrides, dict) or len(spell_overrides) > MAX_COLLECTION
            or (spell_overrides and state["schema_version"] < 118)
            or any(type(known) is not bool or not (_canonical_content_key(key)
                   or (state["schema_version"] >= 134 and known and _generated_magic_source(key)))
                   for key, known in spell_overrides.items())):
        raise RuntimeStateError("Invalid player spell overrides")
    faction_flags = state.get("player_faction_flags", {})
    if (not isinstance(faction_flags, dict) or len(faction_flags) > MAX_COLLECTION
            or (faction_flags and state["schema_version"] < 123)
            or any(not _canonical_content_key(key) or type(flags) is not int or flags & ~0x78
                   for key, flags in faction_flags.items())):
        raise RuntimeStateError("Invalid player faction flags")
    _validate_daily_packages(state)
    entries = state.get("package_waiting", [])
    if not isinstance(entries, list) or len(entries) > MAX_COLLECTION:
        raise RuntimeStateError("Invalid package waiting overrides")
    if entries and state.get("schema_version", 1) < 91:
        raise RuntimeStateError("Package waiting overrides require version91")
    previous = None
    for entry in entries:
        if not isinstance(entry, dict) or not _canonical_content_key(entry.get("package")) or type(entry.get("waiting")) is not bool:
            raise RuntimeStateError("Invalid package waiting override")
        key = _global_identity(entry["package"])
        if previous is not None and key <= previous:
            raise RuntimeStateError("Noncanonical package waiting overrides")
        previous = key
    crime = state.get("native_crime", crime_io.empty_state())
    try:
        crime_io.validate(crime, version=state.get("schema_version", 0))
        actions = state.get("physical_actions", {"next": 1, "pending": []})
        if state.get("schema_version") == 42:
            for incident in crime["incidents"]:
                delta = incident["outcome"]["bounty_delta"]
                if (math.trunc(delta) != delta or (delta == 0 and math.copysign(1, delta) < 0)
                        or not -2**31 <= delta <= 2**31 - 1):
                    raise ValueError("Fractional or unrepresentable crime bounty delta requires schema43")
        if crime["action_retention_floor"] > actions["next"]:
            raise ValueError("Crime retention floor exceeds the issued action domain")
        for incident in crime["incidents"]:
            action = incident["request"]["action"]
            if action >= actions["next"]:
                raise ValueError("Crime incident has an unissued causal action")
            if incident["outcome"]["consequences_committed"] and action in actions["pending"]:
                raise ValueError("Committed crime retains a pending causal action")
        if state.get("schema_version", 0) < 42 and crime != crime_io.empty_state():
            raise ValueError("Native crime contracts require runtime schema42")
    except (ValueError, TypeError, KeyError, OverflowError) as error:
        raise RuntimeStateError(str(error)) from error

    version = state.get("schema_version")
    if version not in SUPPORTED_VERSIONS or state.get("profile") != "oblivion":
        raise RuntimeStateError("Unsupported TES4 runtime-state schema or profile")
    try:
        if int(state.get("next_dynamic_serial", 0)) == 0:
            raise RuntimeStateError("TES4 runtime-state dynamic serial must be non-zero")
    except (TypeError, ValueError, OverflowError) as error:
        raise RuntimeStateError("Invalid TES4 runtime-state dynamic serial") from error

    combat_rng = state.get("combat_rng_state", 1)
    if type(combat_rng) is not int or not 0 <= combat_rng <= 0xFFFFFFFF:
        raise RuntimeStateError("Invalid TES4 combat random state")
    if version < 27 and combat_rng != 1:
        raise RuntimeStateError("Native combat random state requires runtime schema27")

    clock = state.get("clock")
    if not isinstance(clock, dict):
        raise RuntimeStateError("Invalid TES4 runtime-state clock")
    try:
        clock_value = [int(clock["year"]), int(clock["month"]), int(clock["day"]), float(clock["hour"])]
        time_scale = float(clock["time_scale"])
    except (KeyError, TypeError, ValueError, OverflowError) as error:
        raise RuntimeStateError("Invalid TES4 runtime-state clock") from error
    if not _valid_calendar(clock_value) or not math.isfinite(time_scale):
        raise RuntimeStateError("TES4 runtime-state clock is not finite")

    def check_collection(value: Any, label: str) -> list[Any]:
        if not isinstance(value, list) or len(value) > MAX_COLLECTION:
            raise RuntimeStateError(f"TES4 runtime-state {label} exceeds the size limit")
        return value

    pending = check_collection(state.get("pending_package_done", []), "pending package completion list")
    actions = state.get("physical_actions", {"next": 1, "pending": []})
    if not isinstance(actions, dict):
        raise RuntimeStateError("Invalid TES4 physical action ledger")
    next_action = actions.get("next")
    if type(next_action) is not int or not 1 <= next_action <= 0xFFFFFFFFFFFFFFFF:
        raise RuntimeStateError("Invalid TES4 next physical action identity")
    action_ids = check_collection(actions.get("pending"), "pending physical action list")
    seen_actions: set[int] = set()
    for action in action_ids:
        if type(action) is not int or not 0 < action < next_action or action in seen_actions:
            raise RuntimeStateError("Invalid or duplicate TES4 pending physical action identity")
        seen_actions.add(action)
    if version < 8 and (next_action != 1 or action_ids):
        raise RuntimeStateError("TES4 runtime-state versions before 8 cannot contain physical actions")
    if version < 6 and pending:
        raise RuntimeStateError("TES4 runtime-state versions before 6 cannot contain pending package events")
    for event in pending:
        if not isinstance(event, dict) or any(
            not isinstance(event.get(key), str) or event[key] in ("", "null") for key in ("actor", "package")
        ):
            raise RuntimeStateError("Invalid TES4 pending package completion identity")
        kind = event.get("kind", 0)
        if type(kind) is not int or kind not in (0, 1, 2) or (version < 112 and kind):
            raise RuntimeStateError("Invalid TES4 package event kind")

    content = check_collection(state.get("content", []), "content list")
    plugins: set[str] = set()
    for item in content:
        if not isinstance(item, dict):
            raise RuntimeStateError("Invalid TES4 runtime-state content identity")
        plugin = str(item.get("plugin", "")).casefold()
        fingerprint = str(item.get("fingerprint", ""))
        if not plugin or plugin in plugins:
            raise RuntimeStateError(f"Duplicate TES4 runtime-state content identity: {plugin}")
        if not fingerprint:
            raise RuntimeStateError("TES4 runtime-state content fingerprint is empty")
        plugins.add(plugin)

    player = state.get("player")
    if not isinstance(player, dict) or str(player.get("reference", "null")) == "null" \
            or str(player.get("cell", "null")) == "null":
        raise RuntimeStateError("TES4 runtime-state player has a null required FormKey")
    try:
        _write_position(_Writer(), player["position"])
    except (KeyError, TypeError, ValueError, OverflowError) as error:
        raise RuntimeStateError("Invalid TES4 runtime-state player position") from error
    actor_values = player.get("actor_values", {})
    if not isinstance(actor_values, dict) or len(actor_values) > MAX_COLLECTION:
        raise RuntimeStateError("TES4 runtime-state player actor-value list exceeds the size limit")
    for name, value in actor_values.items():
        if not str(name) or not math.isfinite(float(value)):
            raise RuntimeStateError("Invalid TES4 runtime-state player actor value")
    inventory = player.get("inventory")
    if not isinstance(inventory, list):
        raise RuntimeStateError("Invalid TES4 runtime-state player inventory")
    _validate_inventory(inventory, version, True)
    if version < 3:
        if any(key in player for key in ("name", "race", "class", "birthsign", "female", "character_generation_flags")):
            raise RuntimeStateError("TES4 runtime-state version 1/2 cannot contain character-generation state")
    else:
        if (not isinstance(player.get("name"), str) or len(player["name"]) > 1024
                or str(player.get("race", "null")) == "null" or str(player.get("class", "null")) == "null"
                or int(player.get("character_generation_flags", 0)) > 0x1f):
            raise RuntimeStateError("Invalid TES4 runtime-state character-generation state")
        if not isinstance(player.get("female", False), bool):
            raise RuntimeStateError("Invalid TES4 runtime-state player sex")

    globals_ = state.get("globals", {})
    if not isinstance(globals_, dict) or len(globals_) > MAX_COLLECTION:
        raise RuntimeStateError("TES4 runtime-state global list exceeds the size limit")
    global_keys: set[tuple[str, str, int]] = set()
    for key, value in globals_.items():
        identity = _global_identity(key)
        if identity in global_keys:
            raise RuntimeStateError("Duplicate TES4 runtime-state global FormKey")
        global_keys.add(identity)
        _write_value(_Writer(), value)

    references = check_collection(state.get("references", []), "reference list")
    reference_keys: set[str] = set()
    for reference in references:
        if not isinstance(reference, dict):
            raise RuntimeStateError("Invalid TES4 runtime-state reference")
        key = str(reference.get("key", "null"))
        if (key == "null" or str(reference.get("base", "null")) == "null"
                or str(reference.get("cell", "null")) == "null" or key in reference_keys):
            raise RuntimeStateError("Invalid or duplicate TES4 runtime-state reference")
        reference_keys.add(key)
        owner = reference.get("owner")
        if owner is not None and str(owner) == "null":
            raise RuntimeStateError("TES4 runtime-state reference has a null owner")

        _validate_ownership_extras(reference, version)
        _validate_drop_relations(reference, version)
        _validate_soul_level(reference, version)
        poison = reference.get("weapon_poison")
        if poison is not None and (not _weapon_poison_key(poison, version)):
            raise RuntimeStateError("Invalid loose weapon coating")
        for name in ("item_condition", "item_charge"):
            extra = reference.get(name)
            if extra is not None:
                if version < 40 or type(extra) not in (int, float):
                    raise RuntimeStateError("Invalid TES4 loose item extra or runtime-state version")
                try:
                    value = struct.unpack("<f", struct.pack("<f", extra))[0]
                except (OverflowError, struct.error) as error:
                    raise RuntimeStateError("Invalid TES4 loose item extra") from error
                if not math.isfinite(value) or value < 0:
                    raise RuntimeStateError("Invalid TES4 loose item extra")
        _write_position(_Writer(), reference["position"])
        reference_inventory = reference.get("inventory")
        if not isinstance(reference_inventory, list):
            raise RuntimeStateError("Invalid TES4 runtime-state reference inventory")
        _validate_inventory(reference_inventory, version, False)
        custom = reference.get("custom_state", {})
        if not isinstance(custom, dict) or len(custom) > MAX_COLLECTION:
            raise RuntimeStateError("TES4 runtime-state reference custom state exceeds the size limit")
        for name, value in custom.items():
            if not str(name):
                raise RuntimeStateError("TES4 runtime-state custom-state key is empty")
            _write_value(_Writer(), value)
            if name in ("obscript.look_target", "obscript.last_activator"):
                parts = value.split(":") if isinstance(value, str) else []
                valid = len(parts) == 3 and parts[0] in ("content", "dynamic") and bool(parts[1])
                if valid:
                    kind, namespace, number = parts
                    valid = len(number) == (6 if kind == "content" else 16) and all(
                        char in "0123456789abcdef" for char in number
                    ) and int(number, 16) != 0
                    if kind == "content":
                        valid = valid and "/" not in namespace and not any("A" <= c <= "Z" for c in namespace)
                if not valid:
                    raise RuntimeStateError(f"Invalid TES4 scripted reference in {name}")

    native_actors = check_collection(state.get("native_actor_values", []), "native actor-value list")
    if version < 9 and native_actors:
        raise RuntimeStateError("TES4 runtime-state versions before 9 cannot contain native actor values")
    native_keys: set[str] = set()
    bases = {reference["key"]: reference["base"] for reference in references}

    def native_float(value: Any) -> float:
        if type(value) not in (int, float):
            raise RuntimeStateError("Invalid TES4 native actor-value number")
        try:
            result = struct.unpack("<f", struct.pack("<f", value))[0]
        except (OverflowError, struct.error) as error:
            raise RuntimeStateError("TES4 native actor-value overflow") from error
        if not math.isfinite(result):
            raise RuntimeStateError("Nonfinite TES4 native actor value")
        return result

    def native_key(identity: Any) -> None:
        parts = identity.split(":") if isinstance(identity, str) else []
        valid = len(parts) == 3 and parts[0] in ("content", "dynamic") and bool(parts[1])
        if valid:
            kind, namespace, number = parts
            valid = len(number) == (6 if kind == "content" else 16) and all(
                char in "0123456789abcdef" for char in number
            ) and int(number, 16) != 0
            if kind == "content":
                valid = valid and "/" not in namespace and not any("A" <= c <= "Z" for c in namespace)
        if not valid:
            raise RuntimeStateError("Invalid TES4 native actor-value identity")

    books = check_collection(player.get("awarded_skill_books", []), "awarded skill books")
    if books and version < 101:
        raise RuntimeStateError("Awarded skill-book history requires schema101")
    for book in books:
        native_key(book)
        if not book.startswith("content:"):
            raise RuntimeStateError("Invalid awarded skill-book base")
    if len(books) != len(set(books)):
        raise RuntimeStateError("Duplicate awarded skill-book base")
    if "appearance" in player:
        face = player["appearance"]
        if (version < 133 or not isinstance(face, dict) or set(face) != {
                "hair", "eyes", "hair_length", "hair_colour", "shape", "asymmetry", "texture"}):
            raise RuntimeStateError("Invalid player appearance or version")
        for key in (face["hair"], face["eyes"]):
            if key != "null":
                native_key(key)
                if not key.startswith("content:"):
                    raise RuntimeStateError("Invalid player hair or eye identity")
        if not 0 <= native_float(face["hair_length"]) <= 1:
            raise RuntimeStateError("Invalid player hair length")
        colour = face["hair_colour"]
        if not isinstance(colour, list) or len(colour) != 3 or any(type(c) is not int or not 0 <= c <= 255 for c in colour):
            raise RuntimeStateError("Invalid player hair colour")
        for name, size in (("shape", 50), ("asymmetry", 30), ("texture", 50)):
            values = face[name]
            if not isinstance(values, list) or len(values) != size or any(abs(native_float(v)) > 32 for v in values):
                raise RuntimeStateError("Invalid player FaceGen coefficients")
    generation = player.get("character_generation")
    if generation is not None:
        if version < 80:
            raise RuntimeStateError("Native chargen history requires runtime schema80")
        if (not isinstance(generation, dict) or set(generation) != {"tracking", "skill_uses", "recommended_class"}
                or type(generation["tracking"]) is not bool):
            raise RuntimeStateError("Invalid native chargen history owner")
        uses = generation["skill_uses"]
        if generation["tracking"] and uses is None:
            raise RuntimeStateError("Native chargen tracking requires skill-use history")
        if uses is not None:
            if not isinstance(uses, list) or len(uses) != 21:
                raise RuntimeStateError("Native chargen history requires21 skills")
            for value in uses:
                native_float(value)
        if generation["recommended_class"] != "null":
            native_key(generation["recommended_class"])

    spoken = check_collection(state.get("spoken_dialogue_infos", []), "spoken dialogue INFO list")
    if version < 64 and spoken:
        raise RuntimeStateError("Spoken dialogue history requires runtime schema64")
    for info in spoken:
        native_key(info)
    if len(set(spoken)) != len(spoken):
        raise RuntimeStateError("Duplicate spoken dialogue INFO identity")

    friendly = state.get("ignore_friendly_hits", {})
    if not isinstance(friendly, dict) or len(friendly) > MAX_COLLECTION:
        raise RuntimeStateError("Invalid friendly-hit reference flag map")
    if version < 65 and friendly:
        raise RuntimeStateError("Reference friendly-hit flags require runtime schema65")
    for key, ignored in friendly.items():
        native_key(key)
        if (type(ignored) is not bool or key == "content:oblivion.esm:000014"
                or (key.startswith("dynamic:") and key != state["player"]["reference"] and key not in reference_keys)):
            raise RuntimeStateError("Invalid or dangling friendly-hit reference flag")

    native_bases = check_collection(state.get("native_actor_bases", []), "native actor-base list")
    if version < 11 and native_bases:
        raise RuntimeStateError("TES4 native actor base overrides require version 11")
    seen_bases: set[str] = set()
    for base_override in native_bases:
        if not isinstance(base_override, dict):
            raise RuntimeStateError("Invalid TES4 native actor base override")
        key, kind = base_override.get("base"), base_override.get("kind")
        native_key(key)
        if key in seen_bases or type(kind) is not int or kind not in (0, 1):
            raise RuntimeStateError("Invalid or duplicate TES4 native actor base override")
        seen_bases.add(key)
        values = check_collection(base_override.get("values"), "native actor base values")
        essential = base_override.get("essential")
        if essential is not None and (version < 84 or type(essential) is not bool):
            raise RuntimeStateError("Invalid or unsupported essential base override")
        factions = base_override.get("factions")
        if factions is not None:
            if version < 90:
                raise RuntimeStateError("Faction base overrides require version90")
            entries = check_collection(factions, "actor base factions")
            seen_factions = set()
            for entry in entries:
                if not isinstance(entry, list) or len(entry) != 2:
                    raise RuntimeStateError("Invalid actor base faction")
                faction, rank = entry
                native_key(faction)
                if (not faction.startswith("content:") or faction in seen_factions
                        or type(rank) is not int or not -128 <= rank <= 127):
                    raise RuntimeStateError("Invalid or duplicate actor base faction")
                seen_factions.add(faction)
        full_name = base_override.get("full_name")
        level = base_override.get("level")
        combat_style = base_override.get("combat_style")
        actor_class = base_override.get("class")
        if full_name is not None and (version < 108 or not isinstance(full_name, str)):
            raise RuntimeStateError("Invalid actor full name override")
        if level is not None and (version < 108 or not isinstance(level, list) or len(level) != 4
                or type(level[0]) is not int or not -32768 <= level[0] <= 32767 or type(level[1]) is not bool
                or any(type(v) is not int or not 0 <= v <= 65535 for v in level[2:])):
            raise RuntimeStateError("Invalid actor level override")
        if combat_style is not None:
            if version < 129:
                raise RuntimeStateError("Actor combat style overrides require version 129")
            if combat_style != "null":
                native_key(combat_style)
                if not combat_style.startswith("content:"):
                    raise RuntimeStateError("Invalid actor combat style override")
        if actor_class is not None:
            native_key(actor_class)
            if (version < 131 or kind != 0 or not key.startswith("content:")
                    or not actor_class.startswith("content:")):
                raise RuntimeStateError("Invalid actor class override")
        if len(values) > 72 or (not values and essential is None and factions is None and full_name is None
                               and level is None and combat_style is None and actor_class is None):
            raise RuntimeStateError("Invalid TES4 native actor base value count")
        seen_values: set[int] = set()
        for entry in values:
            if not isinstance(entry, list) or len(entry) != 3:
                raise RuntimeStateError("Invalid TES4 native actor base value")
            av, storage, value = entry
            if type(av) is not int or not 0 <= av < 72 or av == 11 or 37 <= av <= 39 or av in seen_values:
                raise RuntimeStateError("Invalid or duplicate TES4 native actor base value")
            seen_values.add(av)
            if kind == 1 and 12 <= av <= 32 and av not in (12, 19, 26):
                raise RuntimeStateError("Noncanonical TES4 creature base skill")
            if type(storage) is not int or storage != int(av >= 40):
                raise RuntimeStateError("Invalid TES4 native actor base storage type")
            if storage == 0:
                maximum = (1 << 31) - 1 if av == 8 else 65535 if av in (9, 10) else 255
                minimum = -(1 << 31) if av == 8 else 0
                if type(value) is not int or not minimum <= value <= maximum:
                    raise RuntimeStateError("TES4 native actor base exceeds storage width")
            else:
                native_float(value)

    for actor in native_actors:
        if not isinstance(actor, dict):
            raise RuntimeStateError("Invalid TES4 native actor values")
        key, base = actor.get("actor"), actor.get("base")
        native_key(key)
        native_key(base)
        if key in native_keys:
            raise RuntimeStateError("Duplicate TES4 native actor-value identity")
        native_keys.add(key)
        owner, process = actor.get("owner"), actor.get("process")
        if any(type(v) is not int or v not in (0, 1) for v in (owner, process)):
            raise RuntimeStateError("Invalid TES4 native actor-value owner/process")
        is_player = key == player["reference"]
        if (owner == 0) != is_player:
            raise RuntimeStateError("TES4 native actor-value player identity mismatch")
        if not is_player and bases.get(key) != base:
            raise RuntimeStateError("Dangling or mismatched TES4 native actor-value reference")
        alerted = actor.get("process_alerted")
        if alerted is not None and (version < 82 or type(alerted) is not bool):
            raise RuntimeStateError("Invalid native process alert or schema")
        action = actor.get("process_action")
        if action is not None and (version < 26 or process != 1 or type(action) is not int
                                  or not -32768 <= action <= 32767):
            raise RuntimeStateError("TES4 native action code requires Active process, signed int16 and version 26")
        knocked = actor.get("process_knocked_state")
        if knocked is not None and (version < 25 or process != 1 or type(knocked) is not int
                                   or not -128 <= knocked <= 127):
            raise RuntimeStateError("TES4 native knocked byte requires Active process, signed int8 and version 25")
        form_values = actor.get("player_form_values")
        if form_values is not None:
            if version < 10 or owner != 0:
                raise RuntimeStateError("TES4 player form values require player ownership and version 10")
            if not isinstance(form_values, list) or len(form_values) != 4 or any(
                type(value) is not int or not -(1 << 31) <= value < (1 << 31) for value in form_values
            ):
                raise RuntimeStateError("Invalid TES4 player form values")
        values = actor.get("values")
        if not isinstance(values, list) or len(values) != 72:
            raise RuntimeStateError("TES4 native actor values require 72 entries")
        bounty = actor.get("bounty")
        reputation = actor.get("reputation")
        if reputation is not None:
            if version < 46 or owner != 0 or "infamy" in state["player"]["actor_values"]:
                raise RuntimeStateError("Owned Player reputation requires schema46 and no legacy Infamy authority")
            if not isinstance(reputation, dict) or set(reputation) != {"fame", "infamy", "bounty_accumulator"}:
                raise RuntimeStateError("Invalid Player reputation storage")
            for name, amount in reputation.items():
                if name == "bounty_accumulator" and amount is None:
                    continue
                if type(amount) is not int or not -(1 << 31) <= amount < (1 << 31):
                    raise RuntimeStateError("Player reputation requires signed int32 counters")
            if any(not isinstance(values[av], list) or len(values[av]) != 4
                   or native_float(values[av][0]) != 0 for av in (38, 39)):
                raise RuntimeStateError("Player reputation has duplicate AV38/39 base authority")
        if bounty is not None:
            if version < 44:
                raise RuntimeStateError("Owned crime gold requires schema44")
            if not isinstance(bounty, dict) or set(bounty) != {
                "normal", "shivering_isles", "player_in_shivering_isles"
            }:
                raise RuntimeStateError("Invalid TES4 crime gold storage")
            normal = native_float(bounty["normal"])
            alternate = native_float(bounty["shivering_isles"])
            realm = bounty["player_in_shivering_isles"]
            if normal < 0 or type(realm) is not bool:
                raise RuntimeStateError("Invalid TES4 crime gold bucket or realm flag")
            if owner != 0 and (realm or alternate != 0):
                raise RuntimeStateError("Nonplayer crime gold cannot own alternate Player storage")
            if (not isinstance(values[37], list) or len(values[37]) != 4
                    or native_float(values[37][0]) != 0):
                raise RuntimeStateError("Crime gold has duplicate scalar AV37 base authority")
        form_health = actor.get("nonplayer_form_health")
        if form_health is not None:
            if version < 17 or owner != 1 or type(form_health) is not int or not -(1 << 31) <= form_health < (1 << 31):
                raise RuntimeStateError("TES4 nonplayer form Health requires nonplayer ownership, int32 and version 17")
            expected_base = struct.unpack("<f", struct.pack("<f", form_health))[0]
            if not isinstance(values[8], list) or len(values[8]) != 4 or native_float(values[8][0]) != expected_base:
                raise RuntimeStateError("TES4 nonplayer form Health conflicts with resolved float base")
        contact_spells = actor.get("leveled_contact_spells")
        if contact_spells is not None:
            if version < 79 or owner != 1:
                raise RuntimeStateError("TES4 leveled contact spells require v79 nonplayer ownership")
            seen = set()
            for spell in check_collection(contact_spells, "leveled contact spells"):
                native_key(spell)
                if spell in seen:
                    raise RuntimeStateError("Duplicate TES4 leveled contact spell")
                seen.add(spell)
        abilities = actor.get("passive_abilities")
        if abilities is not None:
            if version < 18:
                raise RuntimeStateError("TES4 passive ability ownership requires version 18")
            seen_spells = set()
            codes = {int.from_bytes(code.encode("ascii"), "little") for code in
                ("WABR", "WKFI", "WKFR", "WKSH", "WKMA", "WKPO", "FOSP", "SABS", "STMA", "INVI", "DRFA", "VAMP",
                 "CHML", "FOAT", "FOHE", "FOSK", "FTHR", "DRAT", "DRHE", "RSFI", "RSPO", "RSDI", "RSMA",
                 "RSFR", "RSSH", "RSNW", "RSPA", "FISH", "FRSH", "LISH", "RFLC", "REDG")}
            for ability in check_collection(abilities, "passive ability ownership list"):
                if not isinstance(ability, dict):
                    raise RuntimeStateError("Invalid TES4 passive ability")
                spell = ability.get("spell")
                native_key(spell)
                spell_type = ability.get("spell_type", 4)
                if type(spell_type) is not int or spell_type not in (1, 4) or (version < 78 and spell_type != 4):
                    raise RuntimeStateError("TES4 passive spell type requires Ability4 or version78 Disease1")
                if spell in seen_spells:
                    raise RuntimeStateError("Duplicate TES4 passive ability ownership")
                seen_spells.add(spell)
                effects = check_collection(ability.get("effects"), "passive ability effect list")
                if not effects:
                    raise RuntimeStateError("Empty TES4 passive ability effects")
                seen_indices = set()
                for effect in effects:
                    if not isinstance(effect, list) or len(effect) != (5 if version >= 19 else 4):
                        raise RuntimeStateError("Invalid TES4 passive value-modifier ownership")
                    index, code, av, magnitude = effect[:4]
                    if (type(index) is not int or not 0 <= index < (1 << 32) or index in seen_indices
                        or type(code) is not int or code not in codes
                        or type(av) is not int or not 0 <= av < 72):
                        raise RuntimeStateError("Invalid TES4 passive value-modifier ownership")
                    native_float(magnitude)
                    if version >= 19 and effect[4] is not None:
                        native_float(effect[4])
                    seen_indices.add(index)
        for value in values:
            if not isinstance(value, list) or len(value) != 4:
                raise RuntimeStateError("Invalid TES4 native actor-value categories")
            base_value = native_float(value[0])
            maximum, script, damage = [0.0 if v is None else native_float(v) for v in value[1:]]
            if owner == 0:
                native_float(base_value + maximum + script + damage)
            else:
                low = native_float(base_value + script + damage)
                if process == 1:
                    native_float(low + maximum)

        food = check_collection(actor.get("ingredient_restoration", []), "ingredient restoration list")
        if food and (version < 92 or owner != 0):
            raise RuntimeStateError("TES4 ingredient restoration requires Player ownership and version92")
        for effect in food:
            if not isinstance(effect, dict) or set(effect) not in (
                    {"ingredient", "elapsed"}, {"ingredient", "elapsed", "magnitude", "duration"},
                    {"ingredient", "elapsed", "magnitude", "duration", "actor_value"},
                    {"ingredient", "elapsed", "actor_value"}):
                raise RuntimeStateError("Invalid TES4 ingredient restoration state")
            magnitude = native_float(effect.get("magnitude", 5))
            duration = native_float(effect.get("duration", 1))
            actor_value = effect.get("actor_value", 10)
            allowed = (((5, 1), (-1, 3), (-2, 6), (-2, 9), (-3, 10), (-3, 12)) if actor_value == 10
                       else ((-5, 1), (1, 3), (2, 3), (2, 4), (3, 5), (3, 6)) if actor_value == 8
                       else ((5, 1),) if actor_value == 5 and version >= 102 else ())
            if (("actor_value" in effect and version < 100) or (magnitude, duration) not in allowed
                    or (version < 98 and ("magnitude" in effect or "duration" in effect))):
                raise RuntimeStateError("Invalid TES4 resolved ingredient potency/version")
            key = effect["ingredient"]
            if not isinstance(key, str) or not key.startswith("content:"):
                raise RuntimeStateError("Invalid TES4 consumed ingredient identity")
            native_key(key)
            elapsed = native_float(effect["elapsed"])
            if not 0 <= elapsed < duration:
                raise RuntimeStateError("Invalid TES4 ingredient restoration time")

        for field, minimum in (("fire_weakness", 113), ("spell_chameleon", 119)):
            effects = check_collection(actor.get(field, []), field)
            if effects and (version < minimum or owner != 1):
                raise RuntimeStateError(f"{field} requires a nonplayer actor and schema {minimum}")
            sources = set()
            for effect in effects:
                if not isinstance(effect, dict) or set(effect) != {"spell", "magnitude", "remaining"}:
                    raise RuntimeStateError(f"Invalid {field} effect")
                spell = effect["spell"]
                if not isinstance(spell, str) or not spell.startswith("content:") or spell in sources:
                    raise RuntimeStateError(f"Invalid {field} source")
                native_key(spell)
                sources.add(spell)
                if native_float(effect["magnitude"]) <= 0 or native_float(effect["remaining"]) <= 0:
                    raise RuntimeStateError(f"Invalid {field} magnitude or remaining time")

        if "buoyancy" in actor:
            effect = actor["buoyancy"]
            if version < 120 or owner != 0 or not isinstance(effect, dict) or set(effect) != {
                "spell", "magnitude", "remaining"
            }:
                raise RuntimeStateError("Invalid TES4 Buoyancy ownership")
            spell = effect["spell"]
            if not isinstance(spell, str) or not spell.startswith("content:"):
                raise RuntimeStateError("Invalid TES4 Buoyancy source")
            native_key(spell)
            if native_float(effect["magnitude"]) < 0 or native_float(effect["remaining"]) <= 0:
                raise RuntimeStateError("Invalid TES4 Buoyancy magnitude or remaining time")

        if "frost_shell" in actor:
            effect = actor["frost_shell"]
            if version < 121 or owner != 0 or not isinstance(effect, dict) or set(effect) != {
                "source", "magnitude", "remaining"
            }:
                raise RuntimeStateError("Invalid TES4 Frost Shell ownership")
            if (not _canonical_content_key(effect["source"]) or native_float(effect["magnitude"]) <= 0
                    or native_float(effect["remaining"]) <= 0):
                raise RuntimeStateError("Invalid TES4 Frost Shell effect")

        fortify = check_collection(actor.get("fortify_effects", []), "Fortify effect list")
        if fortify and version < 124:
            raise RuntimeStateError("TES4 Fortify effects require version124")
        sources = set()
        for effect in fortify:
            if not isinstance(effect, dict) or set(effect) != {"spell", "actor_value", "magnitude", "remaining"}:
                raise RuntimeStateError("Invalid TES4 Fortify effect")
            spell, av = effect["spell"], effect["actor_value"]
            if owner != 0 and av != 8:
                raise RuntimeStateError("Invalid TES4 Fortify effect ownership")
            magnitude = native_float(effect["magnitude"])
            if (not isinstance(spell, str) or not spell.startswith("content:") or type(av) is not int
                    or not 0 <= av <= 9 or (spell, av) in sources
                    or magnitude == 0 or (magnitude < 0 and av >= 8)
                    or native_float(effect["remaining"]) <= 0):
                raise RuntimeStateError("Invalid TES4 Fortify effect")
            native_key(spell)
            sources.add((spell, av))

        chameleon = check_collection(actor.get("scroll_chameleon", []), "scroll Chameleon list")
        if chameleon and (version < 93 or owner != 0):
            raise RuntimeStateError("TES4 scroll Chameleon requires Player ownership and version93")
        sources = set()
        for effect in chameleon:
            if not isinstance(effect, dict) or set(effect) != ({"scroll", "enchantment", "magnitude", "elapsed"} | ({"duration"} if version >= 132 else set())):
                raise RuntimeStateError("Invalid TES4 scroll Chameleon state")
            for field in ("scroll", "enchantment"):
                key = effect[field]
                if not isinstance(key, str) or not key.startswith("content:"):
                    raise RuntimeStateError("Invalid TES4 scroll Chameleon source")
                native_key(key)
            if effect["enchantment"] in sources:
                raise RuntimeStateError("Duplicate TES4 Chameleon enchantment source")
            sources.add(effect["enchantment"])
            if native_float(effect["magnitude"]) <= 0 or not 0 <= native_float(effect["elapsed"]) < native_float(effect.get("duration", 30)):
                raise RuntimeStateError("Invalid TES4 scroll Chameleon magnitude or lifetime")

        poisons = check_collection(actor.get("weapon_poison_effects", []), "weapon poison list")
        if poisons and version < 105:
            raise RuntimeStateError("Timed weapon poison requires schema105")
        for effect in poisons:
            if not isinstance(effect, dict) or set(effect) != {"poison", "attacker", "magnitude", "duration", "elapsed"}:
                raise RuntimeStateError("Invalid timed weapon poison fields")
            key = effect["poison"]
            if (not _weapon_poison_key(key, version) or not key.startswith("dynamic:shared-item:")
                    or effect["attacker"] != "dynamic:player:0000000000000001"
                    or native_float(effect["magnitude"]) != 1 or native_float(effect["duration"]) != 5
                    or not 0 <= native_float(effect["elapsed"]) < 5):
                raise RuntimeStateError("Invalid timed weapon poison ownership or lifetime")

        timed_magic = check_collection(actor.get("timed_magic", []), "active magic effects")
        if timed_magic and version < 134:
            raise RuntimeStateError("Active magic effects require schema 134")
        for effect in timed_magic:
            if not isinstance(effect, dict) or set(effect) != {
                    "source", "origin", "application", "code", "actor_value", "magnitude", "duration", "elapsed"}:
                raise RuntimeStateError("Invalid active magic fields")
            native_key(effect["source"])
            if (not effect["source"].startswith(("dynamic:shared-item:", "content:"))
                    or any(type(effect[k]) is not int for k in ("origin", "application", "code", "actor_value"))
                    or not 0 <= effect["origin"] <= 6
                    or not 0 < effect["application"] <= 0xffffffff or not 0 < effect["code"] <= 0xffffffff
                    or not (0 <= effect["actor_value"] < 72 or effect["actor_value"] == 0xffffffff)
                    or not 0 <= native_float(effect["magnitude"]) <= 65535
                    or not 0 <= native_float(effect["elapsed"]) < native_float(effect["duration"]) <= 65535):
                raise RuntimeStateError("Invalid active magic source, magnitude or lifetime")

        modifiers = check_collection(actor.get("melee_enchantment_modifiers", []), "melee enchantment modifier list")
        if modifiers and version < 117:
            raise RuntimeStateError("Timed melee enchantments require schema117")
        modifier_sources = set()
        for effect in modifiers:
            if not isinstance(effect, dict) or set(effect) != {
                    "enchantment", "other_actor", "actor_value", "delta", "remaining"}:
                raise RuntimeStateError("Invalid timed melee enchantment modifier fields")
            enchantment, other, av = effect["enchantment"], effect["other_actor"], effect["actor_value"]
            source = (enchantment, other, av)
            delta = native_float(effect["delta"])
            if (not isinstance(enchantment, str) or not enchantment.startswith("content:")
                    or not isinstance(other, str) or other in ("null", actor["actor"])
                    or type(av) is not int or av not in (8, 26, 32, 49, 64, 68, 255)
                    or not delta or (av in (8, 64, 68) and delta >= 0) or (av in (49, 255) and delta != 1)
                    or native_float(effect["remaining"]) <= 0
                    or source in modifier_sources):
                raise RuntimeStateError("Invalid timed melee enchantment modifier")
            native_key(enchantment)
            native_key(other)
            modifier_sources.add(source)

        lights = check_collection(actor.get("potion_light_effects", []), "potion Light list")
        if lights and (version < 99 or owner != 0):
            raise RuntimeStateError("TES4 potion Light requires Player ownership and schema99")
        for effect in lights:
            if not isinstance(effect, dict) or set(effect) != {"potion", "light", "magnitude", "duration", "elapsed"}:
                raise RuntimeStateError("Invalid TES4 potion Light state")
            for field in ("potion", "light"):
                key = effect[field]
                if not isinstance(key, str) or not key.startswith("content:"):
                    raise RuntimeStateError("Invalid TES4 potion Light source")
                native_key(key)
            magnitude = native_float(effect["magnitude"])
            duration, elapsed = native_float(effect["duration"]), native_float(effect["elapsed"])
            if magnitude <= 0 or duration <= 0 or not 0 <= elapsed < duration:
                raise RuntimeStateError("Invalid TES4 potion Light magnitude or lifetime")

        powers = check_collection(actor.get("used_powers", []), "greater-power use history")
        if powers and (version < 95 or owner != 0):
            raise RuntimeStateError("TES4 greater-power history requires Player ownership and version95")
        sources = set()
        for power in powers:
            if not isinstance(power, dict) or set(power) != {"spell", "used_at"}:
                raise RuntimeStateError("Invalid TES4 greater-power use history")
            key = power["spell"]
            if not isinstance(key, str) or not key.startswith("content:"):
                raise RuntimeStateError("Invalid TES4 greater-power source")
            native_key(key)
            if key in sources:
                raise RuntimeStateError("Duplicate TES4 greater-power use history")
            sources.add(key)
            when = power["used_at"]
            if isinstance(when, bool) or not isinstance(when, (int, float)) or not math.isfinite(when) or when < 0:
                raise RuntimeStateError("Invalid TES4 greater-power clock")

        potions = check_collection(actor.get("potion_attribute_effects", []), "potion attribute list")
        if potions and (version < 94 or owner != 0):
            raise RuntimeStateError("TES4 potion attributes require Player ownership and version94")
        for effect in potions:
            if not isinstance(effect, dict) or set(effect) != {"potion", "duration", "elapsed", "modifiers"}:
                raise RuntimeStateError("Invalid TES4 potion attribute state")
            key = effect["potion"]
            if not isinstance(key, str) or not key.startswith("content:"):
                raise RuntimeStateError("Invalid TES4 potion attribute source")
            native_key(key)
            duration, elapsed = native_float(effect["duration"]), native_float(effect["elapsed"])
            if duration <= 0 or not 0 <= elapsed < duration:
                raise RuntimeStateError("Invalid TES4 potion attribute lifetime")
            modifiers = check_collection(effect["modifiers"], "potion attribute contributions")
            if not 1 <= len(modifiers) <= 8:
                raise RuntimeStateError("Invalid TES4 potion attribute contribution count")
            attributes = set()
            for modifier in modifiers:
                if not isinstance(modifier, dict) or set(modifier) != {"attribute", "delta"}:
                    raise RuntimeStateError("Invalid TES4 potion attribute contribution")
                attribute = modifier["attribute"]
                if (type(attribute) is not int or not 0 <= attribute < 8 or attribute in attributes
                        or native_float(modifier["delta"]) == 0):
                    raise RuntimeStateError("Invalid or duplicate TES4 potion attribute")
                attributes.add(attribute)

        paralysis = check_collection(actor.get("melee_paralysis", []), "melee paralysis list")
        if version < 70 and paralysis:
            raise RuntimeStateError("TES4 melee paralysis ownership requires version 70")
        causes = set()
        for effect in paralysis:
            if not isinstance(effect, dict) or set(effect) != {
                    "cause", "duration", "elapsed", "applied", "terminated", "removed"}:
                raise RuntimeStateError("Invalid TES4 melee paralysis state")
            cause = effect["cause"]
            if type(cause) is not int or not 0 < cause < next_action or cause in seen_actions or cause in causes:
                raise RuntimeStateError("Invalid, duplicate or uncommitted TES4 melee paralysis cause")
            causes.add(cause)
            duration, elapsed = native_float(effect["duration"]), native_float(effect["elapsed"])
            applied, terminated, removed = (effect[key] for key in ("applied", "terminated", "removed"))
            if (any(type(flag) is not bool for flag in (applied, terminated, removed))
                    or duration < 0 or not 0 <= elapsed <= duration or (not applied and elapsed != 0)
                    or (removed and not (applied and terminated))
                    or (applied and not terminated and elapsed >= duration)):
                raise RuntimeStateError("Invalid TES4 melee paralysis lifecycle")

        if bounty is not None and owner == 0:
            native_float(native_float(bounty["normal"]) + sum(
                0.0 if modifier is None else native_float(modifier) for modifier in values[37][1:]))
        if reputation is not None:
            for av, name in ((38, "fame"), (39, "infamy")):
                native_float(reputation[name] + sum(
                    0.0 if modifier is None else native_float(modifier) for modifier in values[av][1:]))

    manager_time = native_float(state.get("native_actor_manager_time", 0))
    update_times = check_collection(state.get("native_actor_update_times", []), "native actor update time list")
    if version < 16 and (manager_time != 0 or update_times):
        raise RuntimeStateError("TES4 native actor clocks require version 16")
    if manager_time > 100000:
        raise RuntimeStateError("Invalid TES4 native actor manager time")
    clock_keys = set()
    for entry in update_times:
        if not isinstance(entry, dict) or set(entry) != {"actor", "time"}:
            raise RuntimeStateError("Invalid TES4 native actor update time")
        native_key(entry["actor"])
        if entry["actor"] not in native_keys or entry["actor"] in clock_keys:
            raise RuntimeStateError("Duplicate or dangling TES4 native actor update time")
        if native_float(entry["time"]) > 100000:
            raise RuntimeStateError("Invalid TES4 native actor update time")
        clock_keys.add(entry["actor"])

    breath = check_collection(state.get("native_actor_breath", []), "native actor breath list")
    if version < 14 and breath:
        raise RuntimeStateError("TES4 native actor breath requires version 14")
    breath_keys = set()
    for entry in breath:
        if not isinstance(entry, dict) or set(entry) != {"actor", "remaining"}:
            raise RuntimeStateError("Invalid TES4 native actor breath")
        native_key(entry["actor"])
        if entry["actor"] not in native_keys or entry["actor"] in breath_keys:
            raise RuntimeStateError("Duplicate or dangling TES4 native actor breath")
        native_float(entry["remaining"])
        breath_keys.add(entry["actor"])

    death_counts = check_collection(state.get("native_death_counts", []), "native death count list")
    if version < 13 and death_counts:
        raise RuntimeStateError("TES4 native death counts require version 13")
    counted_bases = set()
    for entry in death_counts:
        if not isinstance(entry, dict) or set(entry) != {"base", "count"}:
            raise RuntimeStateError("Invalid TES4 native death count")
        native_key(entry["base"])
        if entry["base"] in counted_bases or type(entry["count"]) is not int or not 0 <= entry["count"] <= 65535:
            raise RuntimeStateError("Invalid or duplicate TES4 native death count")
        counted_bases.add(entry["base"])

    lives = check_collection(state.get("native_actor_life", []), "native actor life list")
    death_events = check_collection(state.get("pending_death_events", []), "pending death event list")
    next_death = state.get("next_death_event", 1)
    if version < 12 and (lives or death_events or next_death != 1):
        raise RuntimeStateError("TES4 native actor lifecycle requires version 12")
    if type(next_death) is not int or not 1 <= next_death < 1 << 64:
        raise RuntimeStateError("Invalid TES4 next death event identity")
    modifiers = check_collection(state.get("disposition_modifiers", []), "disposition modifier list")
    if version < 66 and modifiers:
        raise RuntimeStateError("Disposition modifiers require runtime schema66")
    modifier_pairs = set()
    for entry in modifiers:
        if not isinstance(entry, dict):
            raise RuntimeStateError("Invalid disposition modifier")
        pair = (entry.get("actor"), entry.get("target"))
        for key in pair:
            native_key(key)
            if key not in native_keys or key == "content:oblivion.esm:000014":
                raise RuntimeStateError("Invalid or dangling disposition actor identity")
        value = entry.get("value")
        if pair in modifier_pairs or type(value) is not int or not -(1 << 31) <= value < 1 << 31:
            raise RuntimeStateError("Invalid or duplicate disposition modifier")
        modifier_pairs.add(pair)
    _validate_bound_abilities(state)
    reactions = check_collection(state.get("faction_reactions", []), "faction reaction list")
    if version < 81 and reactions:
        raise RuntimeStateError("Faction reactions require runtime schema81")
    reaction_pairs = set()
    for entry in reactions:
        if not isinstance(entry, dict) or set(entry) != {"from", "to", "value"}:
            raise RuntimeStateError("Invalid faction reaction")
        pair = (entry["from"], entry["to"])
        for key in pair:
            native_key(key)
            if not key.startswith("content:"):
                raise RuntimeStateError("Faction reaction requires content identities")
        value = entry["value"]
        if pair in reaction_pairs or type(value) is not int or not -(1 << 31) <= value < 1 << 31:
            raise RuntimeStateError("Invalid or duplicate faction reaction")
        reaction_pairs.add(pair)
    friend_hits = state.get("friend_hit_counters", {})
    if not isinstance(friend_hits, dict) or len(friend_hits) > MAX_COLLECTION:
        raise RuntimeStateError("Invalid friend-hit owner map")
    if version < 67 and friend_hits:
        raise RuntimeStateError("Friend-hit counters require runtime schema67")
    for owner, entries in friend_hits.items():
        native_key(owner)
        if owner not in native_keys or owner == "content:oblivion.esm:000014":
            raise RuntimeStateError("Invalid or dangling friend-hit owner identity")
        for entry in check_collection(entries, "friend-hit entry list"):
            if not isinstance(entry, dict) or set(entry) != {"target", "count", "elapsed"}:
                raise RuntimeStateError("Invalid friend-hit entry")
            target = entry["target"]
            native_key(target)
            if target not in native_keys or target == "content:oblivion.esm:000014":
                raise RuntimeStateError("Invalid or dangling friend-hit target identity")
            if type(entry["count"]) is not int or not 0 <= entry["count"] <= 65535:
                raise RuntimeStateError("Invalid friend-hit count")
            native_float(entry["elapsed"])
    controllers = state.get("combat_controllers", {})
    if not isinstance(controllers, dict) or len(controllers) > MAX_COLLECTION:
        raise RuntimeStateError("Invalid combat-controller owner map")
    if version < 68 and controllers:
        raise RuntimeStateError("Combat controllers require runtime schema68")
    for owner, entries in controllers.items():
        native_key(owner)
        if (owner not in native_keys or owner == "content:oblivion.esm:000014"
                or (version < 69 and owner == player["reference"])):
            raise RuntimeStateError("Invalid or dangling combat-controller owner identity")
        seen_targets = set()
        previous_priority = None
        for entry in check_collection(entries, "combat-controller target list"):
            if not isinstance(entry, dict) or set(entry) != {"target", "priority", "marker", "value_0c", "value_10"}:
                raise RuntimeStateError("Invalid combat-controller target")
            target = entry["target"]
            native_key(target)
            if (target not in native_keys or target in (owner, "content:oblivion.esm:000014")
                    or target in seen_targets):
                raise RuntimeStateError("Invalid or duplicate combat-controller target identity")
            priority, marker = entry["priority"], entry["marker"]
            if type(priority) is not int or not -(1 << 31) <= priority < 1 << 31:
                raise RuntimeStateError("Invalid combat-controller priority")
            if previous_priority is not None and previous_priority < priority:
                raise RuntimeStateError("Invalid combat-controller target order")
            if type(marker) is not int or not 0 <= marker <= 255:
                raise RuntimeStateError("Invalid combat-controller marker")
            native_float(entry["value_0c"])
            native_float(entry["value_10"])
            previous_priority = priority
            seen_targets.add(target)
    value_bases = {actor["actor"]: actor["base"] for actor in native_actors}
    legacy_refs = {reference["key"]: reference for reference in references}
    life_keys: set[str] = set()

    def life_source(key: Any) -> None:
        if key == "null":
            return
        native_key(key)
        if key != player["reference"] and key not in bases:
            raise RuntimeStateError("Dangling TES4 native life source")

    for life in lives:
        if not isinstance(life, dict):
            raise RuntimeStateError("Invalid TES4 native actor life state")
        key, base = life.get("actor"), life.get("base")
        native_key(key)
        native_key(base)
        if key in life_keys:
            raise RuntimeStateError("Duplicate TES4 native actor life identity")
        life_keys.add(key)
        if (key != player["reference"] and bases.get(key) != base) or value_bases.get(key, base) != base:
            raise RuntimeStateError("Dangling or mismatched TES4 native actor life reference")
        phase, remaining, killer = life.get("phase"), life.get("recovery_remaining"), life.get("killer")
        life_source(killer)
        if type(phase) is not int or phase not in (0, 1, 2):
            raise RuntimeStateError("Invalid TES4 native actor life phase")
        remaining = native_float(remaining)
        if remaining < 0 or (phase != 2 and remaining != 0) or (phase == 0 and killer != "null"):
            raise RuntimeStateError("Invalid TES4 native actor life timer or killer")
        custom = legacy_refs.get(key, {}).get("custom_state", {})
        if "obscript.dead" in custom:
            old = custom["obscript.dead"]
            if type(old) is not bool or old != (phase == 1):
                raise RuntimeStateError("TES4 native actor life conflicts with legacy obscript.dead")

    for reference in references:
        if ((any(reference.get(name) is not None for name in ("item_condition", "item_charge"))
                or reference.get("weapon_poison") is not None or reference.get("soul_level", 0))
                and (reference.get("actor_draw_state") is not None or reference["key"] in native_keys
                     or reference["key"] in life_keys or reference["key"] == player["reference"])):
            raise RuntimeStateError("TES4 actor reference cannot own loose item extras")
    for reference in references:
        draw = reference.get("actor_draw_state")
        if draw is None:
            continue
        if version < 29:
            raise RuntimeStateError("TES4 native actor draw state requires version 29")
        if type(draw) is not int or draw not in (0, 1, 2):
            raise RuntimeStateError("Invalid TES4 native actor draw state")
        key, base = reference["key"], reference["base"]
        life = next((item for item in lives if item["actor"] == key), None)
        if (key == player["reference"] or value_bases.get(key) != base or
                life is None or life["base"] != base):
            raise RuntimeStateError("Dangling or mismatched TES4 native actor draw state owner")

    engagements = check_collection(state.get("native_combat_engagements", []), "native combat engagement list")
    if version < 15 and engagements:
        raise RuntimeStateError("TES4 native combat engagements require version 15")
    phases = {life["actor"]: life["phase"] for life in lives}
    seen_engagements: set[tuple[str, str]] = set()
    for engagement in engagements:
        if not isinstance(engagement, dict) or set(engagement) != {"first", "second"}:
            raise RuntimeStateError("Invalid TES4 combat engagement")
        first, second = engagement["first"], engagement["second"]
        native_key(first)
        native_key(second)
        pair = (first, second)
        if (first >= second or pair in seen_engagements or
                any(actor not in native_keys or actor not in phases or phases[actor] == 1 for actor in pair)):
            raise RuntimeStateError("Invalid, duplicate, dangling or terminal TES4 combat engagement")
        seen_engagements.add(pair)
    action_owners = check_collection(state.get("physical_action_owners", []), "physical action owner list")
    if version < 20 and action_owners:
        raise RuntimeStateError("TES4 physical action owners require version 20")
    owned_ids: set[int] = set()
    for entry in action_owners:
        if not isinstance(entry, dict) or set(entry) != {"id", "actor"}:
            raise RuntimeStateError("Invalid TES4 physical action owner")
        identity, actor = entry["id"], entry["actor"]
        native_key(actor)
        if (type(identity) is not int or identity not in seen_actions or identity in owned_ids
                or actor not in native_keys or phases.get(actor) != 0):
            raise RuntimeStateError("Invalid, duplicate, dangling or incapacitated TES4 physical action owner")
        owned_ids.add(identity)
    clocks = check_collection(state.get("native_animation_clocks", []), "native animation clocks")
    if version < 23 and clocks:
        raise RuntimeStateError("TES4 animation clocks require version23")
    clock_actors: set[str] = set()
    for entry in clocks:
        if not isinstance(entry, dict) or set(entry) != {"actor", "clock"}:
            raise RuntimeStateError("Invalid TES4 native animation clock")
        actor = entry["actor"]
        native_key(actor)
        if actor in clock_actors or actor not in native_keys or actor not in phases or native_float(entry["clock"]) < 0:
            raise RuntimeStateError("Duplicate, dangling or invalid TES4 animation clock")
        clock_actors.add(actor)
    getup_idles = check_collection(state.get("native_getup_idles", []), "native GetUp IDLE list")
    if version < 71 and getup_idles:
        raise RuntimeStateError("Native GetUp IDLE ownership requires schema71")
    getup_actors: set[str] = set()
    for entry in getup_idles:
        if not isinstance(entry, dict) or set(entry) != {"actor", "base", "idle", "actor_model", "model", "asset_hash"}:
            raise RuntimeStateError("Invalid native GetUp IDLE shape")
        actor, base, idle = entry["actor"], entry["base"], entry["idle"]
        for key in (actor, base, idle):
            native_key(key)
        if (not idle.startswith("content:") or actor in getup_actors or actor not in native_keys
                or value_bases.get(actor) != base or actor not in life_keys):
            raise RuntimeStateError("Duplicate, dangling or mismatched native GetUp IDLE owner")
        getup_actors.add(actor)
        for field in ("actor_model", "model"):
            path = entry[field]
            if not isinstance(path, str) or not path or len(path) >= 260 or any(ord(c) == 0 or ord(c) >= 128 for c in path):
                raise RuntimeStateError("Invalid native GetUp authored C-string path")
        digest = entry["asset_hash"]
        if (not entry["model"].lower().endswith(".kf") or not isinstance(digest, str)
                or len(digest) != 32 or any(c not in "0123456789abcdef" for c in digest)):
            raise RuntimeStateError("Invalid native GetUp KF identity")
    pulses = check_collection(state.get("native_actor_knockback", []), "native actor knockback list")
    if version < 30 and pulses:
        raise RuntimeStateError("TES4 actor knockback requires version30")
    pulse_actors: set[str] = set()
    for entry in pulses:
        if not isinstance(entry, dict) or set(entry) != {"actor", "acceleration", "remaining"}:
            raise RuntimeStateError("Invalid TES4 native actor knockback")
        actor = entry["actor"]
        native_key(actor)
        if actor in pulse_actors or actor not in native_keys or actor not in phases:
            raise RuntimeStateError("Duplicate or dangling TES4 native actor knockback")
        vector = entry["acceleration"]
        if not isinstance(vector, list) or len(vector) != 3:
            raise RuntimeStateError("Invalid TES4 native actor knockback vector")
        for component in vector:
            native_float(component)
        if native_float(entry["remaining"]) < 0:
            raise RuntimeStateError("Negative TES4 native actor knockback timer")
        pulse_actors.add(actor)
    if "native_player_bow_timer" in state:
        if version < 37:
            raise RuntimeStateError("TES4 Player bow timer requires version37")
        native_float(state["native_player_bow_timer"])
    if "native_physical_blend_time_cache" in state:
        cache = state["native_physical_blend_time_cache"]
        if version < 36 or not isinstance(cache, dict) or set(cache) != {"cycle", "stop_key", "start_key", "key_time", "result"}:
            raise RuntimeStateError("Invalid TES4 native physical cache version or shape")
        if type(cache["cycle"]) is not int or not 0 <= cache["cycle"] <= 0xffffffff:
            raise RuntimeStateError("Invalid TES4 native physical cache cycle")
        for field in ("stop_key", "start_key", "key_time", "result"):
            native_float(cache[field])

    def validate_physical_bodies(entry: dict[str, Any]) -> list[dict[str, Any]]:
        model = entry["model"]
        if (not isinstance(model, str) or not model or len(model) > 4096
                or any(ord(c) < 32 or ord(c) >= 127 or c in "\\:" or "A" <= c <= "Z" for c in model)
                or any(component in ("", ".", "..") for component in model.split("/"))):
            raise RuntimeStateError("Noncanonical TES4 ragdoll model path")
        digest = entry["asset_hash"]
        if not isinstance(digest, str) or len(digest) != 32 or any(c not in "0123456789abcdef" for c in digest):
            raise RuntimeStateError("Invalid TES4 ragdoll asset hash")
        bodies = check_collection(entry["bodies"], "native ragdoll bodies")
        if not bodies:
            raise RuntimeStateError("Empty TES4 ragdoll snapshot")
        previous = -1
        nodes: set[int] = set()
        for body in bodies:
            fields = {"record", "node_record", "rotation", "position", "linear_velocity", "angular_velocity"}
            if (not isinstance(body, dict) or not fields <= set(body)
                    or not set(body) <= fields | {"native_packed_velocity", "native_motion"}):
                raise RuntimeStateError("Invalid TES4 ragdoll body")
            packed = body.get("native_packed_velocity")
            if "native_packed_velocity" in body:
                if version < 32 or not isinstance(packed, dict) or set(packed) != {"linear", "angular"}:
                    raise RuntimeStateError("Invalid TES4 packed ragdoll velocity or version")
                for vector in packed.values():
                    if not isinstance(vector, list) or len(vector) != 4:
                        raise RuntimeStateError("Invalid TES4 packed ragdoll lane count")
                    for value in vector:
                        native_float(value)
            if ("native_packed_velocity" in body) != ("native_packed_velocity" in bodies[0]):
                raise RuntimeStateError("Incomplete TES4 packed ragdoll snapshot")
            if "native_motion" in body:
                motion = body["native_motion"]
                if version < 33 or type(motion) is not int or motion not in (1, 6, 7) or "native_packed_velocity" not in body:
                    raise RuntimeStateError("Invalid TES4 logical ragdoll motion or version")
            if ("native_motion" in body) != ("native_motion" in bodies[0]):
                raise RuntimeStateError("Incomplete TES4 logical ragdoll motion snapshot")
            record, node = body["record"], body["node_record"]
            if (type(record) is not int or type(node) is not int or not previous < record <= 0x7fffffff
                    or not 0 <= node <= 0x7fffffff or node in nodes):
                raise RuntimeStateError("Invalid TES4 ragdoll body identity or order")
            previous = record
            nodes.add(node)
            for field, size in [("rotation", 9), ("position", 3), ("linear_velocity", 3), ("angular_velocity", 3)]:
                vector = body[field]
                if not isinstance(vector, list) or len(vector) != size:
                    raise RuntimeStateError("Invalid TES4 ragdoll pose or velocity")
                for value in vector:
                    native_float(value)
            rotation = [native_float(value) for value in body["rotation"]]
            for row in range(3):
                for other in range(row, 3):
                    dot = sum(rotation[row*3+c] * rotation[other*3+c] for c in range(3))
                    if abs(dot - (1. if row == other else 0.)) > 1e-4:
                        raise RuntimeStateError("Nonrigid TES4 ragdoll rotation")
            r = rotation
            determinant = r[0]*(r[4]*r[8]-r[5]*r[7])-r[1]*(r[3]*r[8]-r[5]*r[6])+r[2]*(r[3]*r[7]-r[4]*r[6])
            if abs(determinant - 1.) > 1e-4:
                raise RuntimeStateError("Improper TES4 ragdoll rotation")
        return bodies

    seat = state.get("native_player_furniture")
    if seat is not None:
        fields = {"reference", "base", "cell", "placement", "scale", "marker", "phase", "elapsed",
                  "actor_model", "model_hash", "clip_hashes", "look_yaw"}
        if version < 106 or not isinstance(seat, dict) or set(seat) != fields:
            raise RuntimeStateError("Invalid Player furniture fields/version")
        for key in ("reference", "base", "cell"):
            native_key(seat[key])
        reference = legacy_refs.get(seat["reference"])
        hashes = [seat["model_hash"], *seat["clip_hashes"]]
        if (not seat["reference"].startswith("content:") or not seat["base"].startswith("content:")
                or reference is None or reference["base"] != seat["base"]
                or reference["cell"] != seat["cell"] or player["cell"] != seat["cell"]
                or not reference["enabled"] or reference["deleted"]
                or seat["placement"] != reference["position"]
                or not isinstance(seat["marker"], int) or not 0 <= seat["marker"] < 30
                or seat["phase"] not in (2, 3, 4)
                or not math.isfinite(seat["elapsed"]) or not 0 <= seat["elapsed"] <= 120
                or not math.isfinite(seat["look_yaw"])
                or not math.isfinite(seat["scale"]) or seat["scale"] <= 0
                or not isinstance(seat["actor_model"], str) or not seat["actor_model"]
                or len(seat["clip_hashes"]) != 3
                or any(not isinstance(h, str) or len(h) != 32
                       or any(c not in "0123456789abcdef" for c in h) for h in hashes)):
            raise RuntimeStateError("Invalid Player furniture owner or lifecycle")
        if len(seat["placement"]) != 6 or any(not math.isfinite(v) for v in seat["placement"]):
            raise RuntimeStateError("Invalid Player furniture placement")

    loose_weapons = check_collection(state.get("native_loose_weapons", []), "native loose weapon list")
    if version < 53 and loose_weapons:
        raise RuntimeStateError("TES4 loose weapon physics requires version53")
    loose_keys: set[str] = set()
    for entry in loose_weapons:
        fields = {"reference", "base", "model", "asset_hash", "physical_scale", "scene_collision_flags", "body"}
        if (not isinstance(entry, dict) or not fields <= set(entry)
                or not set(entry) <= fields | {"root_local", "additional_bodies"}):
            raise RuntimeStateError("Invalid TES4 loose weapon snapshot")
        key, base = entry["reference"], entry["base"]
        native_key(key)
        native_key(base)
        if (key in loose_keys or key not in legacy_refs or legacy_refs[key]["base"] != base
                or key in native_keys or key == player["reference"]):
            raise RuntimeStateError("Duplicate, dangling, actor or mismatched TES4 loose weapon owner")
        loose_keys.add(key)
        extra = check_collection(entry.get("additional_bodies", []), "additional loose bodies")
        if version < 103 and extra:
            raise RuntimeStateError("Articulated loose item physics requires version103")
        bodies = [entry["body"], *extra]
        validate_physical_bodies({**entry, "bodies": bodies})
        if (any("native_packed_velocity" not in body or body.get("native_motion") != 1 for body in bodies)
                or native_float(entry["physical_scale"]) <= 0):
            raise RuntimeStateError("Incomplete or invalid TES4 loose weapon physics")
        flags = entry["scene_collision_flags"]
        if type(flags) is not int or not 0 <= flags <= 0xffff:
            raise RuntimeStateError("Invalid TES4 loose weapon collision flags")
        if "root_local" in entry:
            root = entry["root_local"]
            if (not isinstance(root, dict) or set(root) != {"rotation", "position", "scale"}
                    or native_float(root["scale"]) <= 0):
                raise RuntimeStateError("Invalid TES4 loose weapon root")
            validate_physical_bodies({**entry, "bodies": [{"record": 0, "node_record": 0,
                "rotation": root["rotation"], "position": root["position"],
                "linear_velocity": [0., 0., 0.], "angular_velocity": [0., 0., 0.]}]})

    movement = state.get("native_movement")
    if movement is not None:
        if version < 62:
            raise RuntimeStateError("TES4 actor movement requires version62")
        if (not isinstance(movement, dict) or set(movement) != {"discard_movements", "actors"}
                or type(movement["discard_movements"]) is not bool):
            raise RuntimeStateError("Invalid TES4 movement snapshot")
        movement_keys: set[str] = set()
        vectors = {"position", "previous_position", "simulation_position", "velocity", "position_offset",
                   "inertia", "last_stuck_position"}
        flags = {"on_ground", "on_slope", "walking_on_water", "skip_simulation", "active",
                 "collision_mode", "collision_body", "can_water_walk"}
        for entry in check_collection(movement["actors"], "native actor movement list"):
            fields = vectors | flags | {"actor", "base", "standing_on", "stuck_frames"}
            if version >= 63: fields |= {"position_adjusted"}
            if not isinstance(entry, dict) or set(entry) != fields:
                raise RuntimeStateError("Invalid TES4 actor movement snapshot")
            if version >= 63 and entry["position_adjusted"] is not None and type(entry["position_adjusted"]) is not bool:
                raise RuntimeStateError("Invalid TES4 mechanics position adjustment")
            actor, base, standing = entry["actor"], entry["base"], entry["standing_on"]
            native_key(actor)
            native_key(base)
            if standing != "null": native_key(standing)
            if (actor in movement_keys or actor not in native_keys or value_bases.get(actor) != base
                    or standing == actor
                    or standing not in {"null", player["reference"]} and standing not in legacy_refs):
                raise RuntimeStateError("Duplicate, dangling or mismatched TES4 actor movement binding")
            movement_keys.add(actor)
            for field in vectors:
                values = entry[field]
                if not isinstance(values, list) or len(values) != 3:
                    raise RuntimeStateError("Invalid TES4 actor movement vector")
                # Endpoints retain binary64, but must remain representable by
                # the backend's binary32 movement inputs and collision poses.
                for value in values:
                    native_float(value)
                    if abs(value) > 3.4028234663852886e38:
                        raise RuntimeStateError("TES4 actor movement vector exceeds backend range")
            if (type(entry["stuck_frames"]) is not int or not 0 <= entry["stuck_frames"] <= 0xffffffff
                    or any(type(entry[field]) is not bool for field in flags)):
                raise RuntimeStateError("Invalid TES4 actor movement flags or stuck count")

    ragdolls = check_collection(state.get("native_actor_ragdolls", []), "native actor ragdoll list")
    if version < 31 and ragdolls:
        raise RuntimeStateError("TES4 actor ragdolls require version31")
    animated = check_collection(state.get("native_animated_references", []), "animated reference list")
    if version < 85 and animated:
        raise RuntimeStateError("Animated reference bodies require version85")
    animated_keys: set[str] = set()
    ragdoll_actors: set[str] = set()
    for entry, is_reference in [(entry, False) for entry in ragdolls] + [(entry, True) for entry in animated]:
        owner_field = "reference" if is_reference else "actor"
        fields = {owner_field, "base", "model", "asset_hash", "bodies"}
        if (not isinstance(entry, dict) or not fields <= set(entry)
                or not set(entry) <= fields | {"native_blends", "native_controllers", "world_registration", "internal_filters"}):
            raise RuntimeStateError("Invalid TES4 ragdoll snapshot")
        actor, base = entry[owner_field], entry["base"]
        native_key(actor)
        native_key(base)
        if is_reference:
            if (actor in animated_keys or actor not in legacy_refs or legacy_refs[actor]["base"] != base
                    or actor in native_keys or actor == player["reference"] or actor in loose_keys):
                raise RuntimeStateError("Duplicate, dangling or conflicting animated reference owner")
            animated_keys.add(actor)
        else:
            if actor in ragdoll_actors or actor not in native_keys or actor not in phases or value_bases.get(actor) != base:
                raise RuntimeStateError("Duplicate, dangling or mismatched TES4 ragdoll owner")
            ragdoll_actors.add(actor)
        bodies = validate_physical_bodies(entry)
        if not is_reference and any(body.get("native_motion") == 7 for body in bodies):
            raise RuntimeStateError("Fixed anchors are only supported for animated scenery")
        nodes = {body["node_record"] for body in bodies}
        if "world_registration" in entry:
            registration = entry["world_registration"]
            if (version < 50 or not isinstance(registration, dict)
                    or set(registration) != {"bodies", "constraints"}):
                raise RuntimeStateError("Invalid TES4 World registration or version")
            for field in ("bodies", "constraints"):
                records = check_collection(registration[field], "World registration records")
                if (any(type(record) is not int or not 0 <= record <= 0x7fffffff for record in records)
                        or any(a >= b for a, b in zip(records, records[1:]))):
                    raise RuntimeStateError("Invalid TES4 World registration identity or order")
            body_records = {body["record"] for body in bodies}
            if (not set(registration["bodies"]) <= body_records
                    or set(registration["constraints"]) & body_records
                    or (registration["constraints"] and len(registration["bodies"]) < 2)):
                raise RuntimeStateError("Unknown TES4 World body or invalid constraint selection")
        if "internal_filters" in entry:
            filters = check_collection(entry["internal_filters"], "native internal filters")
            if version < 52 or len(filters) != len(bodies):
                raise RuntimeStateError("Invalid TES4 internal filter version or count")
            for body, value in zip(bodies, filters):
                if (not isinstance(value, dict) or set(value) != {"body_record", "packed_filter"}
                        or type(value["body_record"]) is not int or value["body_record"] != body["record"]
                        or type(value["packed_filter"]) is not int or not 0 <= value["packed_filter"] <= 0xffffffff
                        or value["packed_filter"] & 63 >= 32):
                    raise RuntimeStateError("Invalid TES4 internal filter identity, order or layer")
        if "native_blends" in entry:
            blends = check_collection(entry["native_blends"], "native ragdoll blends")
            if (version < 34 or len(blends) > len(bodies)
                    or "native_packed_velocity" not in bodies[0] or "native_motion" not in bodies[0]):
                raise RuntimeStateError("Invalid TES4 native blend version or incomplete body snapshot")
            body_records = {body["record"] for body in bodies}
            previous_blend = -1
            for blend in blends:
                blend_fields = {"body_record", "collision_flags", "requested_motion", "hierarchy_gain", "velocity_gain"}
                if (not isinstance(blend, dict) or not blend_fields <= set(blend)
                        or not set(blend) <= blend_fields | {"registration"}):
                    raise RuntimeStateError("Invalid TES4 native blend snapshot")
                record, flags, request = blend["body_record"], blend["collision_flags"], blend["requested_motion"]
                if (type(record) is not int or record not in body_records or record <= previous_blend
                        or type(flags) is not int or not 0 <= flags <= 0xffff
                        or type(request) is not int or not 0 <= request <= 0xffffffff):
                    raise RuntimeStateError("Invalid TES4 native blend identity, order or flags/request")
                previous_blend = record
                native_float(blend["hierarchy_gain"])
                native_float(blend["velocity_gain"])
                if ("registration" in blend) != ("registration" in blends[0]):
                    raise RuntimeStateError("Incomplete TES4 blend registration state")
                if "registration" in blend:
                    registration = blend["registration"]
                    if (version < 51 or not isinstance(registration, dict)
                            or set(registration) != {"counter", "remembered_world_owner"}
                            or type(registration["counter"]) is not int
                            or not -0x80000000 <= registration["counter"] <= 0x7fffffff
                            or type(registration["remembered_world_owner"]) is not bool):
                        raise RuntimeStateError("Invalid TES4 blend registration state or version")
        if "native_controllers" in entry:
            controls = entry["native_controllers"]
            if (version < 35 or "native_blends" not in entry or "native_motion" not in bodies[0]
                    or "native_packed_velocity" not in bodies[0] or not isinstance(controls, dict)
                    or set(controls) != {"blends", "velocities"}):
                raise RuntimeStateError("Invalid TES4 controller version, shape or incomplete body snapshot")
            def common_controller(controller, fields, state_fields):
                if not isinstance(controller, dict) or set(controller) != fields:
                    raise RuntimeStateError("Invalid TES4 controller fields")
                attached, target = controller["attached_node"], controller["target_node"]
                if (type(attached) is not int or attached not in nodes
                        or (target is not None and (type(target) is not int or target not in nodes))):
                    raise RuntimeStateError("Invalid TES4 controller attachment or target")
                value = controller["state"]
                if not isinstance(value, dict) or set(value) != state_fields:
                    raise RuntimeStateError("Invalid TES4 controller state fields")
                timing, clock = value["timing"], value["clock"]
                if (not isinstance(timing, dict) or set(timing) != {"flags", "frequency", "phase", "start_key", "stop_key"}
                        or type(timing["flags"]) is not int or not 0 <= timing["flags"] <= 0xffff
                        or not isinstance(clock, dict) or set(clock) != {"start_time", "previous_time", "elapsed"}):
                    raise RuntimeStateError("Invalid TES4 controller timing or clock fields")
                for field in ("frequency", "phase", "start_key", "stop_key"): native_float(timing[field])
                for field in ("start_time", "previous_time", "elapsed"): native_float(clock[field])
                return value
            authored = check_collection(controls["blends"], "native authored controllers")
            generated = check_collection(controls["velocities"], "native generated controllers")
            if len(authored) > len(bodies) or len(generated) > len(bodies):
                raise RuntimeStateError("Excessive TES4 owned controller count")
            previous_controller = -1
            attachments = set()
            for controller in authored:
                value = common_controller(controller, {"record", "attached_node", "target_node", "state"},
                    {"timing", "clock", "keys", "cursor", "cached_gains", "setup_state"})
                record = controller["record"]
                if (type(record) is not int or not previous_controller < record <= 0x7fffffff
                        or controller["attached_node"] in attachments):
                    raise RuntimeStateError("Invalid TES4 authored controller identity or order")
                previous_controller = record; attachments.add(controller["attached_node"])
                for field in ("cursor", "setup_state"):
                    if type(value[field]) is not int or not 0 <= value[field] <= 0xffffffff:
                        raise RuntimeStateError("Invalid TES4 authored controller cursor or setup")
                cached = value["cached_gains"]
                if not isinstance(cached, dict) or set(cached) != {"hierarchy", "velocity"}:
                    raise RuntimeStateError("Invalid TES4 authored controller cached gains")
                native_float(cached["hierarchy"]); native_float(cached["velocity"])
                keys = check_collection(value["keys"], "native authored controller keys")
                if len(keys) >= 2 and value["cursor"] >= len(keys):
                    raise RuntimeStateError("Invalid TES4 authored controller cursor")
                previous_key = None
                for key in keys:
                    if not isinstance(key, dict) or set(key) != {"time", "hierarchy_gain", "velocity_gain"}:
                        raise RuntimeStateError("Invalid TES4 authored controller key fields")
                    time = native_float(key["time"]); native_float(key["hierarchy_gain"]); native_float(key["velocity_gain"])
                    if previous_key is not None and previous_key > time:
                        raise RuntimeStateError("Invalid TES4 authored controller key order")
                    previous_key = time
            previous_controller = -1
            for controller in generated:
                value = common_controller(controller, {"attached_node", "target_node", "precedes_blend", "state"},
                    {"timing", "clock", "force_vector", "frame_delta"})
                if type(controller["precedes_blend"]) is not bool or controller["attached_node"] <= previous_controller:
                    raise RuntimeStateError("Invalid TES4 generated controller order or position")
                previous_controller = controller["attached_node"]
                if (native_float(value["timing"]["start_key"]) > native_float(value["timing"]["stop_key"])
                        or native_float(value["frame_delta"]) < 0):
                    raise RuntimeStateError("Invalid TES4 generated controller timing or delta")
                force = value["force_vector"]
                if not isinstance(force, list) or len(force) != 4:
                    raise RuntimeStateError("Invalid TES4 generated controller force lanes")
                for component in force: native_float(component)
    contacts = check_collection(state.get("native_trap_contacts", []), "native trap contact list")
    if version < 86 and contacts:
        raise RuntimeStateError("Trap contacts require version86")
    trap_bodies = {entry["reference"]: {body["record"]: body for body in entry["bodies"]} for entry in animated}
    previous_contact = None
    for contact in contacts:
        if not isinstance(contact, dict) or set(contact) != {"reference", "body_record", "actor"}:
            raise RuntimeStateError("Invalid trap contact shape")
        native_key(contact["reference"]); native_key(contact["actor"])
        record = contact["body_record"]
        if type(record) is not int or not 0 <= record <= 0xffffffff:
            raise RuntimeStateError("Invalid trap contact body identity")
        body = trap_bodies.get(contact["reference"], {}).get(record)
        owner = legacy_refs.get(contact["reference"])
        metadata = owner["custom_state"] if owner else {}
        kind = metadata.get("record_type")
        phantom = (contact["reference"] not in trap_bodies and owner is not None
                   and contact["reference"] != player["reference"] and contact["reference"] not in native_keys
                   and owner["enabled"] and not owner["deleted"]
                   and (kind == (int.from_bytes(b"FLOR", "little") | 0x00800000)
                        or kind == (int.from_bytes(b"ACTI", "little") | 0x00800000)
                        and metadata.get("native.trap.phantom") is True))
        if ((body is None and not phantom) or body is not None and body.get("native_motion") == 7
                or contact["actor"] != player["reference"] and contact["actor"] not in native_keys):
            raise RuntimeStateError("Dangling trap contact owner, actor or movable body")
        order = _trap_contact_order(contact)
        if previous_contact is not None and order <= previous_contact:
            raise RuntimeStateError("Noncanonical trap contact list")
        previous_contact = order

    projectiles = check_collection(state.get("native_magic_projectiles", []), "native magic projectile list")
    next_projectile = state.get("next_magic_projectile", 1)
    if (type(next_projectile) is not int or not 0 < next_projectile <= 0xFFFFFFFFFFFFFFFF
            or (version < 88 and (projectiles or next_projectile != 1))):
        raise RuntimeStateError("Invalid native magic projectile serial or state version")
    previous_projectile = 0
    for projectile in projectiles:
        if not isinstance(projectile, dict) or set(projectile) - ({"target"} if version >= 132 else set()) != {
                "id", "caster", "source", "cell", "effect_code", "magnitude", "position", "velocity",
                "distance", "maximum_distance", "model"}:
            raise RuntimeStateError("Invalid native magic projectile shape")
        if "target" in projectile and (projectile["target"] not in native_keys
                                       or projectile["caster"] in native_keys):
            raise RuntimeStateError("Unknown magic projectile recipient")
        serial = projectile["id"]
        if type(serial) is not int or not previous_projectile < serial < next_projectile:
            raise RuntimeStateError("Noncanonical native magic projectile serials")
        previous_projectile = serial
        for key in ("caster", "source", "cell"):
            native_key(projectile[key])
        codes = (b'SHDG', b'FIDG', b'FRDG', b'FOSP', b'CHRM', b'DGFA', b'OPEN', b'CHML', b'DSPL', b'DGHE', b'DEMO', b'SEFF', b'FOHE')
        if version >= 132:
            codes += (b'REHE',)
        if version >= 134:
            codes += (b'SPEL',)
        if version >= 135:
            codes += (b'STRP',)
        if type(projectile["effect_code"]) is not int or projectile["effect_code"] not in {
                int.from_bytes(code, 'little') for code in codes}:
            raise RuntimeStateError("Unsupported native magic projectile effect")
        placed_damage_source = (projectile["effect_code"] in {
            int.from_bytes(code, 'little') for code in (b'FIDG', b'SHDG', b'DGHE', b'REHE')
        } and projectile["caster"].startswith("content:") and projectile["caster"] in reference_keys)
        composite = projectile["effect_code"] == int.from_bytes(b'SPEL', 'little')
        if composite and (projectile["caster"] != player["reference"] or projectile.get("target", "null") != "null"):
            raise RuntimeStateError("Invalid player spell projectile owner")
        if ((projectile["caster"] not in native_keys and not placed_damage_source)
                or not (projectile["source"].startswith("content:") or (composite
                        and state.get("player_spell_overrides", {}).get(projectile["source"])))
                or not projectile["cell"].startswith("content:")):
            raise RuntimeStateError("Dangling native magic projectile identity")
        if projectile["effect_code"] in (int.from_bytes(b'DGHE', 'little'), int.from_bytes(b'REHE', 'little')) and not placed_damage_source:
            raise RuntimeStateError("Native Damage Health projectile requires a placed caster")
        if (projectile["effect_code"] in {int.from_bytes(code, 'little') for code in (b'OPEN', b'DEMO', b'FOSP')}
                and projectile["caster"] != "dynamic:player:0000000000000001"):
            raise RuntimeStateError("Native Open, Demoralize and Fortify Magicka projectiles require a player caster")
        if (projectile["effect_code"] in {int.from_bytes(b'CHML', 'little'), int.from_bytes(b'DSPL', 'little')}
                and (version < 119 or projectile["caster"] == "dynamic:player:0000000000000001")):
            raise RuntimeStateError("Scripted utility projectiles require a nonplayer caster and schema 119")
        model = projectile["model"]
        if not isinstance(model, str) or not model or '\0' in model:
            raise RuntimeStateError("Invalid native magic projectile model")
        for key in ("position", "velocity"):
            values = projectile[key]
            if not isinstance(values, list) or len(values) != 3:
                raise RuntimeStateError("Invalid magic projectile vector")
            for value in values:
                native_float(value)
        magnitude, distance, maximum = [native_float(projectile[key])
            for key in ("magnitude", "distance", "maximum_distance")]
        if projectile["effect_code"] == int.from_bytes(b'FOHE', 'little') and (
                not projectile["caster"].startswith("content:") or magnitude <= 0):
            raise RuntimeStateError("Invalid Xeddefen Fortify Health projectile")
        if projectile["effect_code"] == int.from_bytes(b'STRP', 'little') and (
                projectile["caster"] != player["reference"] or magnitude != 0
                or projectile.get("target", "null") != "null"):
            raise RuntimeStateError("Invalid Soul Trap staff projectile")
        if projectile["effect_code"] == int.from_bytes(b'SEFF', 'little') and magnitude != 0:
            raise RuntimeStateError("Invalid scripted projectile source, caster, or magnitude")
        if (magnitude < 0 or distance < 0 or maximum <= 0 or distance > maximum
                or not any(value != 0 for value in projectile["velocity"])):
            raise RuntimeStateError("Invalid magic projectile magnitude or flight range")

    arrows = check_collection(state.get("native_arrow_projectiles", []), "native arrow projectile list")
    next_arrow = state.get("next_arrow_projectile", 1)
    if (type(next_arrow) is not int or not 0 < next_arrow <= 0xFFFFFFFFFFFFFFFF
            or (version < 96 and (arrows or next_arrow != 1))):
        raise RuntimeStateError("Native arrow flight requires runtime-state version96")
    previous_arrow = 0
    for arrow in arrows:
        fields = {
                "id", "caster", "bow", "ammunition", "cell", "position", "velocity",
                "damage", "gravity_factor", "distance", "maximum_distance", "model"}
        if version >= 115:
            fields.add("enchanted")
        if version >= 125:
            fields.add("poison")
        if not isinstance(arrow, dict) or set(arrow) != fields or type(arrow.get("enchanted", False)) is not bool:
            raise RuntimeStateError("Invalid native arrow shape")
        ident = arrow["id"]
        if type(ident) is not int or not previous_arrow < ident < next_arrow:
            raise RuntimeStateError("Invalid or noncanonical native arrow serial")
        previous_arrow = ident
        for key in ("caster", "bow", "ammunition", "cell"):
            native_key(arrow[key])
        crafted_bow = (version >= 134 and arrow["enchanted"] and arrow["caster"] == player["reference"]
                       and arrow["bow"].startswith("dynamic:shared-item:"))
        if (arrow["caster"] not in native_keys or not (crafted_bow or arrow["bow"].startswith("content:"))
                or any(not arrow[key].startswith("content:") for key in ("ammunition", "cell"))):
            raise RuntimeStateError("Dangling native arrow identity")
        poison = arrow.get("poison", "null")
        if poison != "null":
            native_key(poison)
            crafted = version >= 134 and poison.startswith("dynamic:shared-item:")
            if not (poison.startswith("content:") or crafted) or arrow["caster"] != player["reference"]:
                raise RuntimeStateError("Invalid native arrow poison identity or caster")
        model = arrow["model"]
        if not isinstance(model, str) or not model or len(model.encode('utf-8')) > 4096 or '\0' in model:
            raise RuntimeStateError("Invalid native arrow model")
        for key in ("position", "velocity"):
            if not isinstance(arrow[key], list) or len(arrow[key]) != 3:
                raise RuntimeStateError("Invalid native arrow vector")
            for value in arrow[key]:
                native_float(value)
        if any(native_float(arrow[key]) < 0 for key in ("damage", "gravity_factor", "distance")) \
                or native_float(arrow["maximum_distance"]) <= 0:
            raise RuntimeStateError("Invalid native arrow scalar")

    casts = check_collection(state.get("native_spell_casts", []), "native spell cast list")
    if version < 87 and casts:
        raise RuntimeStateError("Native spell casts require version87")
    previous_cast = None
    for cast in casts:
        if not isinstance(cast, dict) or set(cast) != {
                "actor", "spell", "animation_group", "cost", "elapsed", "release_time", "duration", "released"}:
            raise RuntimeStateError("Invalid native spell cast shape")
        actor = cast["actor"]
        native_key(actor); native_key(cast["spell"])
        order = tuple(actor.split(":"))
        if previous_cast is not None and order <= previous_cast:
            raise RuntimeStateError("Noncanonical native spell cast owners")
        previous_cast = order
        group = cast["animation_group"]
        crafted = actor == player["reference"] and state.get("player_spell_overrides", {}).get(cast["spell"])
        if (not (cast["spell"].startswith("content:") or crafted) or not isinstance(group, str) or not group or "\0" in group
                or type(cast["released"]) is not bool):
            raise RuntimeStateError("Invalid native spell identity, group or release flag")
        cost, elapsed, release, duration = [native_float(cast[k])
            for k in ("cost", "elapsed", "release_time", "duration")]
        if (min(cost, elapsed) < 0 or not 0 < release < duration or elapsed > duration
                or cast["released"] != (elapsed >= release)):
            raise RuntimeStateError("Inconsistent native spell release ownership")
        life = next((row for row in lives if row["actor"] == actor), None)
        melee = next((row for row in state.get("native_melee_states", []) if row["actor"] == actor), {})
        if (actor not in native_keys or life is None or life["phase"] != 0
                or any(row["actor"] == actor for row in state.get("native_bow_states", []))
                or any(melee.get(k) is not None for k in ("strike", "reaction", "dodge", "passive_sequence"))
                or any((melee.get("first_person") or {}).get(k) is not None
                       for k in ("strike", "reaction", "passive_sequence"))):
            raise RuntimeStateError("Dangling, dead or conflicting native spell caster")

    melee_states = check_collection(state.get("native_melee_states", []), "native melee state list")
    if version < 21 and melee_states:
        raise RuntimeStateError("TES4 melee state requires version 21")
    melee_actors: set[str] = set()
    melee_ids: set[int] = set()
    reaction_actors: set[str] = set()
    native_value_states = {entry["actor"]: entry for entry in native_actors}
    owner_map = {entry["id"]: entry["actor"] for entry in action_owners}
    clock_values = {entry["actor"]: entry["clock"] for entry in state.get("native_animation_clocks", [])}
    def retiring_sequence(sequence, actor):
        fields = {"contact_id", "animation_group", "animation_time", "sequence_timing", "retirement"}
        if not isinstance(sequence, dict) or set(sequence) != fields:
            raise RuntimeStateError("Invalid TES4 retiring melee sequence fields")
        identity = sequence["contact_id"]
        if (type(identity) is not int or not 0 < identity < next_action or identity in seen_actions
                or actor not in clock_actors or native_value_states[actor]["process"] != 1
                or native_float(sequence["animation_time"]) < 0):
            raise RuntimeStateError("Unowned or replaying TES4 retiring melee sequence")
        group = sequence["animation_group"]
        if not isinstance(group, str) or not group or "\0" in group or len(group.encode("utf-8")) > MAX_STRING:
            raise RuntimeStateError("Invalid TES4 retiring melee group")
        timing = sequence["sequence_timing"]
        if (not isinstance(timing, dict)
                or set(timing) != {"easing", "offset", "ease_start", "last_input", "ease_end", "weighted_time", "output_time"}
                or timing["easing"] is not False):
            raise RuntimeStateError("Invalid TES4 retiring sequence timing")
        optional = [timing[k] for k in ("offset", "ease_start", "last_input")]
        if any(v is None for v in optional) and not all(v is None for v in optional):
            raise RuntimeStateError("Partial TES4 retiring sequence initialization")
        for value in optional:
            if value is not None: native_float(value)
        for key in ("ease_end", "weighted_time", "output_time"): native_float(timing[key])
        retirement = sequence["retirement"]
        if (not isinstance(retirement, dict) or set(retirement) != {"duration", "start_clock"}
                or native_float(retirement["duration"]) <= 0):
            raise RuntimeStateError("Invalid TES4 outgoing retirement interval")
        start = retirement["start_clock"]
        if start is not None:
            if timing["offset"] is None:
                raise RuntimeStateError("Uninitialized TES4 retiring sequence with anchored retirement")
            start = native_float(start)
            if start < 0: raise RuntimeStateError("Invalid TES4 outgoing retirement clock")
            native_float(start + native_float(retirement["duration"]))
    def melee_pose(pose, timing, retiring=False):
        if (not isinstance(pose, dict) or set(pose) != {"destination_frame", "tracks"}
                or timing is None or (not retiring and (not timing["easing"]
                    or native_float(timing["ease_end"]) <= (native_float(timing["ease_start"])
                        if timing["ease_start"] is not None else 0)))):
            raise RuntimeStateError("Invalid TES4 captured strike pose transition")
        native_float(pose["destination_frame"])
        bones = set()
        for track in check_collection(pose["tracks"], "captured melee pose tracks"):
            if (not isinstance(track, dict)
                    or set(track) != {"bone", "translation", "rotation", "scale", "priority"}
                    or not isinstance(track["bone"], str) or not track["bone"] or "\0" in track["bone"]
                    or len(track["bone"].encode("utf-8")) > MAX_STRING
                    or type(track["priority"]) is not int or not 0 <= track["priority"] <= 255):
                raise RuntimeStateError("Invalid TES4 captured pose track")
            bone = "".join(chr(ord(c) + 32) if "A" <= c <= "Z" else c for c in track["bone"])
            if bone in bones:
                raise RuntimeStateError("Duplicate TES4 captured pose bone")
            bones.add(bone)
            for key, count in (("translation", 3), ("rotation", 4)):
                if not isinstance(track[key], list) or len(track[key]) != count:
                    raise RuntimeStateError("Invalid TES4 captured pose channel")
                for value in track[key]: native_float(value)
            if not any(native_float(v) != 0 for v in track["rotation"]):
                raise RuntimeStateError("Zero TES4 captured pose quaternion")
            native_float(track["scale"])

    graphs = check_collection(state.get("native_getup_playback", []), "native GetUp playback list")
    if version < 72 and graphs:
        raise RuntimeStateError("Native GetUp playback requires schema72")
    graph_clocks = {entry["actor"]: entry["clock"] for entry in clocks}
    graph_actors: set[str] = set()
    for graph in graphs:
        graph_fields = {"actor", "next_identity", "cached_sequence", "resident_sequence", "action_sequence", "requests", "resources", "sequences"}
        if version >= 73: graph_fields.add("request_selections")
        if version >= 74: graph_fields.add("pending_requests")
        if version >= 75: graph_fields.add("physical_hit")
        if not isinstance(graph, dict) or set(graph) != graph_fields:
            raise RuntimeStateError("Invalid GetUp graph shape")
        actor = graph["actor"]; native_key(actor)
        if actor in graph_actors or actor not in native_keys or actor not in life_keys:
            raise RuntimeStateError("Duplicate or dangling GetUp graph owner")
        graph_actors.add(actor)
        hit = graph.get("physical_hit")
        if hit is not None:
            if (not isinstance(hit, dict) or set(hit) != {"cause", "source_position", "force", "started_hour", "applied"}
                    or type(hit["cause"]) is not int or not 0 < hit["cause"] < next_action
                    or hit["cause"] in seen_actions or type(hit["applied"]) is not bool
                    or not isinstance(hit["source_position"], list) or len(hit["source_position"]) != 3):
                raise RuntimeStateError("Invalid owned physical hit")
            for value in [*hit["source_position"], hit["force"], hit["started_hour"]]: native_float(value)
            values = native_value_states[actor]
            knocked = values.get("process_knocked_state")
            if (not 0 <= native_float(hit["started_hour"]) < 24 or values["process"] != 1 or knocked not in (1, 2, 3, 5, 6)
                    or (not hit["applied"] and knocked != 2) or (hit["applied"] and actor not in ragdoll_actors)):
                raise RuntimeStateError("Physical hit lost its process or body ownership")
        frontier = graph["next_identity"]
        if type(frontier) is not int or not 1 <= frontier < 1 << 64:
            raise RuntimeStateError("Invalid GetUp allocation frontier")
        ids: set[int] = set()
        def identity(value):
            if type(value) is not int or not 0 < value < frontier or value in ids:
                raise RuntimeStateError("Duplicate, null or future GetUp graph identity")
            ids.add(value)
        def reference(value, table):
            if type(value) is not int or not 0 <= value < 1 << 64 or (value and value not in table):
                raise RuntimeStateError("Dangling GetUp sequence reference")
        resources = {}; used_resources = set(); sequences = {}; used_sequences = set()
        def getup_binding(binding, loaded=True):
            for key in (binding["base"], binding["idle"]): native_key(key)
            if binding["base"] != value_bases[actor] or not binding["idle"].startswith("content:"):
                raise RuntimeStateError("Mismatched GetUp graph resource owner")
            for field in ("actor_model", "model"):
                path = binding[field]
                if not isinstance(path, str) or not path or len(path) >= 260 or any(ord(c) == 0 or ord(c) >= 128 for c in path):
                    raise RuntimeStateError("Invalid GetUp graph authored path")
            if not binding["model"].lower().endswith(".kf"):
                raise RuntimeStateError("Invalid GetUp graph KF model")
            if loaded:
                digest = binding["asset_hash"]
                if (not isinstance(digest, str) or len(digest) != 32
                        or any(c not in "0123456789abcdef" for c in digest)):
                    raise RuntimeStateError("Invalid GetUp graph KF identity")
        for resource in check_collection(graph["resources"], "GetUp graph resources"):
            if not isinstance(resource, dict) or set(resource) != {"id", "base", "idle", "actor_model", "model", "asset_hash"}:
                raise RuntimeStateError("Invalid GetUp resource shape")
            identity(resource["id"]); resources[resource["id"]] = resource
            getup_binding(resource)
        clock = graph_clocks.get(actor)
        def finite_optional(value):
            if value is not None: native_float(value)
        for sequence in check_collection(graph["sequences"], "GetUp graph sequences"):
            if not isinstance(sequence, dict) or set(sequence) != {"id", "resource", "managed", "started", "inactive", "timing", "transition_frame", "pose_snapshot", "retirement"}:
                raise RuntimeStateError("Invalid GetUp sequence shape")
            identity(sequence["id"]); sequences[sequence["id"]] = sequence
            if type(sequence["resource"]) is not int or sequence["resource"] not in resources or clock is None:
                raise RuntimeStateError("GetUp sequence lacks resource or clock")
            used_resources.add(sequence["resource"])
            for field in ("managed", "started", "inactive"):
                if type(sequence[field]) is not bool: raise RuntimeStateError("Invalid GetUp sequence boolean")
            timing = sequence["timing"]
            if not isinstance(timing, dict) or set(timing) != {"easing", "offset", "ease_start", "last_input", "ease_end", "weighted_time", "output_time"} or type(timing["easing"]) is not bool:
                raise RuntimeStateError("Invalid GetUp sequence timing")
            for field in ("ease_end", "weighted_time", "output_time"): native_float(timing[field])
            for field in ("offset", "ease_start", "last_input"): finite_optional(timing[field])
            transition = sequence["transition_frame"]; finite_optional(transition)
            retirement = sequence["retirement"]
            if retirement is not None and (not isinstance(retirement, dict) or set(retirement) != {"duration", "start_clock"}):
                raise RuntimeStateError("Invalid GetUp retirement shape")
            optional = [timing[field] for field in ("offset", "ease_start", "last_input")]
            capture = transition is not None and timing["easing"] and optional[0] is not None and optional[1] is None and optional[2] is None
            pending_history = retirement is None or (not sequence["inactive"] and retirement["start_clock"] is None)
            pending_cache = pending_history and ((timing["easing"] and optional[1] is None and (transition is None or optional[0] is not None)) or (not timing["easing"] and optional[0] is None))
            first_output = retirement is None and not timing["easing"] and optional[0] is not None and optional[1] is None and optional[2] is not None
            unanchored = retirement is not None and not sequence["inactive"] and retirement["start_clock"] is None and not timing["easing"] and optional[1] is None
            expired_unupdated = sequence["inactive"] and retirement is not None and retirement["start_clock"] is not None and optional[0] is not None and optional[1] is not None and optional[2] is None
            cancelled_pose = sequence["inactive"] and retirement is None and not timing["easing"] and optional[0] is not None and optional[1] is None
            if (not capture and not pending_cache and not first_output and not unanchored and not expired_unupdated and not cancelled_pose
                    and any(value is None for value in optional) and not all(value is None for value in optional)):
                raise RuntimeStateError("Partial GetUp sequence timing")
            if timing["easing"] and native_float(timing["ease_end"]) <= (native_float(timing["ease_start"]) if timing["ease_start"] is not None else 0.):
                raise RuntimeStateError("Invalid GetUp activation interval")
            if ((transition is not None and not timing["easing"] and retirement is None)
                    or (sequence["inactive"] and (timing["easing"] or transition is not None))):
                raise RuntimeStateError("Invalid GetUp pose or inactive state")
            pose = sequence["pose_snapshot"]
            if (pose is None) != (transition is None):
                raise RuntimeStateError("GetUp pose transition lacks captured pose")
            if pose is not None:
                melee_pose(pose, timing, retiring=retirement is not None)
                if native_float(pose["destination_frame"]) != native_float(transition):
                    raise RuntimeStateError("Mismatched GetUp pose destination")
            if retirement is not None:
                duration = native_float(retirement["duration"]); start = retirement["start_clock"]; finite_optional(start)
                if duration <= 0 or timing["easing"]:
                    raise RuntimeStateError("Invalid GetUp retirement")
                if start is not None:
                    if timing["offset"] is None: raise RuntimeStateError("Anchored GetUp retirement lacks offset")
                    try: stop = struct.unpack("<f", struct.pack("<f", native_float(start) + duration))[0]
                    except (OverflowError, struct.error) as error: raise RuntimeStateError("Invalid GetUp retirement clock") from error
                    if not math.isfinite(stop) or (sequence["inactive"] and native_float(clock) < stop):
                        raise RuntimeStateError("Invalid GetUp retirement clock")
                elif sequence["inactive"]: raise RuntimeStateError("Unanchored inactive GetUp retirement")
            if not sequence["managed"] and not sequence["inactive"]:
                raise RuntimeStateError("Detached GetUp sequence is active")
        pending_requests = {}
        for pending in check_collection(graph.get("pending_requests", []), "pending GetUp requests"):
            if (not isinstance(pending, dict)
                    or set(pending) != {"request", "base", "idle", "actor_model", "model", "load_pending"}):
                raise RuntimeStateError("Invalid pending GetUp request shape")
            request_id = pending["request"]
            if (type(request_id) is not int or not 0 < request_id < frontier
                    or request_id in pending_requests or type(pending["load_pending"]) is not bool):
                raise RuntimeStateError("Invalid or duplicate pending GetUp request")
            pending_requests[request_id] = pending; getup_binding(pending, loaded=False)
        if len(pending_requests) > 4: raise RuntimeStateError("Too many pending GetUp requests")
        requests = graph["requests"]
        if not isinstance(requests, list) or len(requests) != 4:
            raise RuntimeStateError("GetUp requires four fixed request slots")
        for request in requests:
            if request is None: continue
            if not isinstance(request, dict) or set(request) != {"id", "resource", "sequence", "status", "actor_bound"}:
                raise RuntimeStateError("Invalid GetUp request shape")
            identity(request["id"]); reference(request["sequence"], sequences)
            status = request["status"]; bound = request["actor_bound"]; seq = request["sequence"]
            if type(status) is not int or type(bound) is not bool or type(request["resource"]) is not int:
                raise RuntimeStateError("Invalid GetUp request fields")
            if status == 0:
                if version < 74 or request["resource"] or seq or bound or request["id"] not in pending_requests:
                    raise RuntimeStateError("Pending GetUp request lacks its unbound source ownership")
                continue
            if (request["resource"] not in resources or not 1 <= status <= 3
                    or (status == 1 and (seq or bound)) or (status == 2 and (not seq or not bound)) or bool(seq) != bound):
                raise RuntimeStateError("Unsupported GetUp request lifecycle")
            used_resources.add(request["resource"])
            if seq:
                used_sequences.add(seq)
                if sequences[seq]["resource"] != request["resource"]:
                    raise RuntimeStateError("GetUp request and sequence resource differ")
        selections = check_collection(graph.get("request_selections", []), "GetUp request selections")
        if len(selections) > 4: raise RuntimeStateError("Too many GetUp request selections")
        requests_by_id = {request["id"]: request for request in requests if request is not None}
        for request_id in pending_requests:
            if request_id not in requests_by_id or requests_by_id[request_id]["status"] != 0:
                raise RuntimeStateError("Dangling or loaded pending GetUp request")
        seen_selections = set()
        for selection in selections:
            if not isinstance(selection, dict) or set(selection) != {"request", "base", "idle", "actor_model", "model", "asset_hash"}:
                raise RuntimeStateError("Invalid GetUp request selection shape")
            request_id = selection["request"]
            if (type(request_id) is not int or request_id not in requests_by_id or request_id in seen_selections
                    or requests_by_id[request_id]["status"] == 0):
                raise RuntimeStateError("Duplicate or dangling GetUp request selection")
            seen_selections.add(request_id); getup_binding(selection)
            resource = resources[requests_by_id[request_id]["resource"]]
            if (selection["base"] != resource["base"] or selection["asset_hash"] != resource["asset_hash"]
                    or selection["model"].lower() != resource["model"].lower()):
                raise RuntimeStateError("GetUp request selection differs from its loaded resource")
        for field in ("cached_sequence", "resident_sequence", "action_sequence"):
            seq = graph[field]; reference(seq, sequences)
            if seq: used_sequences.add(seq)
        if graph["cached_sequence"] and not sequences[graph["cached_sequence"]]["managed"]:
            raise RuntimeStateError("GetUp cache references detached sequence")
        if graph["resident_sequence"]:
            seq = sequences[graph["resident_sequence"]]
            if not seq["managed"] or seq["inactive"] or seq["retirement"] is not None:
                raise RuntimeStateError("Invalid resident GetUp sequence")
        if len(used_resources) != len(resources) or any(not seq["managed"] and identity not in used_sequences for identity, seq in sequences.items()):
            raise RuntimeStateError("Unowned GetUp graph node")

    def melee_reaction(reaction, actor, strike, clock, require_action):
        fields = {"contact_id", "kind", "animation_group", "animation_time", "started", "sequence_timing", "retirement"}
        if version >= 55: fields.add("inactive")
        if version >= 56: fields.add("pose_snapshot")
        if version < 54 or not isinstance(reaction, dict) or set(reaction) != fields or strike is not None:
            raise RuntimeStateError("Invalid or conflicting TES4 melee reaction")
        identity, kind = reaction["contact_id"], reaction["kind"]
        values = native_value_states[actor]
        if (type(identity) is not int or not 0 < identity < next_action or identity in seen_actions
                or type(kind) is not int or not 0 <= kind <= 2 or actor not in clock_actors
                or values["process"] != 1 or (require_action and values.get("process_action") != (6, 7, 8)[kind])
                or type(reaction["started"]) is not bool or native_float(reaction["animation_time"]) < 0):
            raise RuntimeStateError("Unowned, replaying or mismatched TES4 melee reaction")
        group = reaction["animation_group"]
        if not isinstance(group, str) or not group or "\0" in group or len(group.encode("utf-8")) > MAX_STRING:
            raise RuntimeStateError("Invalid TES4 melee reaction group")
        timing = reaction["sequence_timing"]
        if (not isinstance(timing, dict)
                or set(timing) != {"easing", "offset", "ease_start", "last_input", "ease_end", "weighted_time", "output_time"}
                or type(timing["easing"]) is not bool):
            raise RuntimeStateError("Invalid TES4 reaction sequence timing")
        optional = [timing[k] for k in ("offset", "ease_start", "last_input")]
        fresh_capture = (version >= 56 and reaction.get("pose_snapshot") is not None and timing["easing"]
                         and optional[0] is not None and optional[1] is None and optional[2] is None)
        if not fresh_capture and any(v is None for v in optional) and not all(v is None for v in optional):
            raise RuntimeStateError("Partial TES4 reaction sequence initialization")
        for value in optional:
            if value is not None:
                native_float(value)
        for key in ("ease_end", "weighted_time", "output_time"):
            native_float(timing[key])
        retirement = reaction["retirement"]
        if retirement is not None:
            if (not isinstance(retirement, dict) or set(retirement) != {"duration", "start_clock"}
                    or native_float(retirement["duration"]) <= 0 or timing["easing"] or timing["offset"] is None):
                raise RuntimeStateError("Invalid TES4 reaction retirement")
            start = retirement["start_clock"]
            if start is not None:
                start = native_float(start)
                if start < 0:
                    raise RuntimeStateError("Invalid TES4 reaction retirement clock")
                native_float(start + native_float(retirement["duration"]))
        if version >= 55:
            inactive = reaction["inactive"]
            if type(inactive) is not bool or (inactive and (timing["easing"] or timing["offset"] is None
                    or (retirement is not None and (retirement["start_clock"] is None
                        or clock < native_float(native_float(retirement["start_clock"])
                            + native_float(retirement["duration"])))))):
                raise RuntimeStateError("Invalid or premature inactive TES4 melee reaction")
        if version >= 56 and reaction["pose_snapshot"] is not None:
            pose = reaction["pose_snapshot"]
            if (not isinstance(pose, dict) or set(pose) != {"destination_frame", "tracks"}
                    or not timing["easing"] or retirement is not None or reaction["inactive"]
                    or native_float(timing["ease_end"]) <= (native_float(timing["ease_start"])
                        if timing["ease_start"] is not None else 0)):
                raise RuntimeStateError("Invalid TES4 reaction pose transition")
            melee_pose(pose, timing)
        reaction_actors.add(actor)
    def melee_strike(strike, actor, unique, passive=False, view_clock=None):
        strike_fields = {"id", "kind", "weapon_base", "animation_group", "playback_speed", "animation_time", "contact_committed"}
        if version >= 22:
            strike_fields.add("ordinary_phase")
        if version >= 23:
            strike_fields.add("sequence_timing")
        if version >= 49:
            strike_fields.add("power_phase")
        if version >= 58:
            strike_fields.add("pose_snapshot")
        if version >= 60 and isinstance(strike, dict) and strike.get("kind") == 7:
            strike_fields.update({"retirement", "inactive"})
        if not isinstance(strike, dict) or set(strike) != strike_fields:
            raise RuntimeStateError("Invalid TES4 melee strike")
        if version >= 22 and (type(strike["ordinary_phase"]) is not int or not 0 <= strike["ordinary_phase"] <= 3):
            raise RuntimeStateError("Invalid TES4 ordinary melee phase")
        if version >= 23 and strike["sequence_timing"] is not None:
            timing = strike["sequence_timing"]
            if (actor not in clock_actors or not isinstance(timing, dict)
                    or set(timing) != {"easing", "offset", "ease_start", "last_input", "ease_end", "weighted_time", "output_time"}
                    or type(timing["easing"]) is not bool):
                raise RuntimeStateError("Invalid TES4 melee sequence timing or missing actor clock")
            optional = [timing[k] for k in ("offset", "ease_start", "last_input")]
            fresh_capture = (strike.get("pose_snapshot") is not None and timing["easing"]
                             and optional[0] is not None and optional[1] is None and optional[2] is None)
            if not fresh_capture and any(v is None for v in optional) and not all(v is None for v in optional):
                raise RuntimeStateError("Partial TES4 melee sequence initialization")
            for value in optional:
                if value is not None:
                    native_float(value)
            for key in ("ease_end", "weighted_time", "output_time"):
                native_float(timing[key])
        if version >= 58 and strike["pose_snapshot"] is not None:
            melee_pose(strike["pose_snapshot"], strike["sequence_timing"])
        identity, kind, committed = strike["id"], strike["kind"], strike["contact_committed"]
        if (type(identity) is not int or not 0 < identity < next_action or (unique and identity in melee_ids)
                or type(kind) is not int or not 0 <= kind <= (7 if version >= 60 else 6) or type(committed) is not bool
                or native_float(strike["animation_time"]) < 0 or native_float(strike["playback_speed"]) <= 0):
            raise RuntimeStateError("Invalid or duplicate TES4 melee strike state")
        if version >= 49 and strike["power_phase"] is not None:
            phase = strike["power_phase"]
            if type(phase) is not int or not 0 <= phase <= 2 or kind < 2 or strike["ordinary_phase"] != 0:
                raise RuntimeStateError("Invalid TES4 power melee phase")
        if kind == 7 and (strike.get("power_phase") is None or strike.get("sequence_timing") is None
                          or strike["playback_speed"] != 1):
            raise RuntimeStateError("Invalid TES4 counter protocol or speed")
        if kind == 7:
            span, inactive = strike["retirement"], strike["inactive"]
            timing = strike["sequence_timing"]
            if (type(inactive) is not bool or (strike["power_phase"] == 2) != (span is not None or inactive)
                    or ((span is not None or inactive) and (timing["offset"] is None or timing["easing"]
                        or strike["pose_snapshot"] is not None)) or (passive and (span is not None or inactive))):
                raise RuntimeStateError("Invalid TES4 counter retirement ownership")
            if span is not None:
                if (not isinstance(span, dict) or set(span) != {"duration", "start_clock"}
                        or native_float(span["duration"]) <= 0):
                    raise RuntimeStateError("Invalid TES4 counter retirement")
                start = span["start_clock"]
                if start is not None:
                    if native_float(start) < 0:
                        raise RuntimeStateError("Invalid TES4 counter retirement clock")
                    native_float(native_float(start) + native_float(span["duration"]))
                clock = clock_values.get(actor, 0) if view_clock is None else view_clock
                if inactive and (start is None or clock < native_float(native_float(start) + native_float(span["duration"]))):
                    raise RuntimeStateError("Premature TES4 counter deactivation")
        group = strike["animation_group"]
        if not isinstance(group, str) or not group or "\0" in group or len(group.encode("utf-8")) > MAX_STRING:
            raise RuntimeStateError("Invalid TES4 melee animation group")
        if strike["weapon_base"] != "null":
            native_key(strike["weapon_base"])
        if (identity in seen_actions if passive else
                (committed and identity in seen_actions) or (not committed and owner_map.get(identity) != actor)):
            raise RuntimeStateError("Replaying or unowned TES4 melee action")
        if kind == 7 and unique and (native_value_states[actor]["process"] != 1
                                     or native_value_states[actor]["process_action"] != (6 if committed else 2)):
            raise RuntimeStateError("Mismatched TES4 counter action")
        if unique: melee_ids.add(identity)

    def passive_sequence(sequence, actor, clock, strike, reaction):
        if sequence is None:
            return
        if (version < 59 or not isinstance(sequence, dict) or set(sequence) not in ({"strike"}, {"reaction"})
                or strike is not None or (reaction is not None and reaction["kind"] != 2)
                or actor not in clock_actors or native_value_states[actor]["process"] != 1):
            raise RuntimeStateError("Invalid or conflicting TES4 passive slot3 sequence")
        if "strike" in sequence:
            melee_strike(sequence["strike"], actor, False, passive=True, view_clock=clock)
            if sequence["strike"]["sequence_timing"] is None:
                raise RuntimeStateError("Passive TES4 strike requires native timing")
        else:
            value = sequence["reaction"]
            melee_reaction(value, actor, None, clock, False)
            if value["kind"] == 2:
                raise RuntimeStateError("Passive TES4 slot3 cannot contain Stagger slot0")
        reaction_actors.add(actor)

    def held_blocks(sequences, actor, clock, legacy_retiring):
        groups = set()
        residents = 0
        def canonical(group):
            return "".join(chr(ord(c) + 32) if "A" <= c <= "Z" else c for c in group)
        for sequence in check_collection(sequences, "held-block cache"):
            fields = {"animation_group", "animation_time", "sequence_timing", "retirement", "inactive", "pose_snapshot"}
            if (version < 61 or not isinstance(sequence, dict) or set(sequence) != fields
                    or actor not in clock_actors or native_value_states[actor]["process"] != 1):
                raise RuntimeStateError("Unowned or unsupported TES4 held-block cache")
            group = sequence["animation_group"]
            if (not isinstance(group, str) or not group or "\0" in group
                    or len(group.encode("utf-8")) > MAX_STRING or canonical(group) in groups
                    or native_float(sequence["animation_time"]) < 0):
                raise RuntimeStateError("Invalid or duplicated TES4 held-block resource")
            groups.add(canonical(group))
            timing = sequence["sequence_timing"]
            if (not isinstance(timing, dict) or set(timing) != {
                    "easing", "offset", "ease_start", "last_input", "ease_end", "weighted_time", "output_time"}
                    or type(timing["easing"]) is not bool):
                raise RuntimeStateError("Invalid TES4 held-block timing")
            optional = [timing[k] for k in ("offset", "ease_start", "last_input")]
            pose = sequence["pose_snapshot"]
            fresh = (pose is not None and timing["easing"] and optional[0] is not None
                     and optional[1] is None and optional[2] is None)
            span = sequence["retirement"]
            pending_history = (span is None or (sequence["inactive"] is False
                and isinstance(span, dict) and span.get("start_clock") is None))
            expired_unupdated = (sequence["inactive"] is True and isinstance(span, dict)
                and span.get("start_clock") is not None and optional[0] is not None
                and optional[1] is not None and optional[2] is None)
            unanchored_retirement = (sequence["inactive"] is False and isinstance(span, dict)
                and span.get("start_clock") is None and not timing["easing"] and optional[1] is None)
            cancelled_pose = (sequence["inactive"] is True and span is None and not timing["easing"]
                and optional[0] is not None and optional[1] is None)
            pending = (pending_history and (
                (timing["easing"] and optional[1] is None and (pose is None or optional[0] is not None))
                or (not timing["easing"] and optional[0] is None)))
            if not fresh and not pending and not expired_unupdated and not unanchored_retirement and not cancelled_pose and any(v is None for v in optional) and not all(v is None for v in optional):
                raise RuntimeStateError("Partial TES4 held-block timing")
            for value in optional:
                if value is not None: native_float(value)
            for key in ("ease_end", "weighted_time", "output_time"): native_float(timing[key])
            if timing["easing"] and native_float(timing["ease_end"]) <= (
                    native_float(timing["ease_start"]) if timing["ease_start"] is not None else 0):
                raise RuntimeStateError("Invalid TES4 held-block activation interval")
            span = sequence["retirement"]
            inactive = sequence["inactive"]
            if type(inactive) is not bool or (inactive and timing["easing"]):
                raise RuntimeStateError("Invalid TES4 held-block inactive state")
            if span is not None:
                if (not isinstance(span, dict) or set(span) != {"duration", "start_clock"}
                        or native_float(span["duration"]) <= 0 or timing["easing"]
                        or (span["start_clock"] is not None and timing["offset"] is None)):
                    raise RuntimeStateError("Invalid TES4 held-block retirement")
                start = span["start_clock"]
                if start is None:
                    if inactive: raise RuntimeStateError("Unanchored inactive TES4 held block")
                else:
                    start = native_float(start)
                    end = native_float(start + native_float(span["duration"]))
                    if start < 0 or start > clock or (inactive and clock < end):
                        raise RuntimeStateError("Invalid TES4 held-block retirement clock")
            if pose is not None:
                if inactive or (not timing["easing"] and span is None):
                    raise RuntimeStateError("Invalid TES4 held-block pose transition")
                melee_pose(pose, timing, retiring=span is not None)
            if not inactive and span is None: residents += 1
        if residents > 1 or any(canonical(x["animation_group"]) in groups for x in legacy_retiring):
            raise RuntimeStateError("Conflicting TES4 held-block cache history")

    for entry in melee_states:
        fields = {"actor", "input", "strike"}
        if version >= 28:
            fields.add("ai_intent")
        if version >= 54:
            fields.add("reaction")
        if version >= 55:
            fields.add("retiring_sequences")
        if version >= 57:
            fields.add("first_person")
        if version >= 59:
            fields.add("passive_sequence")
        if version >= 61:
            fields.add("held_blocks")
        if version >= 77 and "dodge" in entry:
            fields.add("dodge")
        if not isinstance(entry, dict) or set(entry) != fields:
            raise RuntimeStateError("Invalid TES4 melee state")
        actor = entry["actor"]
        native_key(actor)
        if actor in melee_actors or actor not in native_keys or phases.get(actor) != 0:
            raise RuntimeStateError("Duplicate, dangling or incapacitated TES4 melee owner")
        melee_actors.add(actor)
        if "dodge" in entry:
            dodge = entry['dodge']
            values = native_value_states[actor]
            if (not isinstance(dodge, dict) or set(dodge) != {'action','group','body','first_person'}
                    or type(dodge['action']) is not int or not 0 < dodge['action'] < state['physical_actions']['next']
                    or dodge['action'] in melee_ids or dodge['action'] in actions['pending']
                    or actor not in clock_values or (dodge['first_person'] is not None and not entry.get('first_person'))
                    or type(dodge['group']) is not int or not 11 <= dodge['group'] <= 14
                    or values['owner'] != 0 or values['process'] != 1
                    or values['process_action'] != 9 or values['process_knocked_state'] != 0):
                raise RuntimeStateError('Invalid TES4 blocking dodge owner')
            melee_ids.add(dodge['action'])
            names = ['dodgeforward','dodgeback','dodgeleft','dodgeright']
            for view in [dodge['body']] + ([dodge['first_person']] if dodge['first_person'] is not None else []):
                if not isinstance(view, dict) or set(view) != {'group','time','begin','end','rate'}:
                    raise RuntimeStateError('Invalid TES4 blocking dodge view')
                time,begin,end,rate = [native_float(view[k]) for k in ['time','begin','end','rate']]
                if (view['group'] != names[dodge['group']-11] or not 0 <= begin <= time <= end
                        or end <= begin or rate <= 0):
                    raise RuntimeStateError('Invalid TES4 blocking dodge time or group')
            for view in [entry] + ([entry['first_person']] if entry.get('first_person') else []):
                if (view.get('strike') or view.get('reaction') or view.get('passive_sequence')
                        or any(not v['inactive'] and v['retirement'] is None for v in view.get('held_blocks',[]))):
                    raise RuntimeStateError('Conflicting TES4 dodge/action ownership')
        intent = entry.get("ai_intent")
        if intent is not None:
            if not isinstance(intent, dict) or set(intent) != {"target", "style"}:
                raise RuntimeStateError("Invalid TES4 melee AI intent")
            target, style = intent["target"], intent["style"]
            native_key(target)
            if style != "null":
                native_key(style)
            if (actor == state["player"]["reference"] or target == actor
                    or target not in native_keys or phases.get(target) != 0
                    or tuple(sorted((actor, target))) not in seen_engagements):
                raise RuntimeStateError("Dangling or invalid TES4 melee AI target")
        control = entry["input"]
        control_fields = {"held_seconds", "input_held", "prefer_left", "queued"}
        if version >= 76:
            control_fields.add("require_release")
        if not isinstance(control, dict) or set(control) != control_fields:
            raise RuntimeStateError("Invalid TES4 melee input")
        if (native_float(control["held_seconds"]) < 0 or type(control["input_held"]) is not bool
                or type(control["prefer_left"]) is not bool or type(control["queued"]) is not int
                or not 0 <= control["queued"] <= 2):
            raise RuntimeStateError("Invalid TES4 melee input state")
        if version >= 76:
            required = control["require_release"]
            if type(required) is not bool:
                raise RuntimeStateError("Invalid TES4 release-required melee input")
            if required:
                views = (entry["strike"], (entry.get("first_person") or {}).get("strike"))
                use_strike = any(strike is not None and
                                 (not isinstance(strike, dict) or strike.get("kind") != 7) for strike in views)
                if not control["input_held"] or control["held_seconds"] != 0 or control["queued"] != 0 or use_strike:
                    raise RuntimeStateError("Invalid TES4 release-required melee input")
        strike = entry["strike"]
        reaction = entry.get("reaction")
        if reaction is not None:
            melee_reaction(reaction, actor, strike, clock_values.get(actor, 0.), True)
        if version >= 59:
            passive_sequence(entry["passive_sequence"], actor, clock_values.get(actor, 0.), strike, reaction)
        if version >= 61:
            held_blocks(entry["held_blocks"], actor, clock_values.get(actor, 0.), entry["retiring_sequences"])
        first_person = entry.get("first_person")
        if first_person is not None:
            if (version < 57 or actor != state["player"]["reference"]
                    or not isinstance(first_person, dict) or set(first_person) != (
                        {"clock", "reaction", "strike", "retiring_sequences", "passive_sequence", "held_blocks"} if version >= 61
                        else {"clock", "reaction", "strike", "retiring_sequences", "passive_sequence"} if version >= 59
                        else {"clock", "reaction", "strike", "retiring_sequences"} if version >= 58 else {"clock", "reaction"})
                    or actor not in clock_actors or native_value_states[actor]["owner"] != 0
                    or native_value_states[actor]["process"] != 1):
                raise RuntimeStateError("Unowned or unsupported TES4 first-person melee state")
            clock = native_float(first_person["clock"])
            if clock < 0:
                raise RuntimeStateError("Invalid TES4 first-person melee clock")
            if version >= 61:
                held_blocks(first_person["held_blocks"], actor, clock, first_person["retiring_sequences"])
            mirror = first_person["reaction"]
            if version >= 59:
                passive_sequence(first_person["passive_sequence"], actor, clock,
                    first_person.get("strike"), mirror)
            if version >= 58:
                for sequence in check_collection(first_person["retiring_sequences"], "first-person retiring sequences"):
                    retiring_sequence(sequence, actor)
            first_strike = first_person.get("strike")
            if first_strike is not None:
                melee_strike(first_strike, actor, False, view_clock=first_person["clock"])
                if first_strike["sequence_timing"] is None or mirror is not None:
                    raise RuntimeStateError("Invalid TES4 first-person strike ownership")
                if strike is None:
                    if not first_strike["contact_committed"] or first_strike["id"] in seen_actions:
                        raise RuntimeStateError("Replaying TES4 first-person strike without body")
                elif any(first_strike[k] != strike.get(k) for k in
                         ("id", "kind", "weapon_base", "playback_speed", "contact_committed")):
                    raise RuntimeStateError("Mismatched TES4 first-person strike identity")
            if mirror is not None:
                melee_reaction(mirror, actor, strike, clock, False)
                if reaction is not None and any(mirror[k] != reaction[k] for k in ("contact_id", "kind")):
                    raise RuntimeStateError("Mismatched TES4 body and first-person reaction causes")
        if version >= 55:
            for sequence in check_collection(entry["retiring_sequences"], "retiring melee sequences"):
                retiring_sequence(sequence, actor)
        if strike is None:
            continue
        melee_strike(strike, actor, True)
    bows = check_collection(state.get("native_bow_states", []), "native bow state list")
    if version < 38 and bows:
        raise RuntimeStateError("TES4 owned bow playback requires version38")
    bow_actors = set()
    strike_actors = {entry["actor"] for entry in melee_states if entry["strike"] is not None
                    or (entry.get("first_person") or {}).get("strike") is not None} | reaction_actors
    for bow in bows:
        fields = {"actor", "id", "bow_base", "ammo_base", "animation_group",
                  "playback_rate", "phase", "sequence_offset", "key_times", "action", "release_committed"}
        if version >= 39:
            fields.add("player_hold_latched")
        if not isinstance(bow, dict) or set(bow) != fields:
            raise RuntimeStateError("Invalid TES4 bow state")
        actor, identity = bow["actor"], bow["id"]
        if version >= 39 and (type(bow["player_hold_latched"]) is not bool
                or (bow["player_hold_latched"] and actor != state["player"]["reference"])):
            raise RuntimeStateError("Invalid native Player bow hold latch ownership")
        for field in ("actor", "bow_base", "ammo_base"):
            native_key(bow[field])
        phase, action, committed = bow["phase"], bow["action"], bow["release_committed"]
        if (actor in bow_actors or actor not in native_keys or phases.get(actor) != 0
                or actor not in clock_actors or actor in strike_actors
                or type(identity) is not int or not 0 < identity < next_action or identity in melee_ids
                or type(phase) is not int or not 0 <= phase <= 4
                or type(action) is not int or type(committed) is not bool):
            raise RuntimeStateError("Invalid TES4 bow owner, identity or phase")
        if (committed and (action != 3 or phase < 3 or identity in seen_actions)
                or not committed and (owner_map.get(identity) != actor
                    or (action == 4 and phase > 1)
                    or (action != 4 and (action != 5 or not 1 <= phase <= 3)))):
            raise RuntimeStateError("Incoherent or replaying TES4 bow action")
        group = bow["animation_group"]
        if not isinstance(group, str) or not group or "\0" in group or len(group.encode("utf-8")) > MAX_STRING:
            raise RuntimeStateError("Invalid TES4 bow animation group")
        native_float(bow["playback_rate"]); native_float(bow["sequence_offset"])
        times = bow["key_times"]
        if not isinstance(times, list) or len(times) != 5:
            raise RuntimeStateError("Invalid TES4 bow key sequence")
        times = [native_float(time) for time in times]
        if times[0] < 0 or any(a > b for a, b in zip(times, times[1:])) or times[-1] <= times[0]:
            raise RuntimeStateError("Invalid TES4 supported bow key order")
        bow_actors.add(actor); melee_ids.add(identity)
    previous = 0
    for event in death_events:
        if not isinstance(event, dict):
            raise RuntimeStateError("Invalid TES4 pending death event")
        identity, actor = event.get("id"), event.get("actor")
        if type(identity) is not int or not previous < identity < next_death or actor not in life_keys:
            raise RuntimeStateError("Invalid TES4 pending death event identity, order or reference")
        life_source(event.get("killer"))
        if "soul_trapped" in event and (event["soul_trapped"] is not True
                or version < 135 or actor == player["reference"]):
            raise RuntimeStateError("Invalid pending soul trap")
        previous = identity

    inventory_script_owners = set()
    inventories = [state["player"].get("inventory", [])] + [row.get("inventory", []) for row in state.get("references", [])]
    inventories += [ability.get("displaced_inventory", []) for row in state.get("native_bound_abilities", []) for ability in row.get("abilities", [])]
    for inventory in inventories:
        for item in inventory:
            owner = item.get("script_owner")
            if owner is not None:
                if owner in inventory_script_owners or int(owner.split(":")[-1], 16) >= state["next_dynamic_serial"]:
                    raise RuntimeStateError("Duplicate or unallocated inventory script identity")
                inventory_script_owners.add(owner)
    scripts = check_collection(state.get("script_instances", []), "script instance list")
    quests = check_collection(state.get("quests", []), "quest list")
    if version < 2 and (state.get("script_event_sequence", 0) != 0 or scripts or quests):
        raise RuntimeStateError("TES4 runtime-state version 1 cannot contain ObScript state")
    script_keys: set[tuple[str, str]] = set()
    for script in scripts:
        identity = (str(script.get("unit", "")), str(script.get("context", "null")))
        if identity[1].startswith("dynamic:inventory-script:") and identity[1] not in inventory_script_owners:
            raise RuntimeStateError("Dangling inventory script instance")
        if not identity[0] or identity[1] == "null" or identity in script_keys:
            raise RuntimeStateError("Invalid or duplicate TES4 runtime-state script instance")
        script_keys.add(identity)
        locals_ = script.get("locals", [])
        if not isinstance(locals_, list) or len(locals_) > MAX_COLLECTION:
            raise RuntimeStateError("TES4 runtime-state script local list exceeds the size limit")
        for value in locals_:
            _write_script_value(_Writer(), value)
        if "timed_effect" in script:
            effect = script["timed_effect"]
            if (version < 126 or (identity[1] != state["player"]["reference"] and identity[1] not in reference_keys)
                    or not isinstance(effect, dict) or set(effect) - ({"caster"} if version >= 132 else set()) != {"source", "remaining_seconds"}
                    or ("caster" in effect and effect["caster"] != state["player"]["reference"] and effect["caster"] not in reference_keys)
                    or not _canonical_content_key(effect["source"])
                    or type(effect["remaining_seconds"]) not in (int, float)
                    or not math.isfinite(effect["remaining_seconds"]) or effect["remaining_seconds"] < 0):
                raise RuntimeStateError("Invalid timed TES4 script effect")
    quest_keys: set[str] = set()
    for quest in quests:
        key = str(quest.get("quest", "null"))
        if key == "null" or key in quest_keys:
            raise RuntimeStateError("Invalid or duplicate TES4 runtime-state quest")
        quest_keys.add(key)
        complete = quest.get("completed", False)
        if type(complete) is not bool or (version < 122 and complete):
            raise RuntimeStateError("Invalid TES4 runtime-state quest completion flag")
        completed = quest.get("completed_stages", [])
        try:
            if not isinstance(completed, list):
                raise ValueError
            # encode_payload canonicalizes this list, while decode_payload
            # rejects a non-canonical wire representation just like C++.
            stages = {int(value) for value in completed}
        except (TypeError, ValueError, OverflowError) as error:
            raise RuntimeStateError("Invalid TES4 runtime-state quest stages") from error
        journal = quest.get("journal", [])
        if not isinstance(journal, list) or len(journal) > MAX_COLLECTION or (version < 107 and journal):
            raise RuntimeStateError("Invalid TES4 runtime-state quest journal")
        for update in journal:
            if not isinstance(update, dict) or set(update) != {"stage", "entries", "unresolved"}:
                raise RuntimeStateError("Invalid TES4 runtime-state quest journal update")
            entries = update["entries"]
            if (type(update["stage"]) is not int or update["stage"] not in stages
                    or type(update["unresolved"]) is not bool
                    or not isinstance(entries, list) or len(entries) > MAX_COLLECTION
                    or any(type(entry) is not int or not 0 <= entry <= 0xFFFFFFFF for entry in entries)
                    or entries != sorted(set(entries))):
                raise RuntimeStateError("Invalid TES4 runtime-state quest journal update")

    if version >= 5:
        try:
            if int(state.get("ai_rng_state", 0)) == 0:
                raise RuntimeStateError("TES4 runtime-state AI RNG state must be non-zero")
        except (TypeError, ValueError, OverflowError) as error:
            raise RuntimeStateError("Invalid TES4 runtime-state AI RNG state") from error
        _validate_ai(state)


def _write_actor_ai(writer: _Writer, actor: dict[str, Any], version: int) -> None:
    for key in (
        "actor", "base", "package", "script_package", "target", "target_base", "cell", "pathgrid", "door",
        "destination_cell", "last_valid_cell", "action_item", "last_transition_door", "companion_group",
        "companion_side_with", "mount", "rider",
    ):
        writer.string(str(actor.get(key, "null")))
    schedule_window = actor.get("schedule_window")
    if schedule_window is None:
        writer.pack("<B", 0)
    else:
        writer.pack("<B", 1)
        _write_calendar(writer, schedule_window["start"])
        _write_calendar(writer, schedule_window["end"])
        duration = float(schedule_window.get("duration_hours", 0.0))
        if not math.isfinite(duration) or duration < 0.0:
            raise RuntimeStateError("Invalid TES4 runtime-state actor schedule window")
        writer.pack("<d", duration)
    condition_result = int(actor.get("condition_result", 0))
    if not 0 <= condition_result <= 3:
        raise RuntimeStateError("Invalid TES4 runtime-state actor condition result")
    writer.pack("<B", condition_result)
    _write_position(writer, actor.get("destination_position", [0.0] * 6))
    _write_position(writer, actor.get("last_valid_position", [0.0] * 6))
    writer.pack("<B", int(actor.get("source", 0)))
    writer.pack("<B", int(actor.get("package_type", 255)))
    writer.pack("<H", int(actor.get("procedure", 0)))
    writer.pack("<B", int(actor.get("phase", 0)))
    writer.pack("<B", int(actor.get("tier", 0)))
    writer.pack("<B", int(actor.get("boundary", 0)))
    writer.pack("<I", int(actor.get("list_index", 0)))
    writer.pack("<I", int(actor.get("path_node", 0)))
    writer.pack("<I", int(actor.get("repath_attempts", 0)))
    writer.pack("<i", int(actor.get("formation_index", -1)))
    writer.pack("<Q", int(actor.get("selection_generation", 0)))
    writer.pack("<Q", int(actor.get("route_generation", 0)))
    writer.pack("<Q", int(actor.get("transition_generation", 0)))
    for key in (
        "action_timer", "duration_remaining", "no_progress_seconds", "door_cooldown", "low_process_timer",
        "next_low_process_tick",
    ):
        value = float(actor.get(key, 0.0))
        if not math.isfinite(value) or value < 0.0:
            raise RuntimeStateError("Invalid TES4 actor AI timer")
        writer.pack("<f", value)
    writer.pack("<B", int(bool(actor.get("restrained", False))))
    writer.pack("<B", int(bool(actor.get("action_reserved", False))))
    writer.pack("<B", int(bool(actor.get("has_destination", False))))
    if version >= 7:
        writer.pack("<B", int(bool(actor.get("door_animation_started", False))))
    writer.string(str(actor.get("interruption_reason", "")))


def _weapon_poison_key(value, version):
    if _canonical_content_key(value):
        return version >= 104
    try:
        kind, namespace, serial = _global_identity(value)
        return (version >= 105 and kind == "dynamic" and namespace == "shared-item"
                and serial > 0 and value == f"dynamic:shared-item:{serial:016x}")
    except RuntimeStateError:
        return False


def _generated_magic_source(value):
    try:
        kind, namespace, serial = _global_identity(value)
        return (kind == "dynamic" and namespace == "shared-item" and serial > 0
                and value == f"dynamic:shared-item:{serial:016x}")
    except RuntimeStateError:
        return False


def _canonical_content_key(value):
    try:
        kind, namespace, serial = _global_identity(value)
        return kind == "content" and value == f"content:{namespace}:{serial:06x}"
    except RuntimeStateError:
        return False


def _validate_bound_abilities(state):
    version = state.get("schema_version", 1)
    owners = state.get("native_bound_abilities", [])
    if not isinstance(owners, list) or len(owners) > MAX_COLLECTION or (version < 83 and owners):
        raise RuntimeStateError("Invalid or unsupported bound ability ownership")
    player = state.get("player", {})
    player_key = player.get("reference")
    inventory = {player_key: player.get("inventory", [])}
    for reference in state.get("references", []):
        items = reference.get("inventory", [])
        if reference["key"] != player_key:
            inventory[reference["key"]] = items
        elif any(item.get("bound_source") is not None for item in items):
            raise RuntimeStateError("Bound player items must be in the player inventory")
    by_actor = {}
    for owner in owners:
        if not isinstance(owner, dict): raise RuntimeStateError("Invalid bound ability owner")
        actor = owner.get("actor")
        abilities = owner.get("abilities")
        if actor in by_actor or actor not in inventory or not isinstance(abilities, list) or not abilities:
            raise RuntimeStateError("Invalid or duplicate bound ability owner")
        spells = set()
        for ability in abilities:
            if not isinstance(ability, dict): raise RuntimeStateError("Invalid bound ability entry")
            spell = ability.get("spell")
            if not _canonical_content_key(spell) or spell in spells:
                raise RuntimeStateError("Invalid or duplicate bound ability spell")
            spells.add(spell)
            displaced = ability.get("displaced_inventory", [])
            remaining = ability.get("remaining_seconds", 0)
            if not math.isfinite(remaining) or remaining < 0 or (remaining and (
                    version < 111 or actor != state["player"]["reference"])):
                raise RuntimeStateError("Invalid bound spell timer")
            if not isinstance(displaced, list) or len(displaced) > MAX_COLLECTION or any(not isinstance(i, dict) for i in displaced):
                raise RuntimeStateError("Invalid displaced bound equipment list")
            _validate_inventory(displaced, version, False)
            if any(item.get("bound_source") is not None or item.get("count") != 1
                   or not item.get("equipped_slots") for item in displaced):
                raise RuntimeStateError("Invalid displaced bound equipment instance")
        by_actor[actor] = spells
    for actor, items in inventory.items():
        sources = set()
        for item in items:
            source = item.get("bound_source")
            if source is None: continue
            pair = source["spell"], source["effect_index"]
            if source["spell"] not in by_actor.get(actor, set()) or pair in sources:
                raise RuntimeStateError("Orphan or duplicate bound item instance")
            sources.add(pair)
        if any(not any(source[0] == spell for source in sources) for spell in by_actor.get(actor, set())):
            raise RuntimeStateError("Bound ability has no owned inventory instance")


def _validate_soul_level(item: dict[str, Any], version: int) -> None:
    level = item.get("soul_level", 0)
    if type(level) is not int or not 0 <= level <= 5 or (level and (
            version < 135 or item.get("weapon_poison") is not None or item.get("bound_source") is not None)):
        raise RuntimeStateError("Invalid captured soul level")


def _validate_inventory(value: list[dict[str, Any]], version: int, actor: bool) -> None:
    occupied_slots = 0
    occupied_hotkeys = 0
    metadata = {
        "condition", "charge", "equipped_slots", "hotkey", "owner", "remaining_usage_time"
    }
    for item in value:
        _validate_ownership_extras(item, version)
        _validate_soul_level(item, version)
        if "negative_count" in item and (version < 109 or item["negative_count"] is not True
                or not 0 < item.get("count", 0) <= 0x7fffffff):
            raise RuntimeStateError("Invalid signed native inventory stack")
        poison = item.get("weapon_poison")
        if poison is not None and (not _weapon_poison_key(poison, version)
                or item.get("count") != 1 or item.get("bound_source") is not None):
            raise RuntimeStateError("Invalid native weapon coating")
        owner = item.get("script_owner")
        if owner is not None:
            parts = owner.split(":") if isinstance(owner, str) else []
            if (version < 97 or len(parts) != 3 or parts[:2] != ["dynamic", "inventory-script"]
                    or len(parts[2]) != 16 or any(c not in "0123456789abcdef" for c in parts[2])
                    or int(parts[2], 16) == 0 or item.get("count") != 1):
                raise RuntimeStateError("Invalid inventory script identity")
        source = item.get("bound_source")
        if source is not None and (version < 83 or not isinstance(source, dict)
                or not _canonical_content_key(source.get("spell"))
                or type(source.get("effect_index")) is not int or not 0 <= source["effect_index"] <= 0xffffffff
                or item.get("count") != 1 or item.get("hotkey", -1) != -1):
            raise RuntimeStateError("Invalid or unsupported native bound item source")
        scale = item.get("extra_scale")
        if scale is not None and (version < 48 or type(scale) not in (int, float)
                or abs(scale) > 3.4028234663852886e38 or not math.isfinite(scale)):
            raise RuntimeStateError("Invalid or unsupported native inventory scale")
        count = int(item.get("count", 0))
        if str(item.get("base", "null")) == "null" or count == 0 or (version >= 4 and count < 0):
            raise RuntimeStateError("Invalid TES4 runtime-state inventory entry")
        if version < 4:
            if metadata.intersection(item):
                raise RuntimeStateError("TES4 runtime-state version 1/2/3 cannot contain M13 item state")
            continue
        condition = float(item.get("condition", -1))
        charge = float(item.get("charge", -1.0))
        usage = float(item.get("remaining_usage_time", -1.0))
        slots = int(item.get("equipped_slots", 0))
        hotkey = int(item.get("hotkey", -1))
        if (not math.isfinite(condition) or condition > 3.4028234663852886e38
                or isinstance(item.get("condition"), bool) or (condition < 0 and condition != -1)
                or (version < 24 and (condition != math.trunc(condition) or condition > 2147483647
                                    or (condition == 0 and math.copysign(1., condition) < 0)))
                or not math.isfinite(charge) or charge < -1.0
                or not math.isfinite(usage) or usage < -1.0 or slots & ~0x7FFFF
                or hotkey < -1 or hotkey > 7):
            raise RuntimeStateError("Invalid TES4 runtime-state inventory metadata")
        if not actor and hotkey != -1:
            raise RuntimeStateError("TES4 reference inventory cannot contain player hotkeys")
        if occupied_slots & slots:
            raise RuntimeStateError("Conflicting TES4 runtime-state equipped slots")
        occupied_slots |= slots
        if hotkey >= 0:
            bit = 1 << hotkey
            if occupied_hotkeys & bit:
                raise RuntimeStateError("Duplicate TES4 runtime-state inventory hotkey")
            occupied_hotkeys |= bit


def _upgrade_inventory(value: list[dict[str, Any]]) -> None:
    """Materialize the v4 item fields when promoting an older save state."""

    for item in value:
        item.setdefault("condition", -1)
        item.setdefault("charge", -1.0)
        item.setdefault("equipped_slots", 0)
        item.setdefault("hotkey", -1)
        item.setdefault("owner", "null")
        item.setdefault("remaining_usage_time", -1.0)
        item.setdefault("ownership_rank", None)
        item.setdefault("ownership_global", "null")
        item.setdefault("extra_scale", None)
        item.setdefault("bound_source", None)


def decode_payload(payload: bytes) -> dict[str, Any]:
    reader = _Reader(payload)
    if reader.take(len(MAGIC)) != MAGIC:
        raise RuntimeStateError("Invalid TES4 runtime-state magic")
    version = reader.unpack("<I")
    profile = reader.unpack("<B")
    if version not in SUPPORTED_VERSIONS:
        raise RuntimeStateError(f"Unsupported TES4 runtime-state version {version}")
    if profile != 2:
        raise RuntimeStateError("TES4 runtime state requires the Oblivion game profile")
    result: dict[str, Any] = {
        "schema_version": version,
        "profile": "oblivion",
        "next_dynamic_serial": reader.unpack("<Q"),
        "content": [],
    }
    for _ in range(reader.count()):
        result["content"].append({"plugin": reader.string(), "fingerprint": reader.string()})
    result["clock"] = {
        "year": reader.unpack("<i"),
        "month": reader.unpack("<i"),
        "day": reader.unpack("<i"),
        "hour": reader.unpack("<d"),
        "time_scale": reader.unpack("<d"),
    }
    player: dict[str, Any] = {
        "reference": reader.string(),
        "cell": reader.string(),
        "position": _position(reader),
        "actor_values": {},
    }
    for _ in range(reader.count()):
        name = reader.string()
        if name in player["actor_values"]:
            raise RuntimeStateError(f"Duplicate TES4 actor value {name}")
        player["actor_values"][name] = reader.unpack("<d")
    player["inventory"] = _inventory(reader, version)
    if version >= 3:
        player["name"] = reader.string()
        player["race"] = reader.string()
        player["class"] = reader.string()
        player["birthsign"] = reader.string()
        female = reader.unpack("<B")
        if female > 1:
            raise RuntimeStateError("Invalid TES4 runtime-state player sex")
        player["female"] = bool(female)
        player["character_generation_flags"] = reader.unpack("<B")
    if version >= 80:
        def generation_bool():
            value = reader.unpack("<B")
            if value > 1:
                raise RuntimeStateError("Invalid native chargen presence flag")
            return bool(value)
        if generation_bool():
            tracking = generation_bool()
            uses = [reader.unpack("<f") for _ in range(21)] if generation_bool() else None
            player["character_generation"] = {"tracking": tracking, "skill_uses": uses,
                                                "recommended_class": reader.string()}
    if version >= 101:
        books = [reader.string() for _ in range(reader.count())]
        if books:
            player["awarded_skill_books"] = books
    if version >= 133 and generation_bool():
        player["appearance"] = {
            "hair": reader.string(), "eyes": reader.string(),
            "hair_colour": [reader.unpack("<B") for _ in range(3)],
            "hair_length": reader.unpack("<f"),
            "shape": [reader.unpack("<f") for _ in range(50)],
            "asymmetry": [reader.unpack("<f") for _ in range(30)],
            "texture": [reader.unpack("<f") for _ in range(50)],
        }
    result["player"] = player

    globals_: dict[str, Any] = {}
    for _ in range(reader.count()):
        key = reader.string()
        if key in globals_:
            raise RuntimeStateError(f"Duplicate TES4 global {key}")
        globals_[key] = _value(reader)
    result["globals"] = globals_

    references: list[dict[str, Any]] = []
    seen: set[str] = set()
    for _ in range(reader.count()):
        reference: dict[str, Any] = {
            "key": reader.string(),
            "base": reader.string(),
            "cell": reader.string(),
        }
        if reference["key"] in seen:
            raise RuntimeStateError(f"Duplicate TES4 reference {reference['key']}")
        seen.add(reference["key"])
        enabled, deleted = reader.unpack("<B"), reader.unpack("<B")
        if enabled > 1 or deleted > 1:
            raise RuntimeStateError("Invalid TES4 runtime-state reference flags")
        reference.update({"enabled": bool(enabled), "deleted": bool(deleted), "position": _position(reader)})
        has_owner = reader.unpack("<B")
        if has_owner > 1:
            raise RuntimeStateError("Invalid TES4 runtime-state owner flag")
        reference["owner"] = reader.string() if has_owner else None
        reference["lock_level"] = reader.unpack("<i")
        reference["inventory"] = _inventory(reader, version)
        custom: dict[str, Any] = {}
        for _ in range(reader.count()):
            name = reader.string()
            if name in custom:
                raise RuntimeStateError(f"Duplicate TES4 custom value {name}")
            custom[name] = _value(reader)
        reference["custom_state"] = custom
        if version >= 29:
            has_draw = reader.unpack("<B")
            if has_draw > 1:
                raise RuntimeStateError("Invalid TES4 native actor draw state flag")
            reference["actor_draw_state"] = reader.unpack("<B") if has_draw else None

        if version >= 40:
            for name in ("item_condition", "item_charge"):
                present = reader.unpack("<B")
                if present > 1:
                    raise RuntimeStateError("Invalid TES4 loose item extra flag")
                reference[name] = reader.unpack("<f") if present else None
        if version >= 104:
            poison = reader.string()
            reference["weapon_poison"] = None if poison == "null" else poison
        if version >= 135:
            level = reader.unpack("<B")
            if level:
                reference["soul_level"] = level
        if version >= 41:
            _read_ownership_extras(reader, reference)
        if version >= 47:
            _read_drop_relations(reader, reference)
        references.append(reference)
    result["references"] = references
    _validate_inventory(result["player"]["inventory"], version, True)
    for reference in references:
        _validate_inventory(reference["inventory"], version, False)
    if version >= 2:
        result["script_event_sequence"] = reader.unpack("<Q")
        result["script_instances"] = []
        result["quests"] = []
        seen_scripts: set[tuple[str, str]] = set()
        for _ in range(reader.count()):
            unit, context = reader.string(), reader.string()
            identity = (unit, context)
            if identity in seen_scripts:
                raise RuntimeStateError(f"Duplicate TES4 script instance {unit} at {context}")
            seen_scripts.add(identity)
            on_load = reader.unpack("<B")
            if on_load > 1:
                raise RuntimeStateError("Invalid TES4 runtime-state OnLoad flag")
            script = {
                "unit": unit,
                "context": context,
                "on_load_fired": bool(on_load),
                "locals": [_script_value(reader) for _ in range(reader.count())],
            }
            if version >= 126:
                timed = reader.unpack("<B")
                if timed > 1:
                    raise RuntimeStateError("Invalid TES4 timed script effect flag")
                if timed:
                    script["timed_effect"] = {"source": reader.string(), "remaining_seconds": reader.unpack("<d")}
                    if version >= 132 and (caster := reader.string()) != "null":
                        script["timed_effect"]["caster"] = caster
            result["script_instances"].append(script)
        seen_quests: set[str] = set()
        for _ in range(reader.count()):
            quest = reader.string()
            if quest in seen_quests:
                raise RuntimeStateError(f"Duplicate TES4 quest {quest}")
            seen_quests.add(quest)
            stage = reader.unpack("<i")
            flags = reader.unpack("<B")
            if flags > (3 if version >= 122 else 1):
                raise RuntimeStateError("Invalid TES4 runtime-state quest flags")
            completed = [reader.unpack("<i") for _ in range(reader.count())]
            if completed != sorted(set(completed)):
                raise RuntimeStateError("TES4 completed quest stages are not sorted and unique")
            state_ = {
                "quest": quest, "stage": stage, "running": bool(flags & 1), "completed_stages": completed,
            }
            if flags & 2:
                state_["completed"] = True
            if version >= 107:
                journal = []
                for _ in range(reader.count()):
                    update_stage = reader.unpack("<i")
                    unresolved = reader.unpack("<B")
                    if unresolved > 1:
                        raise RuntimeStateError("Invalid TES4 runtime-state quest journal flag")
                    entries = [reader.unpack("<I") for _ in range(reader.count())]
                    journal.append({"stage": update_stage, "entries": entries, "unresolved": bool(unresolved)})
                if journal:
                    state_["journal"] = journal
            result["quests"].append(state_)
    if version >= 5:
        result["ai_rng_state"] = reader.unpack("<Q")
        result["actor_ai"] = [_read_actor_ai(reader, version) for _ in range(reader.count())]
        result["path_points"] = []
        for _ in range(reader.count()):
            pathgrid, node, enabled = reader.string(), reader.unpack("<I"), reader.unpack("<B")
            if enabled > 1:
                raise RuntimeStateError("Invalid TES4 runtime-state path-point overlay flag")
            result["path_points"].append({"pathgrid": pathgrid, "node": node, "enabled": bool(enabled)})
        result["companions"] = []
        for _ in range(reader.count()):
            result["companions"].append({
                "leader": reader.string(),
                "member": reader.string(),
                "group": reader.string(),
                "side_with": reader.string(),
                "formation_index": reader.unpack("<i"),
            })
        result["mounts"] = []
        for _ in range(reader.count()):
            horse, rider, owner, last_ridden = (reader.string() for _ in range(4))
            mounted = reader.unpack("<B")
            if mounted > 1:
                raise RuntimeStateError("Invalid TES4 runtime-state mount flag")
            result["mounts"].append({
                "horse": horse,
                "rider": rider,
                "owner": owner,
                "last_ridden": last_ridden,
                "mounted": bool(mounted),
            })
        result["detection_vectors"] = []
        for _ in range(reader.count()):
            observer, target = reader.string(), reader.string()
            score = reader.unpack("<d")
            if not math.isfinite(score) or not 0.0 <= score <= 100.0:
                raise RuntimeStateError("Invalid TES4 runtime-state detection vector score")
            detected, line_of_sight = reader.unpack("<B"), reader.unpack("<B")
            if detected > 1 or line_of_sight > 1:
                raise RuntimeStateError("Invalid TES4 runtime-state detection vector flags")
            result["detection_vectors"].append({
                "observer": observer,
                "target": target,
                "score": score,
                "detected": bool(detected),
                "line_of_sight": bool(line_of_sight),
            })
    if version >= 6:
        result["pending_package_done"] = []
        for _ in range(reader.count()):
            event = {"actor": reader.string(), "package": reader.string()}
            if version >= 112:
                kind = reader.unpack("<B")
                if kind:
                    event["kind"] = kind
            result["pending_package_done"].append(event)
    if version >= 8:
        result["physical_actions"] = {
            "next": reader.unpack("<Q"),
            "pending": [reader.unpack("<Q") for _ in range(reader.count())],
        }
    if version >= 9:
        result["native_actor_values"] = []
        for _ in range(reader.count()):
            actor = {"actor": reader.string(), "base": reader.string(),
                     "owner": reader.unpack("<B"), "process": reader.unpack("<B"), "values": []}
            for _ in range(72):
                base = reader.unpack("<f")
                mask = reader.unpack("<B")
                if mask > 7:
                    raise RuntimeStateError("Invalid TES4 native actor-value modifier mask")
                actor["values"].append([base] + [reader.unpack("<f") if mask & (1 << i) else None for i in range(3)])
            if version >= 25:
                present = reader.unpack("<B")
                if present > 1:
                    raise RuntimeStateError("Invalid TES4 native knocked byte presence")
                actor["process_knocked_state"] = reader.unpack("<b") if present else None
            if version >= 26:
                present = reader.unpack("<B")
                if present > 1:
                    raise RuntimeStateError("Invalid TES4 native action-code presence")
                actor["process_action"] = reader.unpack("<h") if present else None
            if version >= 82:
                present = reader.unpack("<B")
                if present > 1: raise RuntimeStateError("Invalid native alert presence")
                alerted = reader.unpack("<B") if present else None
                if alerted is not None and alerted > 1: raise RuntimeStateError("Invalid native alert boolean")
                actor["process_alerted"] = bool(alerted) if alerted is not None else None
            if version >= 44:
                present = reader.unpack("<B")
                if present > 1:
                    raise RuntimeStateError("Invalid crime gold presence")
                actor["bounty"] = None
                if present:
                    normal, alternate, realm = reader.unpack("<f"), reader.unpack("<f"), reader.unpack("<B")
                    if realm > 1:
                        raise RuntimeStateError("Invalid Player crime realm flag")
                    actor["bounty"] = {"normal": normal, "shivering_isles": alternate,
                                       "player_in_shivering_isles": bool(realm)}
            if version >= 46:
                present = reader.unpack("<B")
                if present > 1:
                    raise RuntimeStateError("Invalid Player reputation presence")
                actor["reputation"] = None
                if present:
                    fame, infamy = reader.unpack("<i"), reader.unpack("<i")
                    accumulated = reader.unpack("<B")
                    if accumulated > 1:
                        raise RuntimeStateError("Invalid Player reputation accumulator presence")
                    actor["reputation"] = {"fame": fame, "infamy": infamy,
                                           "bounty_accumulator": reader.unpack("<i") if accumulated else None}
            if version >= 10:
                present = reader.unpack("<B")
                if present > 1:
                    raise RuntimeStateError("Invalid TES4 player form-value presence")
                actor["player_form_values"] = [reader.unpack("<i") for _ in range(4)] if present else None
            if version >= 17:
                present = reader.unpack("<B")
                if present > 1:
                    raise RuntimeStateError("Invalid TES4 nonplayer form Health presence")
                actor["nonplayer_form_health"] = reader.unpack("<i") if present else None
            if version >= 18:
                present = reader.unpack("<B")
                if present > 1:
                    raise RuntimeStateError("Invalid TES4 passive ability ownership presence")
                actor["passive_abilities"] = None
                if present:
                    actor["passive_abilities"] = []
                    for _ in range(reader.count()):
                        ability = {"spell": reader.string(), "effects": []}
                        if version >= 78:
                            ability["spell_type"] = reader.unpack("<I")
                        for _ in range(reader.count()):
                            effect = [reader.unpack("<I"), reader.unpack("<I"), reader.unpack("<I"), reader.unpack("<f")]
                            if version >= 19:
                                initial_present = reader.unpack("<B")
                                if initial_present > 1:
                                    raise RuntimeStateError("Invalid TES4 passive initial magnitude presence")
                                effect.append(reader.unpack("<f") if initial_present else None)
                            ability["effects"].append(effect)
                        actor["passive_abilities"].append(ability)
            if version >= 79:
                present = reader.unpack("<B")
                if present > 1:
                    raise RuntimeStateError("Invalid TES4 leveled contact spell presence")
                if present:
                    actor["leveled_contact_spells"] = [reader.string() for _ in range(reader.count())]
            if version >= 70:
                paralysis = []
                for _ in range(reader.count()):
                    cause, duration, elapsed, flags = reader.unpack("<Q"), reader.unpack("<f"), reader.unpack("<f"), reader.unpack("<B")
                    if flags > 7:
                        raise RuntimeStateError("Invalid TES4 melee paralysis flags")
                    paralysis.append({"cause": cause, "duration": duration, "elapsed": elapsed,
                                      "applied": bool(flags & 1), "terminated": bool(flags & 2),
                                      "removed": bool(flags & 4)})
                if paralysis:
                    actor["melee_paralysis"] = paralysis
            if version >= 92:
                food = []
                for _ in range(reader.count()):
                    effect = {"ingredient": reader.string(), "elapsed": reader.unpack("<f")}
                    if version >= 98:
                        magnitude, duration = reader.unpack("<f"), reader.unpack("<f")
                        if (magnitude, duration) != (5, 1):
                            effect.update(magnitude=magnitude, duration=duration)
                    if version >= 100:
                        actor_value = reader.unpack("<B")
                        if actor_value != 10:
                            effect["actor_value"] = actor_value
                    food.append(effect)
                if food:
                    actor["ingredient_restoration"] = food
            if version >= 113:
                weakness = [{"spell": reader.string(), "magnitude": reader.unpack("<f"), "remaining": reader.unpack("<f")}
                            for _ in range(reader.count())]
                if weakness:
                    actor["fire_weakness"] = weakness
            if version >= 93:
                chameleon = [{"scroll": reader.string(), "enchantment": reader.string(),
                              "magnitude": reader.unpack("<f"), "elapsed": reader.unpack("<f"),
                              **({"duration": reader.unpack("<f")} if version >= 132 else {})}
                             for _ in range(reader.count())]
                if chameleon:
                    actor["scroll_chameleon"] = chameleon
            if version >= 94:
                potions = []
                for _ in range(reader.count()):
                    effect = {"potion": reader.string(), "duration": reader.unpack("<f"),
                              "elapsed": reader.unpack("<f"), "modifiers": []}
                    count = reader.count()
                    if count > 8:
                        raise RuntimeStateError("TES4 potion attribute list exceeds the size limit")
                    effect["modifiers"] = [{"attribute": reader.unpack("<B"), "delta": reader.unpack("<f")}
                                           for _ in range(count)]
                    potions.append(effect)
                if potions:
                    actor["potion_attribute_effects"] = potions
            if version >= 95:
                powers = [{"spell": reader.string(), "used_at": reader.unpack("<d")}
                          for _ in range(reader.count())]
                if powers:
                    actor["used_powers"] = powers
            if version >= 99:
                lights = [{"potion": reader.string(), "light": reader.string(),
                           "magnitude": reader.unpack("<f"), "duration": reader.unpack("<f"),
                           "elapsed": reader.unpack("<f")} for _ in range(reader.count())]
                if lights:
                    actor["potion_light_effects"] = lights
            if version >= 105:
                poisons = [{"poison": reader.string(), "attacker": reader.string(),
                            "magnitude": reader.unpack("<f"), "duration": reader.unpack("<f"),
                            "elapsed": reader.unpack("<f")} for _ in range(reader.count())]
                if poisons:
                    actor["weapon_poison_effects"] = poisons
            if version >= 134:
                timed_magic = [{"source": reader.string(), "origin": reader.unpack("<B"),
                                "application": reader.unpack("<I"), "code": reader.unpack("<I"),
                                "actor_value": reader.unpack("<I"), "magnitude": reader.unpack("<f"),
                                "duration": reader.unpack("<f"), "elapsed": reader.unpack("<f")}
                               for _ in range(reader.count())]
                if timed_magic:
                    actor["timed_magic"] = timed_magic
            if version >= 117:
                modifiers = [{"enchantment": reader.string(), "other_actor": reader.string(),
                              "actor_value": reader.unpack("<B"), "delta": reader.unpack("<f"),
                              "remaining": reader.unpack("<f")} for _ in range(reader.count())]
                if modifiers:
                    actor["melee_enchantment_modifiers"] = modifiers
            if version >= 119:
                spells = [{"spell": reader.string(), "magnitude": reader.unpack("<f"),
                           "remaining": reader.unpack("<f")} for _ in range(reader.count())]
                if spells:
                    actor["spell_chameleon"] = spells
            if version >= 120:
                present = reader.unpack("<B")
                if present not in (0, 1):
                    raise RuntimeStateError("Invalid TES4 Buoyancy presence")
                if present:
                    actor["buoyancy"] = {"spell": reader.string(), "magnitude": reader.unpack("<f"),
                                         "remaining": reader.unpack("<f")}
            if version >= 121:
                present = reader.unpack("<B")
                if present not in (0, 1):
                    raise RuntimeStateError("Invalid TES4 Frost Shell presence")
                if present:
                    actor["frost_shell"] = {"source": reader.string(), "magnitude": reader.unpack("<f"),
                                           "remaining": reader.unpack("<f")}
            if version >= 124:
                effects = [{"spell": reader.string(), "actor_value": reader.unpack("<B"),
                            "magnitude": reader.unpack("<f"), "remaining": reader.unpack("<f")}
                           for _ in range(reader.count())]
                if effects:
                    actor["fortify_effects"] = effects
            result["native_actor_values"].append(actor)
    if version >= 11:
        result["native_actor_bases"] = []
        for _ in range(reader.count()):
            base = {"base": reader.string(), "kind": reader.unpack("<B"), "values": []}
            count = reader.count()
            if count > 72 or (count == 0 and version < 84):
                raise RuntimeStateError("Invalid TES4 native actor base value count")
            for _ in range(count):
                av, storage = reader.unpack("<B"), reader.unpack("<B")
                if storage not in (0, 1):
                    raise RuntimeStateError("Invalid TES4 native actor base storage type")
                base["values"].append([av, storage, reader.unpack("<i" if storage == 0 else "<f")])
            if version >= 84:
                essential = reader.unpack("<B")
                if essential > 2:
                    raise RuntimeStateError("Invalid essential base override")
                base["essential"] = None if essential == 0 else essential == 2
            if version >= 90:
                present = reader.unpack("<B")
                if present > 1:
                    raise RuntimeStateError("Invalid base faction presence")
                base["factions"] = [[reader.string(), reader.unpack("<b")] for _ in range(reader.count())] if present else None
            if version >= 108:
                def flag():
                    raw = reader.unpack("<B")
                    if raw > 1:
                        raise RuntimeStateError("Invalid actor base flag")
                    return bool(raw)
                if flag():
                    base["full_name"] = reader.string()
                if flag():
                    base["level"] = [reader.unpack("<h"), flag(), reader.unpack("<H"), reader.unpack("<H")]
                if version >= 129 and flag():
                    base["combat_style"] = reader.string()
                if version >= 131 and flag():
                    base["class"] = reader.string()
            result["native_actor_bases"].append(base)
    if version >= 12:
        result["native_actor_life"] = [
            {"actor": reader.string(), "base": reader.string(), "phase": reader.unpack("<B"),
             "recovery_remaining": reader.unpack("<f"), "killer": reader.string()} for _ in range(reader.count())
        ]
        result["next_death_event"] = reader.unpack("<Q")
        result["pending_death_events"] = []
        for _ in range(reader.count()):
            event = {"id": reader.unpack("<Q"), "actor": reader.string(), "killer": reader.string()}
            if version >= 135:
                trapped = reader.unpack("<B")
                if trapped > 1:
                    raise RuntimeStateError("Invalid pending soul trap flag")
                if trapped:
                    event["soul_trapped"] = True
            result["pending_death_events"].append(event)
    if version >= 13:
        result["native_death_counts"] = [
            {"base": reader.string(), "count": reader.unpack("<H")} for _ in range(reader.count())
        ]
    if version >= 14:
        result["native_actor_breath"] = [
            {"actor": reader.string(), "remaining": reader.unpack("<f")} for _ in range(reader.count())
        ]
    if version >= 15:
        result["native_combat_engagements"] = [
            {"first": reader.string(), "second": reader.string()} for _ in range(reader.count())
        ]
    if version >= 16:
        result["native_actor_manager_time"] = reader.unpack("<f")
        result["native_actor_update_times"] = [
            {"actor": reader.string(), "time": reader.unpack("<f")} for _ in range(reader.count())
        ]
    if version >= 20:
        result["physical_action_owners"] = [
            {"id": reader.unpack("<Q"), "actor": reader.string()} for _ in range(reader.count())
        ]
    if version >= 21:
        result["native_melee_states"] = []
        def melee_boolean() -> bool:
            value = reader.unpack("<B")
            if value > 1:
                raise RuntimeStateError("Invalid TES4 melee boolean")
            return bool(value)
        def read_melee_pose():
            pose = {"destination_frame": reader.unpack("<f"), "tracks": []}
            for _ in range(reader.count()):
                pose["tracks"].append({"bone": reader.string(),
                    "translation": [reader.unpack("<f") for _ in range(3)],
                    "rotation": [reader.unpack("<f") for _ in range(4)],
                    "scale": reader.unpack("<f"), "priority": reader.unpack("<B")})
            return pose
        def read_melee_reaction():
            reaction = {"contact_id": reader.unpack("<Q"), "kind": reader.unpack("<B"),
                        "animation_group": reader.string(), "animation_time": reader.unpack("<f"),
                        "started": melee_boolean()}
            timing = {"easing": melee_boolean()}
            for key in ("offset", "ease_start", "last_input"):
                timing[key] = reader.unpack("<f") if melee_boolean() else None
            for key in ("ease_end", "weighted_time", "output_time"):
                timing[key] = reader.unpack("<f")
            reaction["sequence_timing"] = timing
            retirement = None
            if melee_boolean():
                retirement = {"duration": reader.unpack("<f"),
                              "start_clock": reader.unpack("<f") if melee_boolean() else None}
            reaction["retirement"] = retirement
            if version >= 55: reaction["inactive"] = melee_boolean()
            if version >= 56:
                pose = None
                if melee_boolean():
                    pose = read_melee_pose()
                reaction["pose_snapshot"] = pose
            return reaction
        def read_melee_strike():
            strike = {"id": reader.unpack("<Q"), "kind": reader.unpack("<B"),
                "weapon_base": reader.string(), "animation_group": reader.string(),
                "playback_speed": reader.unpack("<f"), "animation_time": reader.unpack("<f"),
                "contact_committed": melee_boolean()}
            if version >= 22:
                strike["ordinary_phase"] = reader.unpack("<B")
            if version >= 23:
                timing = None
                if melee_boolean():
                    timing = {"easing": melee_boolean()}
                    for key in ("offset", "ease_start", "last_input"):
                        timing[key] = reader.unpack("<f") if melee_boolean() else None
                    for key in ("ease_end", "weighted_time", "output_time"):
                        timing[key] = reader.unpack("<f")
                strike["sequence_timing"] = timing
            if version >= 49:
                strike["power_phase"] = reader.unpack("<B") if melee_boolean() else None
            if version >= 58:
                strike["pose_snapshot"] = read_melee_pose() if melee_boolean() else None
            if version >= 60 and strike["kind"] == 7:
                strike["retirement"] = ({"duration": reader.unpack("<f"),
                    "start_clock": reader.unpack("<f") if melee_boolean() else None} if melee_boolean() else None)
                strike["inactive"] = melee_boolean()
            return strike
        def read_retiring_sequences():
            sequences = []
            for _ in range(reader.count()):
                sequence = {"contact_id": reader.unpack("<Q"), "animation_group": reader.string(),
                            "animation_time": reader.unpack("<f")}
                timing = {"easing": melee_boolean()}
                for key in ("offset", "ease_start", "last_input"):
                    timing[key] = reader.unpack("<f") if melee_boolean() else None
                for key in ("ease_end", "weighted_time", "output_time"): timing[key] = reader.unpack("<f")
                sequence["sequence_timing"] = timing
                sequence["retirement"] = {"duration": reader.unpack("<f"),
                    "start_clock": reader.unpack("<f") if melee_boolean() else None}
                sequences.append(sequence)
            return sequences
        def read_held_blocks():
            sequences = []
            for _ in range(reader.count()):
                sequence = {"animation_group": reader.string(), "animation_time": reader.unpack("<f")}
                timing = {"easing": melee_boolean()}
                for key in ("offset", "ease_start", "last_input"):
                    timing[key] = reader.unpack("<f") if melee_boolean() else None
                for key in ("ease_end", "weighted_time", "output_time"): timing[key] = reader.unpack("<f")
                sequence["sequence_timing"] = timing
                sequence["retirement"] = ({"duration": reader.unpack("<f"),
                    "start_clock": reader.unpack("<f") if melee_boolean() else None} if melee_boolean() else None)
                sequence["inactive"] = melee_boolean()
                sequence["pose_snapshot"] = read_melee_pose() if melee_boolean() else None
                sequences.append(sequence)
            return sequences
        for _ in range(reader.count()):
            entry = {"actor": reader.string(), "input": {
                "held_seconds": reader.unpack("<f"), "input_held": melee_boolean(),
                "prefer_left": melee_boolean(), "queued": reader.unpack("<B")}, "strike": None}
            if version >= 76: entry["input"]["require_release"] = melee_boolean()
            if melee_boolean(): entry["strike"] = read_melee_strike()
            if version >= 28:
                entry["ai_intent"] = {"target": reader.string(), "style": reader.string()} if melee_boolean() else None
            if version >= 54:
                entry["reaction"] = read_melee_reaction() if melee_boolean() else None
            if version >= 55: entry["retiring_sequences"] = read_retiring_sequences()
            if version >= 57:
                first_person = None
                if melee_boolean():
                    first_person = {"clock": reader.unpack("<f"),
                                    "reaction": read_melee_reaction() if melee_boolean() else None}
                    if version >= 58:
                        first_person["strike"] = read_melee_strike() if melee_boolean() else None
                        first_person["retiring_sequences"] = read_retiring_sequences()
                entry["first_person"] = first_person
            if version >= 59:
                def read_passive_sequence():
                    tag = reader.unpack("<B")
                    if tag == 0: return None
                    if tag == 1: return {"strike": read_melee_strike()}
                    if tag == 2: return {"reaction": read_melee_reaction()}
                    raise RuntimeStateError("Invalid TES4 passive sequence tag")
                entry["passive_sequence"] = read_passive_sequence()
                if first_person is not None:
                    first_person["passive_sequence"] = read_passive_sequence()
            if version >= 61:
                entry["held_blocks"] = read_held_blocks()
                if first_person is not None: first_person["held_blocks"] = read_held_blocks()
            if version >= 77 and melee_boolean():
                dodge = {'action': reader.unpack('<Q'), 'group': reader.unpack('<H')}
                def read_dodge_view():
                    return dict(zip(('group','time','begin','end','rate'),
                                    (reader.string(), *[reader.unpack('<f') for _ in range(4)])))
                dodge['body'] = read_dodge_view()
                dodge['first_person'] = read_dodge_view() if melee_boolean() else None
                entry['dodge'] = dodge
            result["native_melee_states"].append(entry)
    if version >= 23:
        result["native_animation_clocks"] = [{"actor": reader.string(), "clock": reader.unpack("<f")}
                                              for _ in range(reader.count())]
    if version >= 27:
        result["combat_rng_state"] = reader.unpack("<I")
    if version >= 30:
        result["native_actor_knockback"] = [{"actor": reader.string(),
            "acceleration": [reader.unpack("<f") for _ in range(3)], "remaining": reader.unpack("<f")}
            for _ in range(reader.count())]
    if version >= 71:
        result["native_getup_idles"] = [dict(zip(
            ("actor", "base", "idle", "actor_model", "model", "asset_hash"),
            (reader.string() for _ in range(6)))) for _ in range(reader.count())]
    if version >= 72:
        def getup_boolean():
            value = reader.unpack("<B")
            if value > 1: raise RuntimeStateError("Invalid GetUp graph boolean")
            return bool(value)
        def getup_optional():
            return reader.unpack("<f") if getup_boolean() else None
        result["native_getup_playback"] = []
        for _ in range(reader.count()):
            graph = {"actor": reader.string()}
            for field in ("next_identity", "cached_sequence", "resident_sequence", "action_sequence"):
                graph[field] = reader.unpack("<Q")
            graph["requests"] = []
            for _ in range(4):
                request = None
                if getup_boolean():
                    request = {field: reader.unpack("<Q") for field in ("id", "resource", "sequence")}
                    request["status"] = reader.unpack("<I"); request["actor_bound"] = getup_boolean()
                graph["requests"].append(request)
            graph["resources"] = []
            for _ in range(reader.count()):
                resource = {"id": reader.unpack("<Q")}
                for field in ("base", "idle", "actor_model", "model", "asset_hash"): resource[field] = reader.string()
                graph["resources"].append(resource)
            graph["sequences"] = []
            for _ in range(reader.count()):
                sequence = {"id": reader.unpack("<Q"), "resource": reader.unpack("<Q")}
                for field in ("managed", "started", "inactive"): sequence[field] = getup_boolean()
                timing = {"easing": getup_boolean()}
                for field in ("offset", "ease_start", "last_input"): timing[field] = getup_optional()
                for field in ("ease_end", "weighted_time", "output_time"): timing[field] = reader.unpack("<f")
                sequence["timing"] = timing; sequence["transition_frame"] = getup_optional()
                sequence["pose_snapshot"] = read_melee_pose() if getup_boolean() else None
                sequence["retirement"] = {"duration": reader.unpack("<f"), "start_clock": getup_optional()} if getup_boolean() else None
                graph["sequences"].append(sequence)
            if version >= 73:
                count = reader.count()
                if count > 4: raise RuntimeStateError("Too many GetUp request selections")
                graph["request_selections"] = []
                for _ in range(count):
                    selection = {"request": reader.unpack("<Q")}
                    for field in ("base", "idle", "actor_model", "model", "asset_hash"): selection[field] = reader.string()
                    graph["request_selections"].append(selection)
            if version >= 74:
                count = reader.count()
                if count > 4: raise RuntimeStateError("Too many pending GetUp requests")
                graph["pending_requests"] = []
                for _ in range(count):
                    pending = {"request": reader.unpack("<Q")}
                    for field in ("base", "idle", "actor_model", "model"): pending[field] = reader.string()
                    pending["load_pending"] = getup_boolean(); graph["pending_requests"].append(pending)
            if version >= 75:
                graph["physical_hit"] = None
                if getup_boolean():
                    hit = {"cause": reader.unpack("<Q"), "source_position": [reader.unpack("<f") for _ in range(3)]}
                    hit["force"] = reader.unpack("<f"); hit["started_hour"] = reader.unpack("<f")
                    hit["applied"] = getup_boolean(); graph["physical_hit"] = hit
            result["native_getup_playback"].append(graph)
    for collection, owner_field in (([("native_actor_ragdolls", "actor")]
            + ([("native_animated_references", "reference")] if version >= 85 else [])) if version >= 31 else []):
        result[collection] = []
        for _ in range(reader.count()):
            entry = {owner_field: reader.string(), "base": reader.string(), "model": reader.string(),
                     "asset_hash": reader.string(), "bodies": []}
            for _ in range(reader.count()):
                body = {"record": reader.unpack("<I"), "node_record": reader.unpack("<I")}
                for field, size in [("rotation", 9), ("position", 3), ("linear_velocity", 3), ("angular_velocity", 3)]:
                    body[field] = [reader.unpack("<f") for _ in range(size)]
                if version >= 32:
                    present = reader.unpack("<B")
                    if present > 1:
                        raise RuntimeStateError("Invalid TES4 packed ragdoll presence flag")
                    if present:
                        body["native_packed_velocity"] = {field: [reader.unpack("<f") for _ in range(4)]
                                                          for field in ("linear", "angular")}
                if version >= 33:
                    present = reader.unpack("<B")
                    if present > 1:
                        raise RuntimeStateError("Invalid TES4 ragdoll motion presence flag")
                    if present:
                        body["native_motion"] = reader.unpack("<B")
                entry["bodies"].append(body)
            if version >= 34:
                present = reader.unpack("<B")
                if present > 1:
                    raise RuntimeStateError("Invalid TES4 native blend presence flag")
                if present:
                    count = reader.count()
                    if count > len(entry["bodies"]):
                        raise RuntimeStateError("Excessive TES4 native blend count")
                    entry["native_blends"] = []
                    for _ in range(count):
                        blend = {"body_record": reader.unpack("<I"),
                            "collision_flags": reader.unpack("<H"), "requested_motion": reader.unpack("<I"),
                            "hierarchy_gain": reader.unpack("<f"), "velocity_gain": reader.unpack("<f")}
                        if version >= 51:
                            has_registration = reader.unpack("<B")
                            if has_registration > 1:
                                raise RuntimeStateError("Invalid TES4 blend registration presence flag")
                            if has_registration:
                                counter, owner = reader.unpack("<i"), reader.unpack("<B")
                                if owner > 1:
                                    raise RuntimeStateError("Invalid TES4 remembered World owner flag")
                                blend["registration"] = {"counter": counter, "remembered_world_owner": bool(owner)}
                        entry["native_blends"].append(blend)
            if version >= 35:
                def boolean():
                    value = reader.unpack("<B")
                    if value > 1: raise RuntimeStateError("Invalid TES4 controller presence or boolean")
                    return bool(value)
                def target_node():
                    return reader.unpack("<I") if boolean() else None
                def common_state():
                    timing = {"flags": reader.unpack("<H")}
                    timing.update({field: reader.unpack("<f") for field in ("frequency", "phase", "start_key", "stop_key")})
                    return {"timing": timing, "clock": {field: reader.unpack("<f")
                        for field in ("start_time", "previous_time", "elapsed")}}
                if boolean():
                    controls = {"blends": [], "velocities": []}; entry["native_controllers"] = controls
                    count = reader.count()
                    if count > len(entry["bodies"]): raise RuntimeStateError("Excessive TES4 authored controller count")
                    for _ in range(count):
                        controller = {"record": reader.unpack("<I"), "attached_node": reader.unpack("<I"), "target_node": target_node()}
                        value = common_state(); controller["state"] = value
                        value["cursor"] = reader.unpack("<I")
                        value["cached_gains"] = {"hierarchy": reader.unpack("<f"), "velocity": reader.unpack("<f")}
                        value["setup_state"] = reader.unpack("<I")
                        value["keys"] = [{"time": reader.unpack("<f"), "hierarchy_gain": reader.unpack("<f"), "velocity_gain": reader.unpack("<f")}
                            for _ in range(reader.count())]
                        controls["blends"].append(controller)
                    count = reader.count()
                    if count > len(entry["bodies"]): raise RuntimeStateError("Excessive TES4 generated controller count")
                    for _ in range(count):
                        controller = {"attached_node": reader.unpack("<I"), "target_node": target_node(), "precedes_blend": boolean()}
                        value = common_state(); controller["state"] = value
                        value["force_vector"] = [reader.unpack("<f") for _ in range(4)]; value["frame_delta"] = reader.unpack("<f")
                        controls["velocities"].append(controller)
            if version >= 50:
                present = reader.unpack("<B")
                if present not in (0, 1):
                    raise RuntimeStateError("Invalid TES4 World registration presence marker")
                if present:
                    entry["world_registration"] = {field: [reader.unpack("<I") for _ in range(reader.count())]
                        for field in ("bodies", "constraints")}
            if version >= 52:
                present = reader.unpack("<B")
                if present not in (0, 1):
                    raise RuntimeStateError("Invalid TES4 internal filter presence marker")
                if present:
                    count = reader.count()
                    if count != len(entry["bodies"]):
                        raise RuntimeStateError("Incomplete TES4 internal filter count")
                    entry["internal_filters"] = [{"body_record": reader.unpack("<I"), "packed_filter": reader.unpack("<I")}
                        for _ in range(count)]
            result[collection].append(entry)
    if version >= 36:
        present = reader.unpack("<B")
        if present not in (0, 1):
            raise RuntimeStateError("Invalid TES4 native physical cache presence marker")
        if present:
            result["native_physical_blend_time_cache"] = {"cycle": reader.unpack("<I"),
                **{field: reader.unpack("<f") for field in ("stop_key", "start_key", "key_time", "result")}}
    if version >= 37:
        present = reader.unpack("<B")
        if present not in (0, 1):
            raise RuntimeStateError("Invalid TES4 Player bow timer presence marker")
        if present:
            result["native_player_bow_timer"] = reader.unpack("<f")
    if version >= 38:
        result["native_bow_states"] = []
        for _ in range(reader.count()):
            bow = {"actor": reader.string(), "id": reader.unpack("<Q"),
                "bow_base": reader.string(), "ammo_base": reader.string(),
                "animation_group": reader.string(), "playback_rate": reader.unpack("<f"),
                "phase": reader.unpack("<B"), "sequence_offset": reader.unpack("<f"),
                "key_times": [reader.unpack("<f") for _ in range(5)], "action": reader.unpack("<h")}
            marker = reader.unpack("<B")
            if marker not in (0, 1):
                raise RuntimeStateError("Invalid TES4 bow release marker")
            bow["release_committed"] = bool(marker)
            if version >= 39:
                latch = reader.unpack("<B")
                if latch not in (0, 1):
                    raise RuntimeStateError("Invalid native Player bow hold latch")
                bow["player_hold_latched"] = bool(latch)
            result["native_bow_states"].append(bow)
    if version >= 42:
        try:
            result["native_crime"] = crime_io.read(reader, version=version)
        except (ValueError, TypeError, KeyError, OverflowError) as error:
            raise RuntimeStateError(str(error)) from error
    if version >= 53:
        result["native_loose_weapons"] = []
        for _ in range(reader.count()):
            entry = {field: reader.string() for field in ("reference", "base", "model", "asset_hash")}
            entry["physical_scale"] = reader.unpack("<f")
            entry["scene_collision_flags"] = reader.unpack("<H")
            def read_loose_body():
                body = {"record": reader.unpack("<I"), "node_record": reader.unpack("<I")}
                for field, size in (("rotation", 9), ("position", 3), ("linear_velocity", 3), ("angular_velocity", 3)):
                    body[field] = [reader.unpack("<f") for _ in range(size)]
                body["native_packed_velocity"] = {field: [reader.unpack("<f") for _ in range(4)]
                                                  for field in ("linear", "angular")}
                body["native_motion"] = reader.unpack("<B")
                return body
            entry["body"] = read_loose_body()
            root = reader.unpack("<B")
            if root > 1:
                raise RuntimeStateError("Invalid TES4 loose weapon root marker")
            if root:
                entry["root_local"] = {"rotation": [reader.unpack("<f") for _ in range(9)],
                                       "position": [reader.unpack("<f") for _ in range(3)],
                                       "scale": reader.unpack("<f")}
            if version >= 103:
                extra = [read_loose_body() for _ in range(reader.count())]
                if extra: entry["additional_bodies"] = extra
            result["native_loose_weapons"].append(entry)
    if version >= 62:
        def movement_boolean():
            value = reader.unpack("<B")
            if value > 1: raise RuntimeStateError("Invalid TES4 actor movement boolean")
            return bool(value)
        result["native_movement"] = None
        if movement_boolean():
            movement = {"discard_movements": movement_boolean(), "actors": []}
            previous = None
            for _ in range(reader.count()):
                entry = {field: reader.string() for field in ("actor", "base", "standing_on")}
                order = tuple(entry["actor"].split(":"))
                if previous is not None and previous >= order:
                    raise RuntimeStateError("Noncanonical TES4 actor movement order")
                previous = order
                for field in ("position", "previous_position"):
                    entry[field] = [reader.unpack("<d") for _ in range(3)]
                for field in ("simulation_position", "velocity", "position_offset", "inertia", "last_stuck_position"):
                    entry[field] = [reader.unpack("<f") for _ in range(3)]
                entry["stuck_frames"] = reader.unpack("<I")
                for field in ("on_ground", "on_slope", "walking_on_water", "skip_simulation", "active",
                              "collision_mode", "collision_body", "can_water_walk"):
                    entry[field] = movement_boolean()
                if version >= 63:
                    entry["position_adjusted"] = movement_boolean() if movement_boolean() else None
                movement["actors"].append(entry)
            result["native_movement"] = movement
    if version >= 64:
        spoken = []
        previous = None
        for _ in range(reader.count()):
            info = reader.string()
            order = tuple(info.split(":"))
            if previous is not None and previous >= order:
                raise RuntimeStateError("Noncanonical spoken dialogue INFO history")
            previous = order
            spoken.append(info)
        result["spoken_dialogue_infos"] = spoken
    if version >= 65:
        friendly = {}
        previous = None
        for _ in range(reader.count()):
            key = reader.string()
            order = tuple(key.split(":"))
            if previous is not None and previous >= order:
                raise RuntimeStateError("Noncanonical friendly-hit reference flags")
            ignored = reader.unpack("<B")
            if ignored > 1:
                raise RuntimeStateError("Invalid friendly-hit reference boolean")
            friendly[key] = bool(ignored)
            previous = order
        result["ignore_friendly_hits"] = friendly
    if version >= 66:
        modifiers = []
        previous = None
        for _ in range(reader.count()):
            actor, target = reader.string(), reader.string()
            order = (tuple(actor.split(":")), tuple(target.split(":")))
            if previous is not None and previous >= order:
                raise RuntimeStateError("Noncanonical disposition modifier map")
            modifiers.append({"actor": actor, "target": target, "value": reader.unpack("<i")})
            previous = order
        result["disposition_modifiers"] = modifiers
    if version >= 67:
        counters = {}
        previous = None
        for _ in range(reader.count()):
            owner = reader.string()
            order = tuple(owner.split(":"))
            if previous is not None and previous >= order:
                raise RuntimeStateError("Noncanonical friend-hit owner map")
            counters[owner] = [{"target": reader.string(), "count": reader.unpack("<H"),
                                "elapsed": reader.unpack("<f")} for _ in range(reader.count())]
            previous = order
        result["friend_hit_counters"] = counters
    if version >= 68:
        controllers = {}
        previous = None
        for _ in range(reader.count()):
            owner = reader.string()
            order = tuple(owner.split(":"))
            if previous is not None and previous >= order:
                raise RuntimeStateError("Noncanonical combat-controller owner map")
            controllers[owner] = [{"target": reader.string(), "priority": reader.unpack("<i"),
                "marker": reader.unpack("<B"), "value_0c": reader.unpack("<f"),
                "value_10": reader.unpack("<f")} for _ in range(reader.count())]
            previous = order
        result["combat_controllers"] = controllers
    if version >= 81:
        reactions = []
        previous = None
        for _ in range(reader.count()):
            source, target = reader.string(), reader.string()
            pair = (tuple(source.split(":")), tuple(target.split(":")))
            if previous is not None and not previous < pair:
                raise RuntimeStateError("Noncanonical faction reaction map")
            reactions.append({"from": source, "to": target, "value": reader.unpack("<i")})
            previous = pair
        result["faction_reactions"] = reactions
    if version >= 83:
        owners = []; previous = None
        for _ in range(reader.count()):
            actor = reader.string(); order = tuple(actor.split(":"))
            if previous is not None and previous >= order:
                raise RuntimeStateError("Noncanonical bound ability owners")
            abilities = []
            for _ in range(reader.count()):
                ability = {"spell": reader.string(), "displaced_inventory": _inventory(reader, version if version >= 97 else 82)}
                if version >= 111 and actor == result["player"]["reference"]:
                    remaining = reader.unpack("<d")
                    if remaining != 0:
                        ability["remaining_seconds"] = remaining
                abilities.append(ability)
            owners.append({"actor": actor, "abilities": abilities}); previous = order
        result["native_bound_abilities"] = owners
    if version >= 86:
        result["native_trap_contacts"] = [
            {"reference": reader.string(), "body_record": reader.unpack("<I"), "actor": reader.string()}
            for _ in range(reader.count())]
    if version >= 87:
        result["native_spell_casts"] = []
        for _ in range(reader.count()):
            cast = {"actor": reader.string(), "spell": reader.string(), "animation_group": reader.string()}
            for key in ("cost", "elapsed", "release_time", "duration"):
                cast[key] = reader.unpack("<f")
            flag = reader.unpack("<B")
            if flag > 1: raise RuntimeStateError("Invalid native spell release flag")
            cast["released"] = bool(flag)
            result["native_spell_casts"].append(cast)
    if version >= 88:
        result["next_magic_projectile"] = reader.unpack("<Q")
        result["native_magic_projectiles"] = []
        for _ in range(reader.count()):
            projectile = {"id": reader.unpack("<Q")}
            for key in ("caster", "source", "cell"):
                projectile[key] = reader.string()
            projectile["effect_code"] = reader.unpack("<I")
            projectile["magnitude"] = reader.unpack("<f")
            for key in ("position", "velocity"):
                projectile[key] = [reader.unpack("<f") for _ in range(3)]
            for key in ("distance", "maximum_distance"):
                projectile[key] = reader.unpack("<f")
            projectile["model"] = reader.string()
            if version >= 132 and (target := reader.string()) != "null":
                projectile["target"] = target
            result["native_magic_projectiles"].append(projectile)
    if version >= 89:
        result["daily_package_completions"] = [
            {"actor": reader.string(), "package": reader.string(), "day": _calendar(reader)}
            for _ in range(reader.count())]
    if version >= 91:
        result["package_waiting"] = []
        for _ in range(reader.count()):
            key = reader.string()
            flag = reader.unpack("<B")
            if flag > 1:
                raise RuntimeStateError("Invalid package waiting flag")
            result["package_waiting"].append({"package": key, "waiting": bool(flag)})
    if version >= 96:
        result["next_arrow_projectile"] = reader.unpack("<Q")
        result["native_arrow_projectiles"] = []
        for _ in range(reader.count()):
            arrow = {"id": reader.unpack("<Q")}
            for key in ("caster", "bow", "ammunition", "cell"):
                arrow[key] = reader.string()
            for key in ("position", "velocity"):
                arrow[key] = [reader.unpack("<f") for _ in range(3)]
            for key in ("damage", "gravity_factor", "distance", "maximum_distance"):
                arrow[key] = reader.unpack("<f")
            arrow["model"] = reader.string()
            if version >= 115:
                charged = reader.unpack("<B")
                if charged > 1:
                    raise RuntimeStateError("Invalid charged arrow flag")
                arrow["enchanted"] = bool(charged)
            if version >= 125:
                arrow["poison"] = reader.string()
            result["native_arrow_projectiles"].append(arrow)
    if version >= 106:
        present = reader.unpack("<B")
        if present > 1:
            raise RuntimeStateError("Invalid Player furniture presence flag")
        result["native_player_furniture"] = None
        if present:
            seat = {key: reader.string() for key in ("reference", "base", "cell")}
            seat["placement"] = _position(reader)
            for key, fmt in (("scale", "<f"), ("marker", "<B"), ("phase", "<B"), ("elapsed", "<f"), ("look_yaw", "<f")):
                seat[key] = reader.unpack(fmt)
            seat["actor_model"] = reader.string(); seat["model_hash"] = reader.string()
            seat["clip_hashes"] = [reader.string() for _ in range(3)]
            result["native_player_furniture"] = seat
    if version >= 110:
        books = {}
        previous = None
        for _ in range(reader.count()):
            base = reader.string()
            flag = reader.unpack("<B")
            order = _global_identity(base)
            if flag > 1 or (previous is not None and order <= previous):
                raise RuntimeStateError("Noncanonical quest book override")
            books[base] = bool(flag)
            previous = order
        result["quest_book_flags"] = books
    if version >= 137:
        item_values = {}
        previous = None
        for _ in range(reader.count()):
            base = reader.string()
            order = _global_identity(base)
            if previous is not None and order <= previous:
                raise RuntimeStateError("Noncanonical item value override")
            item_values[base] = reader.unpack("<i")
            previous = order
        result["item_values"] = item_values
    if version >= 114:
        result["player_scripted_abilities"] = [reader.string() for _ in range(reader.count())]
    if version >= 116:
        public_cells = {}
        previous = None
        for _ in range(reader.count()):
            cell = reader.string()
            flag = reader.unpack("<B")
            order = _global_identity(cell)
            if flag > 1 or (previous is not None and order <= previous):
                raise RuntimeStateError("Noncanonical cell public override")
            public_cells[cell] = bool(flag)
            previous = order
        result["cell_public_flags"] = public_cells
    if version >= 118:
        spells = {}
        previous = None
        for _ in range(reader.count()):
            spell = reader.string()
            known = reader.unpack("<B")
            order = _global_identity(spell)
            if known > 1 or (previous is not None and order <= previous):
                raise RuntimeStateError("Noncanonical player spell override")
            spells[spell] = bool(known)
            previous = order
        result["player_spell_overrides"] = spells
    if version >= 123:
        faction_flags = {}
        previous = None
        for _ in range(reader.count()):
            faction = reader.string()
            flags = reader.unpack("<B")
            order = _global_identity(faction)
            if previous is not None and order <= previous:
                raise RuntimeStateError("Noncanonical player faction flag order")
            faction_flags[faction] = flags
            previous = order
        result["player_faction_flags"] = faction_flags
    if version >= 127:
        cell_owners = {}
        previous = None
        for _ in range(reader.count()):
            cell, owner = reader.string(), reader.string()
            order = _global_identity(cell)
            if previous is not None and order <= previous:
                raise RuntimeStateError("Noncanonical cell owner override order")
            cell_owners[cell] = owner
            previous = order
        result["cell_owners"] = cell_owners
    if version >= 128:
        result["pending_interior_resets"] = [reader.string() for _ in range(reader.count())]
    if version >= 138:
        hidden = reader.unpack("<B")
        if hidden > 1:
            raise RuntimeStateError("Invalid hidden quest items flag")
        if hidden:
            result["hide_player_quest_items"] = True
    if version >= 139:
        names = {}
        previous = None
        for _ in range(reader.count()):
            cell, name = reader.string(), reader.string()
            order = _global_identity(cell)
            if previous is not None and order <= previous:
                raise RuntimeStateError("Noncanonical cell display name override order")
            names[cell] = name
            previous = order
        if names:
            result["cell_display_names"] = names
    _validate_basic_state(result)
    if reader.offset != len(payload):
        raise RuntimeStateError("TES4 runtime-state payload has trailing data")
    return result


def encode_payload(state: dict[str, Any]) -> bytes:
    version = state.get("schema_version")
    if version not in SUPPORTED_VERSIONS or state.get("profile") != "oblivion":
        raise RuntimeStateError("Unsupported TES4 runtime-state schema or profile")
    if version < 5 and state.get("detection_vectors"):
        raise RuntimeStateError("TES4 runtime-state version 1/2/3/4 cannot contain detection vectors")
    _validate_basic_state(state)
    writer = _Writer()
    writer.add(MAGIC)
    writer.pack("<I", version)
    writer.pack("<B", 2)
    writer.pack("<Q", int(state["next_dynamic_serial"]))
    writer.pack("<I", len(state["content"]))
    for item in state["content"]:
        writer.string(str(item["plugin"]).casefold())
        writer.string(str(item["fingerprint"]))
    clock = state["clock"]
    writer.pack("<i", int(clock["year"]))
    writer.pack("<i", int(clock["month"]))
    writer.pack("<i", int(clock["day"]))
    writer.pack("<d", float(clock["hour"]))
    writer.pack("<d", float(clock["time_scale"]))
    player = state["player"]
    _validate_inventory(player["inventory"], version, True)
    writer.string(str(player["reference"]))
    writer.string(str(player["cell"]))
    _write_position(writer, player["position"])
    actor_values = player["actor_values"]
    writer.pack("<I", len(actor_values))
    for name in sorted(actor_values):
        writer.string(name)
        writer.pack("<d", float(actor_values[name]))
    _write_inventory(writer, player["inventory"], version)
    if version >= 3:
        writer.string(str(player["name"]))
        writer.string(str(player["race"]))
        writer.string(str(player["class"]))
        writer.string(str(player.get("birthsign", "null")))
        writer.pack("<B", int(bool(player.get("female", False))))
        writer.pack("<B", int(player.get("character_generation_flags", 0)))
    if version >= 80:
        generation = player.get("character_generation")
        writer.pack("<B", int(generation is not None))
        if generation is not None:
            writer.pack("<B", int(generation["tracking"]))
            writer.pack("<B", int(generation["skill_uses"] is not None))
            if generation["skill_uses"] is not None:
                for value in generation["skill_uses"]:
                    writer.pack("<f", float(value))
            writer.string(generation["recommended_class"])
    if version >= 101:
        books = player.get("awarded_skill_books", [])
        writer.pack("<I", len(books))
        for book in sorted(books):
            writer.string(book)
    if version >= 133:
        face = player.get("appearance")
        writer.pack("<B", int(face is not None))
        if face is not None:
            writer.string(face["hair"])
            writer.string(face["eyes"])
            for component in face["hair_colour"]:
                writer.pack("<B", component)
            writer.pack("<f", face["hair_length"])
            for group in ("shape", "asymmetry", "texture"):
                for value in face[group]:
                    writer.pack("<f", value)
    globals_ = state["globals"]
    writer.pack("<I", len(globals_))
    for key in sorted(globals_):
        writer.string(key)
        _write_value(writer, globals_[key])
    references = sorted(state["references"], key=lambda item: item["key"])
    for reference in references:
        _validate_inventory(reference["inventory"], version, False)
    writer.pack("<I", len(references))
    for reference in references:
        writer.string(str(reference["key"]))
        writer.string(str(reference["base"]))
        writer.string(str(reference["cell"]))
        writer.pack("<B", int(bool(reference["enabled"])))
        writer.pack("<B", int(bool(reference["deleted"])))
        _write_position(writer, reference["position"])
        writer.pack("<B", int(reference["owner"] is not None))
        if reference["owner"] is not None:
            writer.string(str(reference["owner"]))
        writer.pack("<i", int(reference["lock_level"]))
        _write_inventory(writer, reference["inventory"], version)
        custom = reference["custom_state"]
        writer.pack("<I", len(custom))
        for name in sorted(custom):
            writer.string(name)
            _write_value(writer, custom[name])
        if version >= 29:
            draw = reference.get("actor_draw_state")
            writer.pack("<B", int(draw is not None))
            if draw is not None:
                writer.pack("<B", draw)

        if version >= 40:
            for name in ("item_condition", "item_charge"):
                extra = reference.get(name)
                writer.pack("<B", int(extra is not None))
                if extra is not None:
                    writer.pack("<f", extra)
        if version >= 104:
            writer.string(reference.get("weapon_poison") or "null")
        if version >= 135:
            writer.pack("<B", reference.get("soul_level", 0))
        if version >= 41:
            _write_ownership_extras(writer, reference)
        if version >= 47:
            _write_drop_relations(writer, reference)
    if version >= 2:
        writer.pack("<Q", int(state.get("script_event_sequence", 0)))
        scripts = sorted(state.get("script_instances", []), key=lambda item: (item["unit"], item["context"]))
        writer.pack("<I", len(scripts))
        for script in scripts:
            writer.string(str(script["unit"]))
            writer.string(str(script["context"]))
            writer.pack("<B", int(bool(script.get("on_load_fired", False))))
            writer.pack("<I", len(script["locals"]))
            for value in script["locals"]:
                _write_script_value(writer, value)
            if version >= 126:
                effect = script.get("timed_effect")
                writer.pack("<B", int(effect is not None))
                if effect is not None:
                    writer.string(effect["source"])
                    writer.pack("<d", effect["remaining_seconds"])
                    if version >= 132:
                        writer.string(effect.get("caster", "null"))
        quests = sorted(state.get("quests", []), key=lambda item: item["quest"])
        writer.pack("<I", len(quests))
        for quest in quests:
            writer.string(str(quest["quest"]))
            writer.pack("<i", int(quest["stage"]))
            writer.pack("<B", int(bool(quest["running"])) | (2 if quest.get("completed", False) else 0))
            completed = sorted(set(int(value) for value in quest["completed_stages"]))
            writer.pack("<I", len(completed))
            for stage in completed:
                writer.pack("<i", stage)
            if version >= 107:
                journal = quest.get("journal", [])
                writer.pack("<I", len(journal))
                for update in journal:
                    writer.pack("<i", update["stage"])
                    writer.pack("<B", update["unresolved"])
                    writer.pack("<I", len(update["entries"]))
                    for entry in update["entries"]:
                        writer.pack("<I", entry)
    if version >= 5:
        _validate_ai(state)
        rng_state = int(state.get("ai_rng_state", 1))
        if rng_state == 0:
            raise RuntimeStateError("TES4 runtime-state AI RNG state must be non-zero")
        writer.pack("<Q", rng_state)

        actors = sorted(state.get("actor_ai", []), key=lambda item: item["actor"])
        writer.pack("<I", len(actors))
        for actor in actors:
            _write_actor_ai(writer, actor, version)

        points = sorted(state.get("path_points", []), key=lambda item: (item["pathgrid"], int(item["node"])))
        writer.pack("<I", len(points))
        for point in points:
            writer.string(str(point["pathgrid"]))
            writer.pack("<I", int(point["node"]))
            writer.pack("<B", int(bool(point.get("enabled", True))))

        companions = sorted(
            state.get("companions", []), key=lambda item: (item["leader"], item["member"])
        )
        writer.pack("<I", len(companions))
        for relation in companions:
            writer.string(str(relation["leader"]))
            writer.string(str(relation["member"]))
            writer.string(str(relation.get("group", relation["leader"])))
            writer.string(str(relation.get("side_with", "null")))
            writer.pack("<i", int(relation.get("formation_index", -1)))

        mounts = sorted(state.get("mounts", []), key=lambda item: (item["horse"], item["rider"]))
        writer.pack("<I", len(mounts))
        for relation in mounts:
            writer.string(str(relation["horse"]))
            writer.string(str(relation["rider"]))
            writer.string(str(relation.get("owner", "null")))
            writer.string(str(relation.get("last_ridden", "null")))
            writer.pack("<B", int(bool(relation.get("mounted", False))))

        vectors = sorted(
            state.get("detection_vectors", []),
            key=lambda item: (item["observer"], item["target"]),
        )
        writer.pack("<I", len(vectors))
        for vector in vectors:
            writer.string(str(vector["observer"]))
            writer.string(str(vector["target"]))
            score = float(vector.get("score", 0.0))
            if not math.isfinite(score) or not 0.0 <= score <= 100.0:
                raise RuntimeStateError("Invalid TES4 runtime-state detection vector score")
            writer.pack("<d", score)
            writer.pack("<B", int(bool(vector.get("detected", False))))
            writer.pack("<B", int(bool(vector.get("line_of_sight", False))))
    if version >= 6:
        pending = state.get("pending_package_done", [])
        writer.pack("<I", len(pending))
        for event in pending:
            writer.string(event["actor"])
            writer.string(event["package"])
            if version >= 112:
                writer.pack("<B", event.get("kind", 0))
    if version >= 8:
        actions = state.get("physical_actions", {"next": 1, "pending": []})
        writer.pack("<Q", actions["next"])
        writer.pack("<I", len(actions["pending"]))
        for action in sorted(actions["pending"]):
            writer.pack("<Q", action)
    if version >= 9:
        actors = sorted(state.get("native_actor_values", []), key=lambda actor: actor["actor"])
        writer.pack("<I", len(actors))
        for actor in actors:
            writer.string(actor["actor"])
            writer.string(actor["base"])
            writer.pack("<B", actor["owner"])
            writer.pack("<B", actor["process"])
            for value in actor["values"]:
                writer.pack("<f", value[0])
                writer.pack("<B", sum(1 << i for i, modifier in enumerate(value[1:]) if modifier is not None))
                for modifier in value[1:]:
                    if modifier is not None:
                        writer.pack("<f", modifier)
            if version >= 25:
                knocked = actor.get("process_knocked_state")
                writer.pack("<B", knocked is not None)
                if knocked is not None:
                    writer.pack("<b", knocked)
            if version >= 26:
                action = actor.get("process_action")
                writer.pack("<B", action is not None)
                if action is not None:
                    writer.pack("<h", action)
            if version >= 82:
                alerted = actor.get("process_alerted")
                writer.pack("<B", int(alerted is not None))
                if alerted is not None: writer.pack("<B", int(alerted))
            if version >= 44:
                bounty = actor.get("bounty")
                writer.pack("<B", bounty is not None)
                if bounty is not None:
                    writer.pack("<f", bounty["normal"])
                    writer.pack("<f", bounty["shivering_isles"])
                    writer.pack("<B", bounty["player_in_shivering_isles"])
            if version >= 46:
                reputation = actor.get("reputation")
                writer.pack("<B", reputation is not None)
                if reputation is not None:
                    writer.pack("<i", reputation["fame"])
                    writer.pack("<i", reputation["infamy"])
                    accumulated = reputation["bounty_accumulator"]
                    writer.pack("<B", accumulated is not None)
                    if accumulated is not None:
                        writer.pack("<i", accumulated)
            if version >= 10:
                form_values = actor.get("player_form_values")
                writer.pack("<B", form_values is not None)
                if form_values is not None:
                    for value in form_values:
                        writer.pack("<i", value)
            if version >= 17:
                form_health = actor.get("nonplayer_form_health")
                writer.pack("<B", form_health is not None)
                if form_health is not None:
                    writer.pack("<i", form_health)
            if version >= 18:
                abilities = actor.get("passive_abilities")
                writer.pack("<B", abilities is not None)
                if abilities is not None:
                    writer.pack("<I", len(abilities))
                    for ability in abilities:
                        writer.string(ability["spell"])
                        if version >= 78:
                            writer.pack("<I", ability.get("spell_type", 4))
                        writer.pack("<I", len(ability["effects"]))
                        for effect in ability["effects"]:
                            index, code, av, magnitude = effect[:4]
                            writer.add(struct.pack("<IIIf", index, code, av, magnitude))
                            if version >= 19:
                                initial_magnitude = effect[4]
                                writer.pack("<B", initial_magnitude is not None)
                                if initial_magnitude is not None:
                                    writer.pack("<f", initial_magnitude)
            if version >= 79:
                contact_spells = actor.get("leveled_contact_spells")
                writer.pack("<B", contact_spells is not None)
                if contact_spells is not None:
                    writer.pack("<I", len(contact_spells))
                    for spell in contact_spells:
                        writer.string(spell)
            if version >= 70:
                paralysis = actor.get("melee_paralysis", [])
                writer.pack("<I", len(paralysis))
                for effect in paralysis:
                    writer.pack("<Q", effect["cause"])
                    writer.pack("<f", effect["duration"])
                    writer.pack("<f", effect["elapsed"])
                    writer.pack("<B", effect["applied"] | (effect["terminated"] << 1) | (effect["removed"] << 2))
            if version >= 92:
                food = actor.get("ingredient_restoration", [])
                writer.pack("<I", len(food))
                for effect in food:
                    writer.string(effect["ingredient"])
                    writer.pack("<f", effect["elapsed"])
                    if version >= 98:
                        writer.pack("<f", effect.get("magnitude", 5))
                        writer.pack("<f", effect.get("duration", 1))
                    if version >= 100:
                        writer.pack("<B", effect.get("actor_value", 10))
            if version >= 113:
                weakness = actor.get("fire_weakness", [])
                writer.pack("<I", len(weakness))
                for effect in weakness:
                    writer.string(effect["spell"])
                    writer.pack("<f", effect["magnitude"])
                    writer.pack("<f", effect["remaining"])
            if version >= 93:
                chameleon = actor.get("scroll_chameleon", [])
                writer.pack("<I", len(chameleon))
                for effect in chameleon:
                    writer.string(effect["scroll"])
                    writer.string(effect["enchantment"])
                    writer.pack("<f", effect["magnitude"])
                    writer.pack("<f", effect["elapsed"])
                    if version >= 132:
                        writer.pack("<f", effect["duration"])
            if version >= 94:
                potions = actor.get("potion_attribute_effects", [])
                writer.pack("<I", len(potions))
                for effect in potions:
                    writer.string(effect["potion"])
                    writer.pack("<f", effect["duration"])
                    writer.pack("<f", effect["elapsed"])
                    writer.pack("<I", len(effect["modifiers"]))
                    for modifier in effect["modifiers"]:
                        writer.pack("<B", modifier["attribute"])
                        writer.pack("<f", modifier["delta"])
            if version >= 95:
                powers = actor.get("used_powers", [])
                writer.pack("<I", len(powers))
                for power in powers:
                    writer.string(power["spell"])
                    writer.pack("<d", power["used_at"])
            if version >= 99:
                lights = actor.get("potion_light_effects", [])
                writer.pack("<I", len(lights))
                for effect in lights:
                    writer.string(effect["potion"])
                    writer.string(effect["light"])
                    writer.pack("<f", effect["magnitude"])
                    writer.pack("<f", effect["duration"])
                    writer.pack("<f", effect["elapsed"])
            if version >= 105:
                poisons = actor.get("weapon_poison_effects", [])
                writer.pack("<I", len(poisons))
                for effect in poisons:
                    writer.string(effect["poison"])
                    writer.string(effect["attacker"])
                    writer.pack("<f", effect["magnitude"])
                    writer.pack("<f", effect["duration"])
                    writer.pack("<f", effect["elapsed"])
            if version >= 134:
                timed_magic = actor.get("timed_magic", [])
                writer.pack("<I", len(timed_magic))
                for effect in timed_magic:
                    writer.string(effect["source"])
                    writer.pack("<B", effect["origin"])
                    for key in ("application", "code", "actor_value"):
                        writer.pack("<I", effect[key])
                    for key in ("magnitude", "duration", "elapsed"):
                        writer.pack("<f", effect[key])
            if version >= 117:
                modifiers = actor.get("melee_enchantment_modifiers", [])
                writer.pack("<I", len(modifiers))
                for effect in modifiers:
                    writer.string(effect["enchantment"])
                    writer.string(effect["other_actor"])
                    writer.pack("<B", effect["actor_value"])
                    writer.pack("<f", effect["delta"])
                    writer.pack("<f", effect["remaining"])
            if version >= 119:
                spells = actor.get("spell_chameleon", [])
                writer.pack("<I", len(spells))
                for effect in spells:
                    writer.string(effect["spell"])
                    writer.pack("<f", effect["magnitude"])
                    writer.pack("<f", effect["remaining"])
            if version >= 120:
                effect = actor.get("buoyancy")
                writer.pack("<B", effect is not None)
                if effect is not None:
                    writer.string(effect["spell"])
                    writer.pack("<f", effect["magnitude"])
                    writer.pack("<f", effect["remaining"])
            if version >= 121:
                effect = actor.get("frost_shell")
                writer.pack("<B", effect is not None)
                if effect is not None:
                    writer.string(effect["source"])
                    writer.pack("<f", effect["magnitude"])
                    writer.pack("<f", effect["remaining"])
            if version >= 124:
                effects = actor.get("fortify_effects", [])
                writer.pack("<I", len(effects))
                for effect in effects:
                    writer.string(effect["spell"])
                    writer.pack("<B", effect["actor_value"])
                    writer.pack("<f", effect["magnitude"])
                    writer.pack("<f", effect["remaining"])
    if version >= 11:
        bases = sorted(state.get("native_actor_bases", []), key=lambda base: base["base"])
        writer.pack("<I", len(bases))
        for base in bases:
            writer.string(base["base"])
            writer.pack("<B", base["kind"])
            writer.pack("<I", len(base["values"]))
            for av, storage, value in sorted(base["values"], key=lambda entry: entry[0]):
                writer.pack("<B", av)
                writer.pack("<B", storage)
                writer.pack("<i" if storage == 0 else "<f", value)
            if version >= 84:
                essential = base.get("essential")
                writer.pack("<B", 0 if essential is None else 2 if essential else 1)
            if version >= 90:
                factions = base.get("factions")
                writer.pack("<B", factions is not None)
                if factions is not None:
                    writer.pack("<I", len(factions))
                    for faction, rank in factions:
                        writer.string(faction)
                        writer.pack("<b", rank)
            if version >= 108:
                full_name, level = base.get("full_name"), base.get("level")
                writer.pack("<B", full_name is not None)
                if full_name is not None:
                    writer.string(full_name)
                writer.pack("<B", level is not None)
                if level is not None:
                    for fmt, value in zip(("<h", "<B", "<H", "<H"), level):
                        writer.pack(fmt, value)
            if version >= 129:
                combat_style = base.get("combat_style")
                writer.pack("<B", combat_style is not None)
                if combat_style is not None:
                    writer.string(combat_style)
            if version >= 131:
                actor_class = base.get("class")
                writer.pack("<B", actor_class is not None)
                if actor_class is not None:
                    writer.string(actor_class)
    if version >= 12:
        lives = sorted(state.get("native_actor_life", []), key=lambda life: life["actor"])
        writer.pack("<I", len(lives))
        for life in lives:
            writer.string(life["actor"])
            writer.string(life["base"])
            writer.pack("<B", life["phase"])
            writer.pack("<f", life["recovery_remaining"])
            writer.string(life["killer"])
        writer.pack("<Q", state.get("next_death_event", 1))
        events = state.get("pending_death_events", [])
        writer.pack("<I", len(events))
        for event in events:
            writer.pack("<Q", event["id"])
            writer.string(event["actor"])
            writer.string(event["killer"])
            if version >= 135:
                writer.pack("<B", int(event.get("soul_trapped", False)))
    if version >= 13:
        counts = sorted(state.get("native_death_counts", []), key=lambda item: item["base"])
        writer.pack("<I", len(counts))
        for entry in counts:
            writer.string(entry["base"])
            writer.pack("<H", entry["count"])
    if version >= 14:
        breath = sorted(state.get("native_actor_breath", []), key=lambda item: item["actor"])
        writer.pack("<I", len(breath))
        for entry in breath:
            writer.string(entry["actor"])
            writer.pack("<f", entry["remaining"])
    if version >= 15:
        engagements = sorted(state.get("native_combat_engagements", []), key=lambda item: (item["first"], item["second"]))
        writer.pack("<I", len(engagements))
        for entry in engagements:
            writer.string(entry["first"])
            writer.string(entry["second"])
    if version >= 16:
        writer.pack("<f", state.get("native_actor_manager_time", 0))
        times = sorted(state.get("native_actor_update_times", []), key=lambda item: item["actor"])
        writer.pack("<I", len(times))
        for entry in times:
            writer.string(entry["actor"])
            writer.pack("<f", entry["time"])
    if version >= 20:
        owners = sorted(state.get("physical_action_owners", []), key=lambda item: item["id"])
        writer.pack("<I", len(owners))
        for entry in owners:
            writer.pack("<Q", entry["id"])
            writer.string(entry["actor"])
    if version >= 21:
        melee_states = sorted(state.get("native_melee_states", []), key=lambda item: item["actor"])
        def write_melee_pose(pose):
            writer.pack("<f", pose["destination_frame"])
            writer.pack("<I", len(pose["tracks"]))
            for track in pose["tracks"]:
                writer.string(track["bone"])
                for value in (*track["translation"], *track["rotation"], track["scale"]):
                    writer.pack("<f", value)
                writer.pack("<B", track["priority"])

        def write_melee_reaction(reaction):
            writer.pack("<Q", reaction["contact_id"])
            writer.pack("<B", reaction["kind"])
            writer.string(reaction["animation_group"])
            writer.pack("<f", reaction["animation_time"])
            writer.pack("<B", int(reaction["started"]))
            timing = reaction["sequence_timing"]
            writer.pack("<B", int(timing["easing"]))
            for key in ("offset", "ease_start", "last_input"):
                value = timing[key]
                writer.pack("<B", int(value is not None))
                if value is not None:
                    writer.pack("<f", value)
            for key in ("ease_end", "weighted_time", "output_time"):
                writer.pack("<f", timing[key])
            retirement = reaction["retirement"]
            writer.pack("<B", int(retirement is not None))
            if retirement is not None:
                writer.pack("<f", retirement["duration"])
                writer.pack("<B", int(retirement["start_clock"] is not None))
                if retirement["start_clock"] is not None:
                    writer.pack("<f", retirement["start_clock"])
            if version >= 55: writer.pack("<B", int(reaction["inactive"]))
            if version >= 56:
                pose = reaction["pose_snapshot"]
                writer.pack("<B", int(pose is not None))
                if pose is not None:
                    write_melee_pose(pose)
        writer.pack("<I", len(melee_states))
        def write_melee_strike(strike):
            writer.pack("<Q", strike["id"])
            writer.pack("<B", strike["kind"])
            writer.string(strike["weapon_base"])
            writer.string(strike["animation_group"])
            writer.pack("<f", strike["playback_speed"])
            writer.pack("<f", strike["animation_time"])
            writer.pack("<B", int(strike["contact_committed"]))
            if version >= 22:
                writer.pack("<B", strike["ordinary_phase"])
            if version >= 23:
                timing = strike["sequence_timing"]
                writer.pack("<B", int(timing is not None))
                if timing is not None:
                    writer.pack("<B", int(timing["easing"]))
                    for key in ("offset", "ease_start", "last_input"):
                        value = timing[key]
                        writer.pack("<B", int(value is not None))
                        if value is not None:
                            writer.pack("<f", value)
                    for key in ("ease_end", "weighted_time", "output_time"):
                        writer.pack("<f", timing[key])
            if version >= 49:
                phase = strike["power_phase"]
                writer.pack("<B", int(phase is not None))
                if phase is not None:
                    writer.pack("<B", phase)
            if version >= 58:
                pose = strike["pose_snapshot"]
                writer.pack("<B", int(pose is not None))
                if pose is not None: write_melee_pose(pose)
            if version >= 60 and strike["kind"] == 7:
                span = strike["retirement"]
                writer.pack("<B", int(span is not None))
                if span is not None:
                    writer.pack("<f", span["duration"])
                    writer.pack("<B", int(span["start_clock"] is not None))
                    if span["start_clock"] is not None: writer.pack("<f", span["start_clock"])
                writer.pack("<B", int(strike["inactive"]))

        def write_retiring_sequences(sequences):
            writer.pack("<I", len(sequences))
            for sequence in sequences:
                writer.pack("<Q", sequence["contact_id"])
                writer.string(sequence["animation_group"])
                writer.pack("<f", sequence["animation_time"])
                timing = sequence["sequence_timing"]
                writer.pack("<B", int(timing["easing"]))
                for key in ("offset", "ease_start", "last_input"):
                    value = timing[key]
                    writer.pack("<B", int(value is not None))
                    if value is not None: writer.pack("<f", value)
                for key in ("ease_end", "weighted_time", "output_time"): writer.pack("<f", timing[key])
                retirement = sequence["retirement"]
                writer.pack("<f", retirement["duration"])
                writer.pack("<B", int(retirement["start_clock"] is not None))
                if retirement["start_clock"] is not None: writer.pack("<f", retirement["start_clock"])

        def write_passive_sequence(sequence):
            writer.pack("<B", 0 if sequence is None else 1 if "strike" in sequence else 2)
            if sequence is not None:
                if "strike" in sequence: write_melee_strike(sequence["strike"])
                else: write_melee_reaction(sequence["reaction"])

        def write_held_blocks(sequences):
            writer.pack("<I", len(sequences))
            for sequence in sequences:
                writer.string(sequence["animation_group"])
                writer.pack("<f", sequence["animation_time"])
                timing = sequence["sequence_timing"]
                writer.pack("<B", int(timing["easing"]))
                for key in ("offset", "ease_start", "last_input"):
                    value = timing[key]
                    writer.pack("<B", int(value is not None))
                    if value is not None: writer.pack("<f", value)
                for key in ("ease_end", "weighted_time", "output_time"): writer.pack("<f", timing[key])
                span = sequence["retirement"]
                writer.pack("<B", int(span is not None))
                if span is not None:
                    writer.pack("<f", span["duration"])
                    writer.pack("<B", int(span["start_clock"] is not None))
                    if span["start_clock"] is not None: writer.pack("<f", span["start_clock"])
                writer.pack("<B", int(sequence["inactive"]))
                pose = sequence["pose_snapshot"]
                writer.pack("<B", int(pose is not None))
                if pose is not None: write_melee_pose(pose)

        for entry in melee_states:
            writer.string(entry["actor"])
            control, strike = entry["input"], entry["strike"]
            writer.pack("<f", control["held_seconds"])
            for value in (int(control["input_held"]), int(control["prefer_left"]), control["queued"]):
                writer.pack("<B", value)
            if version >= 76: writer.pack("<B", int(control["require_release"]))
            writer.pack("<B", int(strike is not None))
            if strike is not None: write_melee_strike(strike)
            if version >= 28:
                intent = entry["ai_intent"]
                writer.pack("<B", int(intent is not None))
                if intent is not None:
                    writer.string(intent["target"])
                    writer.string(intent["style"])
            if version >= 54:
                reaction = entry["reaction"]
                writer.pack("<B", int(reaction is not None))
                if reaction is not None: write_melee_reaction(reaction)
            if version >= 55: write_retiring_sequences(entry["retiring_sequences"])
            if version >= 57:
                first_person = entry["first_person"]
                writer.pack("<B", int(first_person is not None))
                if first_person is not None:
                    writer.pack("<f", first_person["clock"])
                    reaction = first_person["reaction"]
                    writer.pack("<B", int(reaction is not None))
                    if reaction is not None: write_melee_reaction(reaction)
                    if version >= 58:
                        first_strike = first_person["strike"]
                        writer.pack("<B", int(first_strike is not None))
                        if first_strike is not None: write_melee_strike(first_strike)
                        write_retiring_sequences(first_person["retiring_sequences"])
            if version >= 59:
                write_passive_sequence(entry["passive_sequence"])
                if first_person is not None: write_passive_sequence(first_person["passive_sequence"])
            if version >= 61:
                write_held_blocks(entry["held_blocks"])
                if first_person is not None: write_held_blocks(first_person["held_blocks"])
            if version >= 77:
                dodge = entry.get('dodge')
                writer.pack('<B', int(dodge is not None))
                if dodge is not None:
                    writer.pack('<Q', dodge['action'])
                    writer.pack('<H', dodge['group'])
                    def write_dodge_view(view):
                        writer.string(view['group'])
                        for key in ('time', 'begin', 'end', 'rate'):
                            writer.pack('<f', view[key])
                    write_dodge_view(dodge['body'])
                    writer.pack('<B', int(dodge['first_person'] is not None))
                    if dodge['first_person'] is not None: write_dodge_view(dodge['first_person'])
    if version >= 23:
        clocks = sorted(state.get("native_animation_clocks", []), key=lambda item: item["actor"])
        writer.pack("<I", len(clocks))
        for entry in clocks:
            writer.string(entry["actor"])
            writer.pack("<f", entry["clock"])
    if version >= 27:
        writer.pack("<I", state.get("combat_rng_state", 1))
    if version >= 30:
        pulses = sorted(state.get("native_actor_knockback", []), key=lambda item: item["actor"])
        writer.pack("<I", len(pulses))
        for entry in pulses:
            writer.string(entry["actor"])
            for component in entry["acceleration"]:
                writer.pack("<f", component)
            writer.pack("<f", entry["remaining"])
    if version >= 71:
        idles = sorted(state.get("native_getup_idles", []), key=lambda item: item["actor"])
        writer.pack("<I", len(idles))
        for entry in idles:
            for field in ("actor", "base", "idle", "actor_model", "model", "asset_hash"):
                writer.string(entry[field])
    if version >= 72:
        graphs = sorted(state.get("native_getup_playback", []), key=lambda item: item["actor"])
        writer.pack("<I", len(graphs))
        def getup_optional(value):
            writer.pack("<B", value is not None)
            if value is not None: writer.pack("<f", value)
        for graph in graphs:
            writer.string(graph["actor"])
            for field in ("next_identity", "cached_sequence", "resident_sequence", "action_sequence"): writer.pack("<Q", graph[field])
            for request in graph["requests"]:
                writer.pack("<B", request is not None)
                if request is None: continue
                for field in ("id", "resource", "sequence"): writer.pack("<Q", request[field])
                writer.pack("<I", request["status"]); writer.pack("<B", request["actor_bound"])
            resources = sorted(graph["resources"], key=lambda entry: entry["id"])
            writer.pack("<I", len(resources))
            for resource in resources:
                writer.pack("<Q", resource["id"])
                for field in ("base", "idle", "actor_model", "model", "asset_hash"): writer.string(resource[field])
            sequences = sorted(graph["sequences"], key=lambda entry: entry["id"])
            writer.pack("<I", len(sequences))
            for sequence in sequences:
                writer.pack("<Q", sequence["id"]); writer.pack("<Q", sequence["resource"])
                for field in ("managed", "started", "inactive"): writer.pack("<B", sequence[field])
                timing = sequence["timing"]; writer.pack("<B", timing["easing"])
                for field in ("offset", "ease_start", "last_input"): getup_optional(timing[field])
                for field in ("ease_end", "weighted_time", "output_time"): writer.pack("<f", timing[field])
                getup_optional(sequence["transition_frame"])
                writer.pack("<B", sequence["pose_snapshot"] is not None)
                if sequence["pose_snapshot"] is not None: write_melee_pose(sequence["pose_snapshot"])
                retirement = sequence["retirement"]
                writer.pack("<B", retirement is not None)
                if retirement is not None:
                    writer.pack("<f", retirement["duration"]); getup_optional(retirement["start_clock"])
            if version >= 73:
                selections = sorted(graph["request_selections"], key=lambda entry: entry["request"])
                writer.pack("<I", len(selections))
                for selection in selections:
                    writer.pack("<Q", selection["request"])
                    for field in ("base", "idle", "actor_model", "model", "asset_hash"): writer.string(selection[field])
            if version >= 74:
                pending_requests = sorted(graph["pending_requests"], key=lambda entry: entry["request"])
                writer.pack("<I", len(pending_requests))
                for pending in pending_requests:
                    writer.pack("<Q", pending["request"])
                    for field in ("base", "idle", "actor_model", "model"): writer.string(pending[field])
                    writer.pack("<B", pending["load_pending"])
            if version >= 75:
                hit = graph["physical_hit"]; writer.pack("<B", hit is not None)
                if hit is not None:
                    writer.pack("<Q", hit["cause"])
                    for value in [*hit["source_position"], hit["force"], hit["started_hour"]]: writer.pack("<f", value)
                    writer.pack("<B", hit["applied"])
    for collection, owner_field in (([("native_actor_ragdolls", "actor")]
            + ([("native_animated_references", "reference")] if version >= 85 else [])) if version >= 31 else []):
        ragdolls = sorted(state.get(collection, []), key=lambda item: item[owner_field])
        writer.pack("<I", len(ragdolls))
        for entry in ragdolls:
            for field in [owner_field, "base", "model", "asset_hash"]:
                writer.string(entry[field])
            writer.pack("<I", len(entry["bodies"]))
            for body in entry["bodies"]:
                writer.pack("<I", body["record"])
                writer.pack("<I", body["node_record"])
                for field in ["rotation", "position", "linear_velocity", "angular_velocity"]:
                    for value in body[field]:
                        writer.pack("<f", value)
                if version >= 32:
                    writer.pack("<B", int("native_packed_velocity" in body))
                    if "native_packed_velocity" in body:
                        for field in ("linear", "angular"):
                            for value in body["native_packed_velocity"][field]:
                                writer.pack("<f", value)
                if version >= 33:
                    writer.pack("<B", int("native_motion" in body))
                    if "native_motion" in body:
                        writer.pack("<B", body["native_motion"])
            if version >= 34:
                writer.pack("<B", int("native_blends" in entry))
                if "native_blends" in entry:
                    writer.pack("<I", len(entry["native_blends"]))
                    for blend in entry["native_blends"]:
                        writer.pack("<I", blend["body_record"])
                        writer.pack("<H", blend["collision_flags"])
                        writer.pack("<I", blend["requested_motion"])
                        writer.pack("<f", blend["hierarchy_gain"])
                        writer.pack("<f", blend["velocity_gain"])
                        if version >= 51:
                            writer.pack("<B", int("registration" in blend))
                            if "registration" in blend:
                                registration = blend["registration"]
                                writer.pack("<i", registration["counter"])
                                writer.pack("<B", int(registration["remembered_world_owner"]))
            if version >= 35:
                writer.pack("<B", int("native_controllers" in entry))
                if "native_controllers" in entry:
                    def target_node(node):
                        writer.pack("<B", int(node is not None))
                        if node is not None: writer.pack("<I", node)
                    def common_state(value):
                        writer.pack("<H", value["timing"]["flags"])
                        for field in ("frequency", "phase", "start_key", "stop_key"): writer.pack("<f", value["timing"][field])
                        for field in ("start_time", "previous_time", "elapsed"): writer.pack("<f", value["clock"][field])
                    controls = entry["native_controllers"]
                    writer.pack("<I", len(controls["blends"]))
                    for controller in controls["blends"]:
                        writer.pack("<I", controller["record"]); writer.pack("<I", controller["attached_node"])
                        target_node(controller["target_node"]); value = controller["state"]; common_state(value)
                        writer.pack("<I", value["cursor"])
                        writer.pack("<f", value["cached_gains"]["hierarchy"]); writer.pack("<f", value["cached_gains"]["velocity"])
                        writer.pack("<I", value["setup_state"]); writer.pack("<I", len(value["keys"]))
                        for key in value["keys"]:
                            for field in ("time", "hierarchy_gain", "velocity_gain"): writer.pack("<f", key[field])
                    writer.pack("<I", len(controls["velocities"]))
                    for controller in controls["velocities"]:
                        writer.pack("<I", controller["attached_node"]); target_node(controller["target_node"])
                        writer.pack("<B", int(controller["precedes_blend"])); value = controller["state"]; common_state(value)
                        for component in value["force_vector"]: writer.pack("<f", component)
                        writer.pack("<f", value["frame_delta"])
            if version >= 50:
                writer.pack("<B", int("world_registration" in entry))
                if "world_registration" in entry:
                    for field in ("bodies", "constraints"):
                        records = entry["world_registration"][field]
                        writer.pack("<I", len(records))
                        for record in records: writer.pack("<I", record)
            if version >= 52:
                writer.pack("<B", int("internal_filters" in entry))
                if "internal_filters" in entry:
                    writer.pack("<I", len(entry["internal_filters"]))
                    for value in entry["internal_filters"]:
                        writer.pack("<I", value["body_record"])
                        writer.pack("<I", value["packed_filter"])
    if version >= 36:
        writer.pack("<B", int("native_physical_blend_time_cache" in state))
        if "native_physical_blend_time_cache" in state:
            cache = state["native_physical_blend_time_cache"]
            writer.pack("<I", cache["cycle"])
            for field in ("stop_key", "start_key", "key_time", "result"):
                writer.pack("<f", cache[field])
    if version >= 37:
        writer.pack("<B", int("native_player_bow_timer" in state))
        if "native_player_bow_timer" in state:
            writer.pack("<f", state["native_player_bow_timer"])
    if version >= 38:
        bows = sorted(state.get("native_bow_states", []), key=lambda bow: bow["actor"])
        writer.pack("<I", len(bows))
        for bow in bows:
            writer.string(bow["actor"]); writer.pack("<Q", bow["id"])
            for field in ("bow_base", "ammo_base", "animation_group"): writer.string(bow[field])
            writer.pack("<f", bow["playback_rate"]); writer.pack("<B", bow["phase"])
            writer.pack("<f", bow["sequence_offset"])
            for time in bow["key_times"]: writer.pack("<f", time)
            writer.pack("<h", bow["action"]); writer.pack("<B", int(bow["release_committed"]))
            if version >= 39: writer.pack("<B", int(bow["player_hold_latched"]))
    if version >= 42:
        crime_io.write(writer, state.get("native_crime", crime_io.empty_state()), version=version)
    if version >= 53:
        # Match FormKey's kind/namespace/value tuple order. Sorting the raw
        # string compares the ':' delimiter against namespace punctuation.
        weapons = sorted(state.get("native_loose_weapons", []), key=lambda item: tuple(item["reference"].split(":")))
        writer.pack("<I", len(weapons))
        for entry in weapons:
            for field in ("reference", "base", "model", "asset_hash"):
                writer.string(entry[field])
            writer.pack("<f", entry["physical_scale"])
            writer.pack("<H", entry["scene_collision_flags"])
            def write_loose_body(body):
                writer.pack("<I", body["record"])
                writer.pack("<I", body["node_record"])
                for field in ("rotation", "position", "linear_velocity", "angular_velocity"):
                    for value in body[field]: writer.pack("<f", value)
                for field in ("linear", "angular"):
                    for value in body["native_packed_velocity"][field]: writer.pack("<f", value)
                writer.pack("<B", body["native_motion"])
            write_loose_body(entry["body"])
            writer.pack("<B", int("root_local" in entry))
            if "root_local" in entry:
                root = entry["root_local"]
                for field in ("rotation", "position"):
                    for value in root[field]: writer.pack("<f", value)
                writer.pack("<f", root["scale"])
            if version >= 103:
                extra = entry.get("additional_bodies", [])
                writer.pack("<I", len(extra))
                for body in extra: write_loose_body(body)
    if version >= 62:
        movement = state.get("native_movement")
        writer.pack("<B", int(movement is not None))
        if movement is not None:
            writer.pack("<B", int(movement["discard_movements"]))
            actors = sorted(movement["actors"], key=lambda entry: tuple(entry["actor"].split(":")))
            writer.pack("<I", len(actors))
            for entry in actors:
                for field in ("actor", "base", "standing_on"): writer.string(entry[field])
                for field in ("position", "previous_position"):
                    for value in entry[field]: writer.pack("<d", value)
                for field in ("simulation_position", "velocity", "position_offset", "inertia", "last_stuck_position"):
                    for value in entry[field]: writer.pack("<f", value)
                writer.pack("<I", entry["stuck_frames"])
                for field in ("on_ground", "on_slope", "walking_on_water", "skip_simulation", "active",
                              "collision_mode", "collision_body", "can_water_walk"):
                    writer.pack("<B", int(entry[field]))
                if version >= 63:
                    adjusted = entry["position_adjusted"]
                    writer.pack("<B", int(adjusted is not None))
                    if adjusted is not None: writer.pack("<B", int(adjusted))
    if version >= 64:
        spoken = sorted(state.get("spoken_dialogue_infos", []), key=lambda key: tuple(key.split(":")))
        writer.pack("<I", len(spoken))
        for info in spoken:
            writer.string(info)
    if version >= 65:
        friendly = sorted(state.get("ignore_friendly_hits", {}).items(), key=lambda item: tuple(item[0].split(":")))
        writer.pack("<I", len(friendly))
        for key, ignored in friendly:
            writer.string(key)
            writer.pack("<B", int(ignored))
    if version >= 66:
        modifiers = sorted(state.get("disposition_modifiers", []),
                           key=lambda entry: (tuple(entry["actor"].split(":")), tuple(entry["target"].split(":"))))
        writer.pack("<I", len(modifiers))
        for entry in modifiers:
            writer.string(entry["actor"])
            writer.string(entry["target"])
            writer.pack("<i", entry["value"])
    if version >= 67:
        counters = sorted(state.get("friend_hit_counters", {}).items(), key=lambda item: tuple(item[0].split(":")))
        writer.pack("<I", len(counters))
        for owner, entries in counters:
            writer.string(owner)
            writer.pack("<I", len(entries))
            for entry in entries:
                writer.string(entry["target"])
                writer.pack("<H", entry["count"])
                writer.pack("<f", entry["elapsed"])
    if version >= 68:
        controllers = sorted(state.get("combat_controllers", {}).items(), key=lambda item: tuple(item[0].split(":")))
        writer.pack("<I", len(controllers))
        for owner, entries in controllers:
            writer.string(owner)
            writer.pack("<I", len(entries))
            for entry in entries:
                writer.string(entry["target"])
                writer.pack("<i", entry["priority"])
                writer.pack("<B", entry["marker"])
                writer.pack("<f", entry["value_0c"])
                writer.pack("<f", entry["value_10"])
    if version >= 81:
        reactions = sorted(state.get("faction_reactions", []),
                           key=lambda e: (tuple(e["from"].split(":")), tuple(e["to"].split(":"))))
        writer.pack("<I", len(reactions))
        for entry in reactions:
            writer.string(entry["from"])
            writer.string(entry["to"])
            writer.pack("<i", entry["value"])
    if version >= 83:
        owners = sorted(state.get("native_bound_abilities", []), key=lambda row: tuple(row["actor"].split(":")))
        writer.pack("<I", len(owners))
        for owner in owners:
            writer.string(owner["actor"]); writer.pack("<I", len(owner["abilities"]))
            for ability in owner["abilities"]:
                writer.string(ability["spell"])
                _write_inventory(writer, ability.get("displaced_inventory", []), version if version >= 97 else 82)
                if version >= 111 and owner["actor"] == state["player"]["reference"]:
                    writer.pack("<d", ability.get("remaining_seconds", 0))
    if version >= 86:
        contacts = state.get("native_trap_contacts", [])
        writer.pack("<I", len(contacts))
        for contact in contacts:
            writer.string(contact["reference"])
            writer.pack("<I", contact["body_record"])
            writer.string(contact["actor"])
    if version >= 87:
        casts = state.get("native_spell_casts", [])
        writer.pack("<I", len(casts))
        for cast in casts:
            writer.string(cast["actor"]); writer.string(cast["spell"]); writer.string(cast["animation_group"])
            for key in ("cost", "elapsed", "release_time", "duration"):
                writer.pack("<f", cast[key])
            writer.pack("<B", cast["released"])
    if version >= 88:
        writer.pack("<Q", state.get("next_magic_projectile", 1))
        projectiles = state.get("native_magic_projectiles", [])
        writer.pack("<I", len(projectiles))
        for projectile in projectiles:
            writer.pack("<Q", projectile["id"])
            for key in ("caster", "source", "cell"):
                writer.string(projectile[key])
            writer.pack("<I", projectile["effect_code"])
            writer.pack("<f", projectile["magnitude"])
            for key in ("position", "velocity"):
                for value in projectile[key]:
                    writer.pack("<f", value)
            for key in ("distance", "maximum_distance"):
                writer.pack("<f", projectile[key])
            writer.string(projectile["model"])
            if version >= 132:
                writer.string(projectile.get("target", "null"))
    if version >= 89:
        entries = state.get("daily_package_completions", [])
        writer.pack("<I", len(entries))
        for entry in entries:
            writer.string(entry["actor"]); writer.string(entry["package"])
            _write_calendar(writer, entry["day"])
    if version >= 91:
        entries = state.get("package_waiting", [])
        writer.pack("<I", len(entries))
        for entry in entries:
            writer.string(entry["package"])
            writer.pack("<B", entry["waiting"])
    if version >= 96:
        writer.pack("<Q", state.get("next_arrow_projectile", 1))
        arrows = state.get("native_arrow_projectiles", [])
        writer.pack("<I", len(arrows))
        for arrow in arrows:
            writer.pack("<Q", arrow["id"])
            for key in ("caster", "bow", "ammunition", "cell"):
                writer.string(arrow[key])
            for key in ("position", "velocity"):
                for value in arrow[key]:
                    writer.pack("<f", value)
            for key in ("damage", "gravity_factor", "distance", "maximum_distance"):
                writer.pack("<f", arrow[key])
            writer.string(arrow["model"])
            if version >= 115:
                writer.pack("<B", arrow["enchanted"])
            if version >= 125:
                writer.string(arrow["poison"])
    if version >= 106:
        seat = state.get("native_player_furniture")
        writer.pack("<B", seat is not None)
        if seat is not None:
            for key in ("reference", "base", "cell"):
                writer.string(seat[key])
            _write_position(writer, seat["placement"])
            for key, fmt in (("scale", "<f"), ("marker", "<B"), ("phase", "<B"), ("elapsed", "<f"), ("look_yaw", "<f")):
                writer.pack(fmt, seat[key])
            writer.string(seat["actor_model"]); writer.string(seat["model_hash"])
            for h in seat["clip_hashes"]:
                writer.string(h)
    if version >= 110:
        books = state.get("quest_book_flags", {})
        writer.pack("<I", len(books))
        for base in sorted(books, key=_global_identity):
            writer.string(base)
            writer.pack("<B", books[base])
    if version >= 137:
        item_values = state.get("item_values", {})
        writer.pack("<I", len(item_values))
        for base in sorted(item_values, key=_global_identity):
            writer.string(base)
            writer.pack("<i", item_values[base])
    if version >= 114:
        abilities = state.get("player_scripted_abilities", [])
        writer.pack("<I", len(abilities))
        for spell in abilities:
            writer.string(spell)
    if version >= 116:
        public_cells = state.get("cell_public_flags", {})
        writer.pack("<I", len(public_cells))
        for cell in sorted(public_cells, key=_global_identity):
            writer.string(cell)
            writer.pack("<B", public_cells[cell])
    if version >= 118:
        spells = state.get("player_spell_overrides", {})
        writer.pack("<I", len(spells))
        for spell in sorted(spells, key=_global_identity):
            writer.string(spell)
            writer.pack("<B", spells[spell])
    if version >= 123:
        faction_flags = state.get("player_faction_flags", {})
        writer.pack("<I", len(faction_flags))
        for faction in sorted(faction_flags, key=_global_identity):
            writer.string(faction)
            writer.pack("<B", faction_flags[faction])
    if version >= 127:
        cell_owners = state.get("cell_owners", {})
        writer.pack("<I", len(cell_owners))
        for cell in sorted(cell_owners, key=_global_identity):
            writer.string(cell)
            writer.string(cell_owners[cell])
    if version >= 128:
        pending_resets = state.get("pending_interior_resets", [])
        writer.pack("<I", len(pending_resets))
        for cell in pending_resets:
            writer.string(cell)
    if version >= 138:
        writer.pack("<B", state.get("hide_player_quest_items", False))
    if version >= 139:
        names = state.get("cell_display_names", {})
        writer.pack("<I", len(names))
        for cell in sorted(names, key=_global_identity):
            writer.string(cell)
            writer.string(names[cell])
    return writer.finish()


def _save_records(data: bytes):
    """Walk all record/subrecord bounds, including opaque non-native bodies."""
    offset = 0
    while offset < len(data):
        if offset + 16 > len(data):
            raise RuntimeStateError("Truncated OpenMW save record header")
        name = data[offset : offset + 4]
        size = struct.unpack_from("<I", data, offset + 4)[0]
        end = offset + 16 + size
        if end > len(data):
            raise RuntimeStateError(f"Truncated OpenMW save record {name!r}")
        sub = offset + 16
        subrecords = []
        while sub < end:
            if sub + 8 > end:
                raise RuntimeStateError(f"Truncated OpenMW save subrecord header in {name!r}")
            sub_name = data[sub : sub + 4]
            sub_size = struct.unpack_from("<I", data, sub + 4)[0]
            sub_end = sub + 8 + sub_size
            if sub_end > end:
                raise RuntimeStateError(f"OpenMW save subrecord exceeds record bounds in {name!r}")
            subrecords.append((sub_name, sub, sub_end))
            sub = sub_end
        yield offset, end, name, subrecords
        offset = end


def read_journal(data: bytes) -> tuple[str | None, dict[tuple[str, int, int], tuple[int, int, int]]]:
    """Read the optional UI record separately from the native quest state.

    Keys are the quest, stage and authored entry ordinal. Dates are day,
    zero-based month and year. Older saves can have tracking alone.
    """
    records = [subs for _, _, name, subs in _save_records(data) if name == b"TQST"]
    if not records:
        return None, {}
    if len(records) != 1 or not records[0] or records[0][0][0] != b"ID__":
        raise RuntimeStateError("Invalid tracked quest record")
    (_, start, end), *fields = records[0]
    tracked = data[start + 8:end].decode()
    dates = {}
    for index in range(0, len(fields), 4):
        group = fields[index:index + 4]
        if [tag for tag, _, _ in group] != [b"QID_", b"STGE", b"NOTE", b"DATE"]:
            raise RuntimeStateError("Malformed dated journal entry")
        source, stage, ordinal, date = [data[pos + 8:stop] for _, pos, stop in group]
        if not source.startswith(b"content:") or (len(stage), len(ordinal), len(date)) != (4, 4, 12):
            raise RuntimeStateError("Invalid dated journal entry")
        key = source.decode(), struct.unpack("<i", stage)[0], struct.unpack("<I", ordinal)[0]
        day, month, year = struct.unpack("<iii", date)
        if key in dates or not 1 <= day <= 31 or not 0 <= month < 12:
            raise RuntimeStateError("Duplicate or invalid journal date")
        dates[key] = day, month, year
    return (None if tracked == "null" else tracked), dates


def _find_runtime_record(data: bytes) -> tuple[int, int, int, bytes]:
    found = None
    native_version = None
    profile = None
    for offset, end, name, subrecords in _save_records(data):
        if name == b"SAVE":
            if profile is not None:
                raise RuntimeStateError("Duplicate OpenMW SAVE profile record")
            profile = {}
            for sub_name, sub, sub_end in subrecords:
                if sub_name in (b"GPRO", b"T4VR"):
                    if sub_name in profile:
                        raise RuntimeStateError(f"Duplicate SAVE profile tag {sub_name!r}")
                    profile[sub_name] = data[sub + 8 : sub_end]
        elif name == b"T4ST":
            if found is not None:
                raise RuntimeStateError("Duplicate OpenMW T4ST record")
            payload = bytearray()
            version = None
            for index, (sub_name, sub, sub_end) in enumerate(subrecords):
                value = data[sub + 8 : sub_end]
                if index == 0 and sub_name == b"VERS" and len(value) == 4:
                    version = struct.unpack("<I", value)[0]
                elif index > 0 and sub_name == b"DATA":
                    if len(value) > MAX_PAYLOAD - len(payload):
                        raise RuntimeStateError("TES4 runtime-state payload exceeds the size limit")
                    payload.extend(value)
                else:
                    raise RuntimeStateError(f"Invalid or out-of-order T4ST subrecord {sub_name!r}")
            if version not in SUPPORTED_VERSIONS:
                raise RuntimeStateError(f"Unsupported T4ST record version {version}")
            if len(payload) < len(MAGIC) + 4:
                raise RuntimeStateError("Truncated TES4 runtime-state payload")
            if struct.unpack_from("<I", payload, len(MAGIC))[0] != version:
                raise RuntimeStateError("T4ST record version does not match its payload")
            native_version = version
            found = offset, end, end - offset - 16, bytes(payload)
    if found is None:
        raise RuntimeStateError("OpenMW save has no T4ST record")
    # Envelope-only fixtures remain supported. A real SAVE profile, when
    # present, must declare the same native ownership and schema as the engine.
    if profile is not None:
        game_profile = profile.get(b"GPRO", b"morrowind").split(b"\0", 1)[0].lower()
        if game_profile not in (b"oblivion", b"tes4"):
            raise RuntimeStateError("T4ST record has a foreign SAVE game profile")
        version_tag = profile.get(b"T4VR", b"")
        if len(version_tag) != 4 or struct.unpack("<I", version_tag)[0] != native_version:
            raise RuntimeStateError("SAVE profile runtime-state version does not match T4ST")
    return found


def load_save(path: Path) -> dict[str, Any]:
    return decode_payload(_find_runtime_record(path.read_bytes())[3])



def _upgrade_drop_relations(state: dict[str, Any]) -> None:
    for reference in state.get("references", []):
        _validate_drop_relations(reference, state.get("schema_version", 1))
        reference.setdefault("dropper", None)
        reference.setdefault("dropped_items", None)


def _upgrade_reference_item_extras(state: dict[str, Any]) -> None:
    for reference in state.get("references", []):
        poison = reference.get("weapon_poison")
        if poison is not None and (not _weapon_poison_key(poison, state.get("schema_version", 1))):
            raise RuntimeStateError("Invalid loose weapon coating")
        reference.setdefault("weapon_poison", None)
        for name in ("item_condition", "item_charge"):
            if state.get("schema_version", 1) < 40 and reference.get(name) is not None:
                raise RuntimeStateError("Legacy TES4 save cannot carry loose item extras")
            reference.setdefault(name, None)


def _upgrade_actor_draw(state: dict[str, Any]) -> None:
    for reference in state.get("references", []):
        if state.get("schema_version", 1) < 29 and reference.get("actor_draw_state") is not None:
            raise RuntimeStateError("Legacy TES4 save cannot carry native actor draw state")
        reference.setdefault("actor_draw_state", None)


def _upgrade_actor_knockback(state: dict[str, Any]) -> None:
    if state.get("schema_version", 1) < 30 and state.get("native_actor_knockback"):
        raise RuntimeStateError("Legacy TES4 save cannot carry native actor knockback")
    state.setdefault("native_actor_knockback", [])
    if state.get("schema_version", 1) < 71 and state.get("native_getup_idles"):
        raise RuntimeStateError("Legacy TES4 save cannot carry selected GetUp IDLE ownership")
    state.setdefault("native_getup_idles", [])
    if state.get("schema_version", 1) < 72 and state.get("native_getup_playback"):
        raise RuntimeStateError("Legacy TES4 save cannot carry GetUp playback")
    state.setdefault("native_getup_playback", [])
    for graph in state["native_getup_playback"]:
        if state.get("schema_version", 1) < 73 and graph.get("request_selections"):
            raise RuntimeStateError("Legacy TES4 save cannot carry GetUp request selections")
        graph.setdefault("request_selections", [])
        if state.get("schema_version", 1) < 74 and graph.get("pending_requests"):
            raise RuntimeStateError("Legacy TES4 save cannot carry pending GetUp requests")
        graph.setdefault("pending_requests", [])
        if state.get("schema_version", 1) < 75 and graph.get("physical_hit") is not None:
            raise RuntimeStateError("Legacy TES4 save cannot carry an owned physical hit")
        graph.setdefault("physical_hit", None)
    if state.get("schema_version", 1) < 31 and state.get("native_actor_ragdolls"):
        raise RuntimeStateError("Legacy TES4 save cannot carry native actor ragdolls")
    state.setdefault("native_actor_ragdolls", [])
    if state.get("schema_version", 1) < 85 and state.get("native_animated_references"):
        raise RuntimeStateError("Cannot infer animated reference bodies from an older schema")
    state.setdefault("native_animated_references", [])
    if state.get("schema_version", 1) < 86 and state.get("native_trap_contacts"):
        raise RuntimeStateError("Cannot infer trap contacts from an older schema")
    state.setdefault("native_trap_contacts", [])
    if state.get("schema_version", 1) < 87 and state.get("native_spell_casts"):
        raise RuntimeStateError("Cannot infer pending casts from an older schema")
    state.setdefault("native_spell_casts", [])
    if state.get("schema_version", 1) < 88 and (state.get("native_magic_projectiles")
            or state.get("next_magic_projectile", 1) != 1):
        raise RuntimeStateError("Cannot infer magic projectiles from an older schema")
    state.setdefault("native_magic_projectiles", [])
    state.setdefault("next_magic_projectile", 1)
    if state.get("schema_version", 1) < 89 and state.get("daily_package_completions"):
        raise RuntimeStateError("Cannot infer daily package history from an older schema")
    state.setdefault("daily_package_completions", [])
    if state.get("schema_version", 1) < 91 and state.get("package_waiting"):
        raise RuntimeStateError("Cannot infer package waiting overrides from an older schema")
    state.setdefault("package_waiting", [])
    if state.get("schema_version", 1) < 96 and (state.get("native_arrow_projectiles")
            or state.get("next_arrow_projectile", 1) != 1):
        raise RuntimeStateError("Cannot infer native arrow flight from an older schema")
    arrows = state.setdefault("native_arrow_projectiles", [])
    if state.get("schema_version", 1) < 115:
        for arrow in arrows:
            if arrow.get("enchanted", False):
                raise RuntimeStateError("Legacy arrows cannot carry bow enchantments")
            arrow["enchanted"] = False
    if state.get("schema_version", 1) < 125:
        for arrow in arrows:
            if arrow.get("poison", "null") != "null":
                raise RuntimeStateError("Legacy arrows cannot carry a poison")
            arrow["poison"] = "null"
    state.setdefault("next_arrow_projectile", 1)


def _upgrade_loose_weapons(state: dict[str, Any]) -> None:
    if state.get("schema_version", 1) < 53 and state.get("native_loose_weapons"):
        raise RuntimeStateError("Legacy TES4 save cannot carry native loose weapon physics")
    state.setdefault("native_loose_weapons", [])


def _upgrade_movement(state: dict[str, Any]) -> None:
    if state.get("schema_version", 1) < 62 and state.get("native_movement") is not None:
        raise RuntimeStateError("Legacy TES4 save cannot carry actor movement history")
    state.setdefault("native_movement", None)
    if state.get("schema_version", 1) < 63 and state["native_movement"] is not None:
        for actor in state["native_movement"]["actors"]:
            if "position_adjusted" in actor:
                raise RuntimeStateError("Legacy TES4 save cannot carry mechanics position adjustment")
            actor["position_adjusted"] = None


def _upgrade_bow_states(state: dict[str, Any]) -> None:
    if state.get("schema_version", 1) < 38 and state.get("native_bow_states"):
        raise RuntimeStateError("Legacy TES4 save cannot carry owned bow playback")
    state.setdefault("native_bow_states", [])
    if state.get("schema_version", 1) < 39:
        for bow in state["native_bow_states"]:
            if bow.get("player_hold_latched", False):
                raise RuntimeStateError("Legacy TES4 save cannot carry a Player bow hold latch")
            bow["player_hold_latched"] = False


def _upgrade_melee_ai(state: dict[str, Any]) -> None:
    if state.get("schema_version", 1) < 28:
        for entry in state.get("native_melee_states", []):
            if entry.get("ai_intent") is not None:
                raise RuntimeStateError("Legacy TES4 save cannot carry melee AI intent")
            entry["ai_intent"] = None


def _upgrade_melee_timing(state: dict[str, Any]) -> None:
    if state.get("schema_version", 1) < 23:
        for entry in state.get("native_melee_states", []):
            if entry["strike"] is not None:
                entry["strike"]["sequence_timing"] = None
        state.setdefault("native_animation_clocks", [])


def _upgrade_melee_phases(state: dict[str, Any]) -> None:
    if state.get("schema_version", 1) < 22:
        for entry in state.get("native_melee_states", []):
            if entry["strike"] is not None:
                entry["strike"]["ordinary_phase"] = 0


def _upgrade_melee_reactions(state: dict[str, Any]) -> None:
    if state.get("schema_version", 1) < 54:
        for entry in state.get("native_melee_states", []):
            if entry.get("reaction") is not None:
                raise RuntimeStateError("Legacy TES4 save cannot carry owned melee reactions")
            entry["reaction"] = None


def _upgrade_melee_retirement(state: dict[str, Any]) -> None:
    if state.get("schema_version", 1) < 55:
        for entry in state.get("native_melee_states", []):
            if entry.get("retiring_sequences"):
                raise RuntimeStateError("Legacy TES4 save cannot carry retiring sequences")
            entry["retiring_sequences"] = []
            reaction = entry.get("reaction")
            if reaction is not None:
                if reaction.get("inactive", False) is not False:
                    raise RuntimeStateError("Legacy TES4 save cannot carry inactive reaction ownership")
                reaction["inactive"] = False


def _upgrade_melee_pose_snapshots(state: dict[str, Any]) -> None:
    if state.get("schema_version", 1) < 56:
        for entry in state.get("native_melee_states", []):
            reaction = entry.get("reaction")
            if reaction is not None:
                if reaction.get("pose_snapshot") is not None:
                    raise RuntimeStateError("Legacy TES4 save cannot carry captured melee poses")
                reaction["pose_snapshot"] = None


def _upgrade_first_person_melee(state: dict[str, Any]) -> None:
    if state.get("schema_version", 1) < 57:
        for entry in state.get("native_melee_states", []):
            if entry.get("first_person") is not None:
                raise RuntimeStateError("Legacy TES4 save cannot carry first-person melee ownership")
            entry["first_person"] = None
    if state.get("schema_version", 1) < 58:
        for entry in state.get("native_melee_states", []):
            strike = entry["strike"]
            if strike is not None:
                if strike.get("pose_snapshot") is not None:
                    raise RuntimeStateError("Legacy TES4 save cannot carry captured strike poses")
                strike["pose_snapshot"] = None
        for entry in state.get("native_melee_states", []):
            first = entry.get("first_person")
            if first is not None:
                if first.get("strike") is not None:
                    raise RuntimeStateError("Legacy TES4 save cannot carry first-person strike history")
                if first.get("retiring_sequences"):
                    raise RuntimeStateError("Legacy TES4 save cannot carry first-person retiring sequences")
                first["strike"] = None
                first["retiring_sequences"] = []


def _upgrade_passive_melee(state: dict[str, Any]) -> None:
    if state.get("schema_version", 1) < 59:
        for entry in state.get("native_melee_states", []):
            for view in (entry, entry.get("first_person")):
                if view is None: continue
                if view.get("passive_sequence") is not None:
                    raise RuntimeStateError("Legacy TES4 save cannot carry passive slot3 history")
                view["passive_sequence"] = None


def _upgrade_held_blocks(state: dict[str, Any]) -> None:
    if state.get("schema_version", 1) < 61:
        for entry in state.get("native_melee_states", []):
            for view in (entry, entry.get("first_person")):
                if view is None: continue
                if view.get("held_blocks"):
                    raise RuntimeStateError("Legacy TES4 save cannot carry held-block cache history")
                # Never synthesize resident timing from legacy process action6.
                view["held_blocks"] = []


def _upgrade_power_melee_phases(state: dict[str, Any]) -> None:
    if state.get("schema_version", 1) < 49:
        for entry in state.get("native_melee_states", []):
            if entry["strike"] is not None:
                if entry["strike"].get("power_phase") is not None:
                    raise RuntimeStateError("Legacy TES4 save cannot carry a power melee phase")
                entry["strike"]["power_phase"] = None


def _upgrade_counter_melee(state: dict[str, Any]) -> None:
    # v60 only extends the kind domain. Never reinterpret an invalid old tag7
    # as a newly supported counter merely by rewriting its version header.
    if state.get("schema_version", 1) >= 60:
        return
    for entry in state.get("native_melee_states", []):
        for view in (entry, entry.get("first_person")):
            if view is None:
                continue
            passive = view.get("passive_sequence") or {}
            for strike in (view.get("strike"), passive.get("strike")):
                if strike is not None and strike.get("kind") == 7:
                    raise RuntimeStateError("Legacy TES4 save cannot carry a counter strike")


def _upgrade_spoken_dialogue_history(state: dict[str, Any]) -> None:
    if state.get("schema_version", 1) < 64 and state.get("spoken_dialogue_infos"):
        raise RuntimeStateError("Legacy TES4 save cannot carry spoken dialogue history")
    state.setdefault("spoken_dialogue_infos", [])


def _upgrade_friendly_hit_flags(state: dict[str, Any]) -> None:
    if state.get("schema_version", 1) < 65 and state.get("ignore_friendly_hits"):
        raise RuntimeStateError("Legacy TES4 save cannot carry friendly-hit reference flags")
    state.setdefault("ignore_friendly_hits", {})


def _upgrade_bound_ownership(state: dict[str, Any]) -> None:
    if state.get("schema_version", 1) < 83 and (state.get("native_bound_abilities")
            or any(item.get("bound_source") is not None
                   for inventory in [state.get("player", {}).get("inventory", [])]
                       + [row.get("inventory", []) for row in state.get("references", [])]
                   for item in inventory)):
        raise RuntimeStateError("Legacy runtime cannot contain bound equipment ownership")
    state.setdefault("native_bound_abilities", [])
    for inventory in [state.get("player", {}).get("inventory", [])] + [
            row.get("inventory", []) for row in state.get("references", [])]:
        for item in inventory: item.setdefault("bound_source", None)


def _upgrade_inventory_scripts(state: dict[str, Any]) -> None:
    inventories = [state.get("player", {}).get("inventory", [])] + [row.get("inventory", []) for row in state.get("references", [])]
    inventories += [ability.get("displaced_inventory", []) for row in state.get("native_bound_abilities", []) for ability in row.get("abilities", [])]
    for inventory in inventories:
        for item in inventory:
            if state.get("schema_version", 1) < 97 and item.get("script_owner") is not None:
                raise RuntimeStateError("Legacy runtime cannot contain inventory script identity")
            item.setdefault("script_owner", None)
            if state.get("schema_version", 1) < 104 and item.get("weapon_poison") is not None:
                raise RuntimeStateError("Legacy runtime cannot contain weapon coating")
            item.setdefault("weapon_poison", None)


def _upgrade_base_essential(state: dict[str, Any]) -> None:
    for base in state.get("native_actor_bases", []):
        if state.get("schema_version", 1) < 84 and base.get("essential") is not None:
            raise RuntimeStateError("Legacy runtime cannot contain essential base overrides")
        base.setdefault("essential", None)
        if state.get("schema_version", 1) < 90 and base.get("factions") is not None:
            raise RuntimeStateError("Legacy runtime cannot contain faction base overrides")
        base.setdefault("factions", None)


def _upgrade_process_alerts(state: dict[str, Any]) -> None:
    for actor in state.get("native_actor_values", []):
        if state.get("schema_version", 1) < 82 and actor.get("process_alerted") is not None:
            raise RuntimeStateError("Legacy runtime cannot contain process alert state")
        actor.setdefault("process_alerted", None)


def _upgrade_faction_reactions(state: dict[str, Any]) -> None:
    if state.get("schema_version", 1) < 81 and state.get("faction_reactions"):
        raise RuntimeStateError("Legacy runtime cannot contain faction reactions")
    state.setdefault("faction_reactions", [])


def _upgrade_disposition_modifiers(state: dict[str, Any]) -> None:
    if state.get("schema_version", 1) < 66 and state.get("disposition_modifiers"):
        raise RuntimeStateError("Legacy TES4 save cannot carry disposition modifiers")
    state.setdefault("disposition_modifiers", [])


def _upgrade_friend_hit_counters(state: dict[str, Any]) -> None:
    if state.get("schema_version", 1) < 67 and state.get("friend_hit_counters"):
        raise RuntimeStateError("Legacy runtime schema cannot contain friend-hit counters")
    state.setdefault("friend_hit_counters", {})


def _upgrade_melee_paralysis(state: dict[str, Any]) -> None:
    actors = state.get("native_actor_values", [])
    if not isinstance(actors, list):
        raise RuntimeStateError("Invalid native actor values list")
    if state.get("schema_version", 1) < 70 and any(
            isinstance(actor, dict) and actor.get("melee_paralysis")
            for actor in actors):
        raise RuntimeStateError("Legacy state cannot contain melee paralysis ownership")


def _upgrade_melee_input_release(state: dict[str, Any]) -> None:
    for melee in state.get("native_melee_states", []):
        control = melee["input"]
        if state.get("schema_version", 1) < 76 and control.get("require_release", False):
            raise RuntimeStateError("Legacy TES4 save cannot carry release-required melee input")
        control.setdefault("require_release", False)


def _upgrade_combat_controllers(state: dict[str, Any]) -> None:
    if state.get("schema_version", 1) < 68 and state.get("combat_controllers"):
        raise RuntimeStateError("Legacy runtime schema cannot contain combat controllers")
    state.setdefault("combat_controllers", {})


def _upgrade_player_scripted_abilities(state: dict[str, Any]) -> None:
    if state["schema_version"] < 114 and state.get("player_scripted_abilities"):
        raise RuntimeStateError("Legacy runtime schema cannot contain player scripted abilities")
    state.setdefault("player_scripted_abilities", [])


def _upgrade_quest_books(state: dict[str, Any]) -> None:
    if state["schema_version"] < 110 and state.get("quest_book_flags"):
        raise RuntimeStateError("Legacy runtime schema cannot contain quest book overrides")
    state.setdefault("quest_book_flags", {})


def write_save(source: Path, destination: Path, state: dict[str, Any]) -> None:
    data = source.read_bytes()
    start, end, _, _ = _find_runtime_record(data)
    state = copy.deepcopy(state)
    _upgrade_player_scripted_abilities(state)
    _upgrade_quest_books(state)
    if state["schema_version"] < 137 and state.get("item_values"):
        raise RuntimeStateError("Legacy runtime schema cannot contain item value overrides")
    state.setdefault("item_values", {})
    _upgrade_counter_melee(state)
    _upgrade_melee_phases(state)
    _upgrade_power_melee_phases(state)
    _upgrade_melee_reactions(state)
    _upgrade_melee_retirement(state)
    _upgrade_melee_pose_snapshots(state)
    _upgrade_first_person_melee(state)
    _upgrade_passive_melee(state)
    _upgrade_held_blocks(state)
    _upgrade_melee_timing(state)
    _upgrade_melee_ai(state)
    _upgrade_actor_draw(state)
    _upgrade_reference_item_extras(state)
    _upgrade_drop_relations(state)
    _upgrade_actor_knockback(state)
    _upgrade_loose_weapons(state)
    _upgrade_movement(state)
    _upgrade_bow_states(state)
    _upgrade_spoken_dialogue_history(state)
    _upgrade_friendly_hit_flags(state)
    _upgrade_disposition_modifiers(state)
    _upgrade_faction_reactions(state)
    _upgrade_process_alerts(state)
    _upgrade_bound_ownership(state)
    _upgrade_inventory_scripts(state)
    _upgrade_base_essential(state)
    _upgrade_friend_hit_counters(state)
    _upgrade_combat_controllers(state)
    _upgrade_melee_paralysis(state)
    _upgrade_melee_input_release(state)
    # v1/v2 did not carry character-generation fields.  Promote them with
    # stable Oblivion defaults before encoding v5; without this step a real
    # legacy save could be decoded but not rewritten by the migration tool.
    player = state.setdefault("player", {})
    player.setdefault("name", "")
    player.setdefault("race", DEFAULT_MIGRATION_RACE)
    player.setdefault("class", DEFAULT_MIGRATION_CLASS)
    player.setdefault("birthsign", "null")
    player.setdefault("female", False)
    player.setdefault("character_generation_flags", 0)
    state.setdefault("native_player_furniture", None)
    state.setdefault("cell_public_flags", {})
    state.setdefault("cell_owners", {})
    state.setdefault("pending_interior_resets", [])
    state.setdefault("player_faction_flags", {})
    state["schema_version"] = CURRENT_VERSION
    state.setdefault("native_crime", crime_io.empty_state())
    state.setdefault("script_event_sequence", 0)
    state.setdefault("script_instances", [])
    state.setdefault("quests", [])
    state.setdefault("ai_rng_state", 1)
    state.setdefault("combat_rng_state", 1)
    state.setdefault("actor_ai", [])
    state.setdefault("path_points", [])
    state.setdefault("companions", [])
    state.setdefault("mounts", [])
    state.setdefault("detection_vectors", [])
    state.setdefault("pending_package_done", [])
    state.setdefault("physical_actions", {"next": 1, "pending": []})
    state.setdefault("physical_action_owners", [])
    state.setdefault("native_melee_states", [])
    state.setdefault("native_actor_values", [])
    state.setdefault("native_actor_bases", [])
    state.setdefault("native_actor_life", [])
    state.setdefault("native_death_counts", [])
    state.setdefault("native_actor_breath", [])
    state.setdefault("native_combat_engagements", [])
    state.setdefault("native_actor_manager_time", 0)
    state.setdefault("native_actor_update_times", [])
    state.setdefault("next_death_event", 1)
    state.setdefault("pending_death_events", [])
    _upgrade_inventory(state["player"]["inventory"])
    for reference in state["references"]:
        _upgrade_inventory(reference["inventory"])
        reference.setdefault("ownership_rank", None)
        reference.setdefault("ownership_global", "null")
        reference.setdefault("dropper", None)
        reference.setdefault("dropped_items", None)
    payload = encode_payload(state)
    record_body = struct.pack("<4sI", b"VERS", 4) + struct.pack("<I", CURRENT_VERSION)
    for offset in range(0, len(payload), CHUNK_SIZE):
        chunk = payload[offset : offset + CHUNK_SIZE]
        record_body += struct.pack("<4sI", b"DATA", len(chunk)) + chunk
    header = data[start : start + 4] + struct.pack("<I", len(record_body)) + data[start + 8 : start + 16]
    # SAVE's native version tag is part of the promoted state, while all
    # unrelated record/subrecord bytes retain their original values.
    promoted = bytearray(data)
    for _, _, name, subrecords in _save_records(data):
        if name == b"SAVE":
            for sub_name, sub, _ in subrecords:
                if sub_name == b"T4VR":
                    struct.pack_into("<I", promoted, sub + 8, CURRENT_VERSION)
    destination.parent.mkdir(parents=True, exist_ok=True)
    destination.write_bytes(promoted[:start] + header + record_body + promoted[end:])


def mutate_for_acceptance(state: dict[str, Any], label: str) -> dict[str, Any]:
    """Apply deterministic changes spanning every M4 state family."""

    result = copy.deepcopy(state)
    _upgrade_player_scripted_abilities(result)
    _upgrade_quest_books(result)
    _upgrade_melee_phases(result)
    _upgrade_power_melee_phases(result)
    _upgrade_melee_reactions(result)
    _upgrade_melee_retirement(result)
    _upgrade_melee_pose_snapshots(result)
    _upgrade_first_person_melee(result)
    _upgrade_counter_melee(result)
    _upgrade_passive_melee(result)
    _upgrade_melee_timing(result)
    _upgrade_melee_ai(result)
    _upgrade_actor_draw(result)
    _upgrade_reference_item_extras(result)
    _upgrade_drop_relations(result)
    _upgrade_actor_knockback(result)
    _upgrade_loose_weapons(result)
    _upgrade_movement(result)
    _upgrade_bow_states(result)
    _upgrade_spoken_dialogue_history(result)
    _upgrade_friendly_hit_flags(result)
    _upgrade_disposition_modifiers(result)
    _upgrade_faction_reactions(result)
    _upgrade_process_alerts(result)
    _upgrade_bound_ownership(result)
    _upgrade_inventory_scripts(result)
    _upgrade_base_essential(result)
    _upgrade_friend_hit_counters(result)
    _upgrade_combat_controllers(result)
    _upgrade_melee_paralysis(result)
    _upgrade_melee_input_release(result)
    result.setdefault("native_player_furniture", None)
    result.setdefault("cell_public_flags", {})
    result.setdefault("item_values", {})
    result.setdefault("cell_owners", {})
    result.setdefault("pending_interior_resets", [])
    result.setdefault("player_faction_flags", {})
    result.setdefault("player_spell_overrides", {})
    result["schema_version"] = CURRENT_VERSION
    result.setdefault("native_crime", crime_io.empty_state())
    result.setdefault("script_event_sequence", 0)
    result.setdefault("script_instances", [])
    result.setdefault("quests", [])
    result.setdefault("ai_rng_state", 1)
    result.setdefault("combat_rng_state", 1)
    result.setdefault("actor_ai", [])
    result.setdefault("path_points", [])
    result.setdefault("companions", [])
    result.setdefault("mounts", [])
    result.setdefault("detection_vectors", [])
    result.setdefault("pending_package_done", [])
    result.setdefault("physical_actions", {"next": 1, "pending": []})
    result.setdefault("physical_action_owners", [])
    result.setdefault("native_melee_states", [])
    result.setdefault("native_actor_values", [])
    result.setdefault("native_actor_bases", [])
    result.setdefault("native_actor_life", [])
    result.setdefault("native_death_counts", [])
    result.setdefault("native_actor_breath", [])
    result.setdefault("native_combat_engagements", [])
    result.setdefault("native_actor_manager_time", 0)
    result.setdefault("native_actor_update_times", [])
    result.setdefault("next_death_event", 1)
    result.setdefault("pending_death_events", [])
    _upgrade_inventory(result["player"]["inventory"])
    for reference in result["references"]:
        _upgrade_inventory(reference["inventory"])
        reference.setdefault("ownership_rank", None)
        reference.setdefault("ownership_global", "null")
        reference.setdefault("dropper", None)
        reference.setdefault("dropped_items", None)
    player = result["player"]
    player.setdefault("name", "Bendu Olo")
    player.setdefault("race", "content:oblivion.esm:000907")
    player.setdefault("class", "content:oblivion.esm:0230e6")
    player.setdefault("birthsign", "null")
    player.setdefault("female", False)
    player.setdefault("character_generation_flags", 0)
    result["next_dynamic_serial"] += 41
    # Oblivion.esm declares GameHour as an integer GLOB even though OpenMW's time facade accepts a float, so use an
    # exactly representable value until the profile owns a fractional-hour adapter.
    result["clock"].update({"year": 434, "month": 5, "day": 12, "hour": 12.0, "time_scale": 0.0})
    if label != "exterior":
        player["position"][0] += 32.0
    actor = player["actor_values"]
    actor["health.current"] = min(actor.get("health.base", 50.0) + actor.get("health.modifier", 0.0), 37.0)
    actor["magicka.current"] = 19.0
    actor["level"] = 2.0

    references = result["references"]
    if len(references) < 2:
        raise RuntimeStateError("M4 acceptance mutation requires at least two native references")
    primary = references[0]
    primary["enabled"] = not primary["enabled"]
    primary["position"][1] += 64.0
    primary["owner"] = primary["base"]
    primary["inventory"] = [{"base": primary["base"], "count": 3}]
    primary["custom_state"].update({"count": 2, "scale": 1.25, "m4_probe": label})
    primary["deleted"] = False

    dynamic = copy.deepcopy(primary)
    dynamic["key"] = f"dynamic:openmw:{result['next_dynamic_serial'] - 1:016x}"
    dynamic["enabled"] = True
    dynamic["deleted"] = False
    dynamic["owner"] = None
    dynamic["lock_level"] = 0
    dynamic["custom_state"].update({"count": 1, "m4_probe": f"{label}-dynamic"})
    references.append(dynamic)

    deleted = references[1]
    deleted["deleted"] = True
    deleted["custom_state"]["count"] = 0

    actor_types = {
        int.from_bytes(b"NPC_", "little") | 0x00800000,
        int.from_bytes(b"CREA", "little") | 0x00800000,
    }
    lockable = next(
        (
            item
            for item in references
            if item["custom_state"].get("record_type") not in actor_types
            and item["custom_state"].get("locked") is False
            and not item["deleted"]
        ),
        None,
    )
    if lockable is None:
        raise RuntimeStateError("M4 acceptance mutation found no unlocked non-actor reference")
    lockable["lock_level"] = 37
    lockable["custom_state"]["locked"] = True

    unlockable = next(
        (
            item
            for item in references
            if item is not lockable
            and item["custom_state"].get("record_type") not in actor_types
            and item["custom_state"].get("locked") is True
            and not item["deleted"]
        ),
        None,
    )
    if unlockable is None and label != "exterior":
        raise RuntimeStateError("M4 acceptance mutation found no locked non-actor reference")
    if unlockable is not None:
        unlockable["custom_state"]["locked"] = False

    if not player["inventory"]:
        player["inventory"] = [{"base": primary["base"], "count": 2}]
    else:
        player["inventory"][0]["count"] = 2

    calendar_ids = {0x35, 0x36, 0x37, 0x38, 0x39, 0x3A}
    mutable_global = next(
        (
            (key, value)
            for key, value in sorted(result["globals"].items())
            if not isinstance(value, str) and int(key.rsplit(":", 1)[-1], 16) not in calendar_ids
        ),
        None,
    )
    if mutable_global is None:
        raise RuntimeStateError("M4 acceptance mutation found no numeric global")
    key, value = mutable_global
    result["globals"][key] = (not value) if isinstance(value, bool) else value + (0.5 if isinstance(value, float) else 7)
    calendar_values = {0x35: 434, 0x36: 5, 0x37: 12, 0x38: 12, 0x3A: 0}
    for global_key in result["globals"]:
        local_id = int(global_key.rsplit(":", 1)[-1], 16)
        if local_id in calendar_values:
            result["globals"][global_key] = calendar_values[local_id]
    _upgrade_inventory(player["inventory"])
    for reference in references:
        _upgrade_inventory(reference["inventory"])
        reference.setdefault("ownership_rank", None)
        reference.setdefault("ownership_global", "null")
        reference.setdefault("dropper", None)
        reference.setdefault("dropped_items", None)
    _upgrade_inventory_scripts(result)
    return result


def canonical(state: dict[str, Any]) -> str:
    return json.dumps(state, sort_keys=True, separators=(",", ":"), ensure_ascii=False)


def compare(expected: dict[str, Any], actual: dict[str, Any]) -> dict[str, Any]:
    expected_text, actual_text = canonical(expected), canonical(actual)
    return {
        "passed": expected_text == actual_text,
        "expected_sha256": __import__("hashlib").sha256(expected_text.encode()).hexdigest(),
        "actual_sha256": __import__("hashlib").sha256(actual_text.encode()).hexdigest(),
        "expected": expected,
        "actual": actual,
    }
