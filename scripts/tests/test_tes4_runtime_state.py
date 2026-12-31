from __future__ import annotations

import unittest
import copy
import math
import struct
import tempfile
from pathlib import Path

from scripts import tes4_runtime_state as state_io


def make_state() -> dict:
    return {
        "schema_version": 4,
        "profile": "oblivion",
        "next_dynamic_serial": 7,
        "content": [{"plugin": "Oblivion.esm", "fingerprint": "sha256:test"}],
        "clock": {"year": 3, "month": 4, "day": 5, "hour": 6.5, "time_scale": 30.0},
        "player": {
            "reference": "dynamic:player:0000000000000001",
            "cell": "content:oblivion.esm:01650f",
            "position": [0.0] * 6,
            "actor_values": {"health.current": 25.0},
            "inventory": [
                {
                    "base": "content:oblivion.esm:018baa",
                    "count": 1,
                    "condition": 125,
                    "charge": 80.0,
                    "equipped_slots": 4,
                    "hotkey": 2,
                    "owner": "content:oblivion.esm:000007",
                    "remaining_usage_time": 812.5,
                }
            ],
            "name": "Bendu Olo",
            "race": "content:oblivion.esm:000907",
            "class": "content:oblivion.esm:0237a8",
            "birthsign": "content:oblivion.esm:022a37",
            "female": False,
            "character_generation_flags": 15,
        },
        "globals": {},
        "references": [],
        "script_event_sequence": 19,
        "script_instances": [
            {
                "unit": "content:oblivion.esm:04e90e@oblivion.esm/object/unit=0",
                "context": "content:oblivion.esm:01fc41",
                "on_load_fired": True,
                "locals": [
                    None,
                    {"type": "number", "value": 7},
                    {"type": "number", "value": 2.5},
                    {"type": "string", "value": "named"},
                    {"type": "reference", "value": "content:oblivion.esm:02466e"},
                ],
            }
        ],
        "quests": [
            {
                "quest": "content:oblivion.esm:032a15",
                "stage": 19,
                "running": True,
                "completed_stages": [10, 19],
            }
        ],
    }


def make_m14_state() -> dict:
    state = make_state()
    state["schema_version"] = 5
    state["content"][0]["plugin"] = "oblivion.esm"
    state["ai_rng_state"] = 0x123456789ABCDEF0
    actor = {
        "actor": "content:oblivion.esm:000500",
        "base": "content:oblivion.esm:000501",
        "package": "content:oblivion.esm:000502",
        "script_package": "dynamic:m14-script:0000000000000001",
        "target": "content:oblivion.esm:000503",
        "target_base": "content:oblivion.esm:000504",
        "cell": "content:oblivion.esm:01650f",
        "pathgrid": "content:oblivion.esm:000505",
        "door": "content:oblivion.esm:000506",
        "destination_cell": "content:oblivion.esm:01650f",
        "destination_position": [128.0, -3.0, 0.0, 0.0, 0.0, 1.25],
        "last_valid_cell": "content:oblivion.esm:01650f",
        "last_valid_position": [12.5, 256.0, 0.0, 0.0, 0.0, 1.25],
        "action_item": "content:oblivion.esm:000507",
        "last_transition_door": "content:oblivion.esm:000508",
        "companion_group": "dynamic:m14-group:0000000000000001",
        "companion_side_with": "content:oblivion.esm:00050b",
        "mount": "content:oblivion.esm:000509",
        "rider": "content:oblivion.esm:00050a",
        "schedule_window": {
            "start": [3, 8, 17, 12.0],
            "end": [3, 8, 17, 16.0],
            "duration_hours": 4.0,
        },
        "condition_result": 0,
        "source": 2,
        "package_type": 3,
        "procedure": 4,
        "phase": 6,
        "tier": 1,
        "boundary": 0,
        "list_index": 7,
        "path_node": 4,
        "repath_attempts": 2,
        "formation_index": 3,
        "selection_generation": 11,
        "route_generation": 12,
        "transition_generation": 13,
        "action_timer": 1.5,
        "duration_remaining": 2.5,
        "no_progress_seconds": 0.25,
        "door_cooldown": 0.5,
        "low_process_timer": 0.75,
        "next_low_process_tick": 0.25,
        "restrained": True,
        "action_reserved": True,
        "has_destination": True,
        "interruption_reason": "m14-test",
    }
    state["actor_ai"] = [actor]
    state["path_points"] = [{"pathgrid": actor["pathgrid"], "node": 4, "enabled": False}]
    state["companions"] = [{
        "leader": actor["target"],
        "member": actor["actor"],
        "group": actor["companion_group"],
        "side_with": actor["companion_side_with"],
        "formation_index": 3,
    }]
    state["mounts"] = [{
        "horse": actor["mount"],
        "rider": actor["rider"],
        "owner": actor["base"],
        "last_ridden": actor["last_transition_door"],
        "mounted": True,
    }]
    state["detection_vectors"] = [{
        "observer": actor["actor"],
        "target": actor["target"],
        "score": 72.5,
        "detected": True,
        "line_of_sight": True,
    }]
    return state


class Tes4RuntimeStateTests(unittest.TestCase):
    def test_chargen80_owner_roundtrip_and_validation(self):
        state = make_state()
        state["ai_rng_state"] = 1
        state["schema_version"] = 80
        owner = {"tracking": True, "skill_uses": [0.] * 21,
                 "recommended_class": "content:oblivion.esm:0237a7"}
        owner["skill_uses"][5] = .25
        state["player"]["character_generation"] = owner
        self.assertEqual(state_io.decode_payload(state_io.encode_payload(state))["player"]["character_generation"], owner)
        old = copy.deepcopy(state)
        old["schema_version"] = 79
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(old)
        del old["player"]["character_generation"]
        self.assertNotIn("character_generation", state_io.decode_payload(state_io.encode_payload(old))["player"])
        for uses in (None, [0.] * 20, [float("nan")] * 21, [float("inf")] * 21):
            malformed = copy.deepcopy(state)
            malformed["player"]["character_generation"]["skill_uses"] = uses
            with self.assertRaises(state_io.RuntimeStateError):
                state_io.encode_payload(malformed)
        owner["tracking"] = False
        owner["skill_uses"] = None
        self.assertEqual(state_io.decode_payload(state_io.encode_payload(state))["player"]["character_generation"], owner)


    @classmethod
    def getup_idle_state(cls):
        state = cls.combat_controller_state(); state["schema_version"] = 71
        state["native_actor_life"] = [{"actor": a["actor"], "base": a["base"], "phase": 0,
            "recovery_remaining": 0., "killer": "null"} for a in state["native_actor_values"]]
        a = state["native_actor_values"][1]
        state["native_getup_idles"] = [{"actor": a["actor"], "base": a["base"],
            "idle": "content:oblivion.esm:000a01", "actor_model": "Dog\\Skeleton.NIF",
            "model": "Outside\\GetUp.KF", "asset_hash": "00112233445566778899aabbccddeeff"}]
        return state

    def test_getup_idle71_wire_roundtrip_and_legacy_absence(self):
        state = self.getup_idle_state(); entry = state["native_getup_idles"][0]
        wire = state_io.encode_payload(state)
        strings = [entry[k].encode() for k in ("actor", "base", "idle", "actor_model", "model", "asset_hash")]
        expected = b"".join(struct.pack("<I", len(v)) + v for v in strings)
        start = wire.index(expected)
        self.assertEqual(wire[start-4:start], struct.pack("<I", 1))
        loaded = state_io.decode_payload(wire)
        self.assertEqual(loaded["native_getup_idles"], state["native_getup_idles"])
        self.assertEqual(state_io.encode_payload(loaded), wire)
        bad = bytearray(wire); bad[start-4] = 2; bad[start:start] = expected
        with self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(bytes(bad))
        state["schema_version"] = 70
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        with self.assertRaises(state_io.RuntimeStateError): state_io.mutate_for_acceptance(state, "legacy")
        del state["native_getup_idles"]
        legacy = state_io.decode_payload(state_io.encode_payload(state))
        self.assertFalse(legacy.get("native_getup_idles"))
        payload = state_io.encode_payload(legacy)
        body = struct.pack("<4sII", b"VERS", 4, 70) + struct.pack("<4sI", b"DATA", len(payload)) + payload
        record = struct.pack("<4sIII", b"T4ST", len(body), 0, 0) + body
        with tempfile.TemporaryDirectory() as directory:
            source = Path(directory)/"old.omwsave"; target = Path(directory)/"new.omwsave"
            source.write_bytes(record)
            state_io.write_save(source, target, legacy)
            self.assertEqual(state_io.load_save(target)["native_getup_idles"], [])
            current = self.getup_idle_state()
            state_io.write_save(source, target, current)
            self.assertEqual(state_io.load_save(target)["native_getup_idles"], current["native_getup_idles"])


    def test_getup_idle71_rejects_identity_path_hash_and_shape_corruption(self):
        for field, value in [("actor", "content:oblivion.esm:000999"), ("base", None),
                ("idle", "dynamic:idle:0000000000000001"), ("model", "outside.nif"),
                ("model", "a\0.kf"), ("model", "x"*260), ("model", "é.kf"),
                ("actor_model", ""), ("asset_hash", "F"*32), ("asset_hash", "0"*31)]:
            with self.subTest(field=field, value=value):
                state = self.getup_idle_state(); state["native_getup_idles"][0][field] = value
                with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        state = self.getup_idle_state(); state["native_getup_idles"] *= 2
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        state = self.getup_idle_state(); state["native_actor_life"] = []
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)

    @classmethod
    def getup_graph_state(cls):
        state = cls.getup_idle_state(); state["schema_version"] = 72
        idle = state["native_getup_idles"][0]; actor = idle["actor"]
        state["native_animation_clocks"] = [{"actor": actor, "clock": 4.}]
        resource = {key: value for key, value in idle.items() if key != "actor"}; resource["id"] = 2
        timing = {"easing": False, "offset": -1., "ease_start": 1., "last_input": 4.,
                  "ease_end": 0., "weighted_time": 3., "output_time": 2.}
        sequence = {"id": 3, "resource": 2, "managed": True, "started": False, "inactive": False,
                    "timing": timing, "transition_frame": None, "pose_snapshot": None, "retirement": None}
        request = {"id": 4, "resource": 2, "sequence": 3, "status": 2, "actor_bound": True}
        state["native_getup_playback"] = [{"actor": actor, "next_identity": 100, "cached_sequence": 3,
            "resident_sequence": 3, "action_sequence": 3, "requests": [request, None,
                dict(request, id=5), dict(request, id=6, status=3)], "resources": [resource], "sequences": [sequence]}]
        return state

    @classmethod
    def getup_selected_graph_state(cls):
        state = cls.getup_graph_state(); state["schema_version"] = 73; state["combat_rng_state"] = 12345
        graph = state["native_getup_playback"][0]
        selection = {key: value for key, value in graph["resources"][0].items() if key != "id"}
        selection.update(request=5, idle="content:oblivion.esm:000a02", model=selection["model"].upper())
        graph["request_selections"] = [selection]
        return state

    def test_getup_graph73_distinct_selections_share_resource_without_changing_legacy72(self):
        state = self.getup_selected_graph_state(); wire = state_io.encode_payload(state)
        loaded = state_io.decode_payload(wire)
        self.assertEqual(loaded["native_getup_playback"], state["native_getup_playback"])
        self.assertEqual(loaded["native_animation_clocks"], state["native_animation_clocks"])
        self.assertEqual(loaded["combat_rng_state"], state["combat_rng_state"])
        self.assertEqual(state_io.encode_payload(loaded), wire)
        legacy = self.getup_graph_state(); legacy_wire = state_io.encode_payload(legacy)
        self.assertNotIn("request_selections", state_io.decode_payload(legacy_wire)["native_getup_playback"][0])
        state_io._upgrade_actor_knockback(legacy); legacy["schema_version"] = 78
        self.assertEqual(legacy["native_getup_playback"][0]["request_selections"], [])
        self.assertEqual(legacy["native_getup_playback"][0]["pending_requests"], [])
        self.assertIsNone(legacy["native_getup_playback"][0]["physical_hit"])
        self.assertEqual(len(state_io.encode_payload(legacy)), len(legacy_wire) + 9)
        legacy["schema_version"] = 79
        self.assertEqual(len(state_io.encode_payload(legacy)),
                         len(legacy_wire) + 9 + len(legacy["native_actor_values"]))

    def test_getup_graph73_rejects_invalid_selection_and_legacy_reinterpretation(self):
        changes = [lambda g: g["request_selections"][0].update(request=99),
            lambda g: g["request_selections"].append(dict(g["request_selections"][0])),
            lambda g: g["request_selections"][0].update(base="content:oblivion.esm:000999"),
            lambda g: g["request_selections"][0].update(asset_hash="f"*32),
            lambda g: g["request_selections"][0].update(model="Outside/GetUp.KF"),
            lambda g: g["request_selections"][0].update(model="Outside\\.\\GetUp.KF"),
            lambda g: g.pop("request_selections")]
        for change in changes:
            with self.subTest(change=change):
                state = self.getup_selected_graph_state(); change(state["native_getup_playback"][0])
                with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        state = self.getup_selected_graph_state(); state["schema_version"] = 72
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        with self.assertRaises(state_io.RuntimeStateError): state_io._upgrade_actor_knockback(state)
        state = self.getup_selected_graph_state(); wire = state_io.encode_payload(state)
        selection = state["native_getup_playback"][0]["request_selections"][0]
        entry = struct.pack("<Q", selection["request"]) + b"".join(
            struct.pack("<I", len(selection[k].encode())) + selection[k].encode()
            for k in ("base", "idle", "actor_model", "model", "asset_hash"))
        start = wire.index(entry); bad = bytearray(wire); bad[start-4] = 2; bad[start:start] = entry
        with self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(bytes(bad))
        with self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(wire[:start+len(entry)-1])

    @classmethod
    def getup_pending_state(cls, four_slots=True):
        state = cls.getup_selected_graph_state(); state["schema_version"] = 74
        old = state["native_getup_playback"][0]; source = old["resources"][0]
        pending = []
        requests = [None] * 4
        for index in range(4 if four_slots else 1):
            identity = index + 1
            requests[index] = {"id": identity, "resource": 0, "sequence": 0, "status": 0, "actor_bound": False}
            pending.append({key: source[key] for key in ("base", "idle", "actor_model", "model")})
            pending[-1].update(request=identity, load_pending=bool(identity & 1))
        state["native_getup_playback"] = [{"actor": old["actor"], "next_identity": 8,
            "cached_sequence": 0, "resident_sequence": 0, "action_sequence": 0,
            "requests": requests, "resources": [], "sequences": [], "request_selections": [],
            "pending_requests": pending}]
        state["native_getup_idles"] = []; state["native_animation_clocks"] = []
        return state

    @classmethod
    def physical_hit_state(cls, applied=False):
        state = cls.getup_pending_state(False); state["schema_version"] = 75
        graph = state["native_getup_playback"][0]
        graph.update(requests=[None]*4, pending_requests=[])
        actions = state.setdefault("physical_actions", {"next": 1, "pending": []})
        cause = actions["next"]; actions["next"] += 1
        graph["physical_hit"] = {"cause": cause, "source_position": [-0., 22., 33.],
            "force": 85., "started_hour": 13.25, "applied": applied}
        actor = next(v for v in state["native_actor_values"] if v["actor"] == graph["actor"])
        actor.update(process=1, process_knocked_state=2, process_action=-1)
        if applied:
            state["native_actor_ragdolls"] = [{"actor": actor["actor"], "base": actor["base"],
                "model": "meshes/characters/_male/skeleton.nif", "asset_hash": "00112233445566778899aabbccddeeff",
                "bodies": [{"record": 12, "node_record": 8, "rotation": [1.,0.,0.,0.,1.,0.,0.,0.,1.],
                    "position": [1.,2.,3.], "linear_velocity": [4.,5.,6.], "angular_velocity": [0.,0.,0.]}]}]
        return state

    def test_physical_hit75_preserves_pending_and_applied_without_restarting_time(self):
        for applied in (False, True):
            state = self.physical_hit_state(applied); wire = state_io.encode_payload(state)
            loaded = state_io.decode_payload(wire)
            self.assertEqual(loaded["native_getup_playback"], state["native_getup_playback"])
            self.assertEqual(state_io.encode_payload(loaded), wire)
            hit = loaded["native_getup_playback"][0]["physical_hit"]
            self.assertEqual(hit["applied"], applied); self.assertEqual(hit["started_hour"], 13.25)
            self.assertEqual(math.copysign(1, hit["source_position"][0]), -1)

    def test_physical_hit75_rejects_lost_cause_process_body_or_malformed_state(self):
        mutations = [lambda h: h.update(cause=0), lambda h: h.update(cause=2**63),
            lambda h: h.update(applied=1), lambda h: h.update(applied=True),
            lambda h: h.update(started_hour=24), lambda h: h.update(started_hour=24-1e-10),
            lambda h: h.update(force=float("nan")), lambda h: h.update(source_position=[1,2]),
            lambda h: h.update(source_position=[1,2,float("inf")])]
        for mutate in mutations:
            state = self.physical_hit_state(); mutate(state["native_getup_playback"][0]["physical_hit"])
            with self.subTest(mutate=mutate), self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        state = self.physical_hit_state(); state["schema_version"] = 74
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        for knocked in (0,1,4,5):
            state = self.physical_hit_state(); actor = state["native_getup_playback"][0]["actor"]
            next(v for v in state["native_actor_values"] if v["actor"] == actor)["process_knocked_state"] = knocked
            with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)

    def test_physical_hit75_upgrade_keeps_legacy_timestamp_unknown(self):
        state = self.physical_hit_state(); state["schema_version"] = 74
        del state["native_getup_playback"][0]["physical_hit"]
        wire = state_io.encode_payload(state); legacy = state_io.decode_payload(wire)
        self.assertNotIn("physical_hit", legacy["native_getup_playback"][0])
        state_io._upgrade_actor_knockback(legacy); legacy["schema_version"] = 75
        self.assertIsNone(legacy["native_getup_playback"][0]["physical_hit"])
        self.assertEqual(state_io.decode_payload(state_io.encode_payload(legacy))["native_getup_playback"],
            legacy["native_getup_playback"])

    def test_getup_pending74_roundtrip_preserves_queued_and_completed_empty_without_info(self):
        state = self.getup_pending_state(); wire = state_io.encode_payload(state)
        loaded = state_io.decode_payload(wire)
        self.assertEqual(loaded["native_getup_playback"], state["native_getup_playback"])
        self.assertEqual(loaded["native_animation_clocks"], [])
        self.assertEqual(loaded["native_getup_idles"], [])
        self.assertEqual(loaded["combat_rng_state"], state["combat_rng_state"])
        self.assertEqual(state_io.encode_payload(loaded), wire)

    def test_getup_pending74_rejects_malformed_ownership_and_source(self):
        changes = [lambda g: g["pending_requests"].pop(0),
            lambda g: g["pending_requests"].append(dict(g["pending_requests"][0])),
            lambda g: g["pending_requests"][0].update(request=7),
            lambda g: g["pending_requests"][0].update(request=True),
            lambda g: g["pending_requests"][0].update(load_pending=1),
            lambda g: g["pending_requests"][0].update(asset_hash="0"*32),
            lambda g: g["pending_requests"][0].update(base="content:oblivion.esm:000999"),
            lambda g: g["pending_requests"][0].update(idle="dynamic:idle:0000000000000001"),
            lambda g: g["pending_requests"][0].update(model="getup.nif"),
            lambda g: g["pending_requests"][0].update(model="getup.kf\0tail"),
            lambda g: g["pending_requests"][0].update(actor_model=""),
            lambda g: g["requests"][0].update(resource=True),
            lambda g: g["requests"][0].update(resource=7),
            lambda g: g["requests"][0].update(sequence=7),
            lambda g: g["requests"][0].update(status=False),
            lambda g: g["requests"][0].update(status=1),
            lambda g: g["requests"][0].update(actor_bound=True),
            lambda g: g.update(next_identity=4), lambda g: g.pop("pending_requests")]
        for index, change in enumerate(changes):
            with self.subTest(index=index):
                state = self.getup_pending_state(); change(state["native_getup_playback"][0])
                with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)

    def test_getup_pending74_rejects_duplicate_truncated_boolean_wire_and_legacy(self):
        state = self.getup_pending_state(False); wire = state_io.encode_payload(state)
        pending = state["native_getup_playback"][0]["pending_requests"][0]
        entry = struct.pack("<Q", 1) + b"".join(struct.pack("<I", len(pending[k])) + pending[k].encode()
            for k in ("base", "idle", "actor_model", "model")) + b"\x01"
        start = wire.index(entry)
        bad = bytearray(wire); bad[start-4] = 2; bad[start:start] = entry
        with self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(bytes(bad))
        bad = bytearray(wire); bad[start+len(entry)-1] = 2
        with self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(bytes(bad))
        with self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(wire[:start+len(entry)-1])
        state["schema_version"] = 73
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        with self.assertRaises(state_io.RuntimeStateError): state_io._upgrade_actor_knockback(state)

    def test_getup_pending74_empty_legacy_promotion_preserves_old_layout(self):
        legacy = self.getup_selected_graph_state(); wire = state_io.encode_payload(legacy)
        self.assertNotIn("pending_requests", state_io.decode_payload(wire)["native_getup_playback"][0])
        # Schema74 stays fixed; the current promoter also adds the schema75 field.
        legacy["native_getup_playback"][0]["pending_requests"] = []; legacy["schema_version"] = 74
        self.assertEqual(legacy["native_getup_playback"][0]["pending_requests"], [])
        self.assertEqual(len(state_io.encode_payload(legacy)), len(wire) + 4)

    def test_getup_graph72_roundtrip_shared_references_frontier_and_legacy_absence(self):
        state = self.getup_graph_state(); wire = state_io.encode_payload(state)
        loaded = state_io.decode_payload(wire)
        self.assertEqual(loaded["native_getup_playback"], state["native_getup_playback"])
        self.assertEqual(state_io.encode_payload(loaded), wire)
        state["schema_version"] = 71
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        with self.assertRaises(state_io.RuntimeStateError): state_io.mutate_for_acceptance(state, "legacy")
        del state["native_getup_playback"]
        self.assertFalse(state_io.decode_payload(state_io.encode_payload(state)).get("native_getup_playback"))

    def test_getup_graph72_rejects_dangling_identity_phase_and_timing(self):
        changes = [lambda g: g.update(next_identity=6), lambda g: g.update(resident_sequence=99),
            lambda g: g.update(cached_sequence=99), lambda g: g.update(action_sequence=99),
            lambda g: g["requests"][0].update(id=2), lambda g: g["requests"][0].update(sequence=99),
            lambda g: g["requests"][0].update(actor_bound=False), lambda g: g["requests"][0].update(status=0),
            lambda g: g["sequences"][0].update(resource=99), lambda g: g["sequences"][0].update(managed=False),
            lambda g: g["sequences"][0]["timing"].update(last_input=None),
            lambda g: g["sequences"][0]["timing"].update(output_time=float("inf")),
            lambda g: g["resources"].append(dict(g["resources"][0], id=9)),
            lambda g: g["requests"][2].update(id=4), lambda g: g.update(next_identity=True),
            lambda g: g["requests"][0].update(resource=True), lambda g: g["sequences"][0].update(managed=1)]
        for index, change in enumerate(changes):
            with self.subTest(index=index):
                state = self.getup_graph_state(); change(state["native_getup_playback"][0])
                with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        state = self.getup_graph_state(); state["native_animation_clocks"] = []
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)

    def test_getup_graph72_preserves_detached_shared_sequence_negative_zero_and_retirement(self):
        state = self.getup_graph_state(); graph = state["native_getup_playback"][0]
        graph.update(cached_sequence=0, resident_sequence=0); sequence = graph["sequences"][0]
        sequence.update(managed=False, inactive=True); sequence["timing"]["last_input"] = -0.
        state["native_animation_clocks"][0]["clock"] = 3.4028234663852886e38
        wire = state_io.encode_payload(state); loaded = state_io.decode_payload(wire)
        self.assertEqual(state_io.encode_payload(loaded), wire)
        self.assertEqual(math.copysign(1, loaded["native_getup_playback"][0]["sequences"][0]["timing"]["last_input"]), -1)
        sequence.update(managed=True, inactive=False, retirement={"duration": 1., "start_clock": 3.})
        self.assertEqual(state_io.encode_payload(state_io.decode_payload(state_io.encode_payload(state))), state_io.encode_payload(state))

    def test_getup_graph72_captured_pose_requires_matching_destination(self):
        state = self.getup_graph_state(); sequence = state["native_getup_playback"][0]["sequences"][0]
        sequence["timing"].update(easing=True, offset=-1., ease_start=None, last_input=None, ease_end=2.)
        sequence["transition_frame"] = .5
        sequence["pose_snapshot"] = {"destination_frame": .5, "tracks": [{"bone": "Bip01",
            "translation": [1., -0., 3.], "rotation": [1., 0., 0., 0.], "scale": 1., "priority": 7}]}
        wire = state_io.encode_payload(state)
        self.assertEqual(state_io.encode_payload(state_io.decode_payload(wire)), wire)
        sequence["pose_snapshot"]["destination_frame"] = .75
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        sequence["pose_snapshot"] = None
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)

    def test_getup_graph72_native_cold_pose_cancelled_and_cached_masks_roundtrip(self):
        sentinel = -3.4028234663852886e38
        cases = [
            dict(timing=dict(easing=False, offset=None, ease_start=None, last_input=None,
                ease_end=.1, weighted_time=0., output_time=0.), retirement=dict(duration=.1, start_clock=None)),
            dict(timing=dict(easing=False, offset=0., ease_start=None, last_input=None,
                ease_end=.1, weighted_time=sentinel, output_time=sentinel), retirement=dict(duration=.1, start_clock=None),
                transition_frame=0., pose_snapshot=dict(destination_frame=0., tracks=[])),
            dict(inactive=True, timing=dict(easing=False, offset=0., ease_start=None, last_input=None,
                ease_end=.1, weighted_time=sentinel, output_time=sentinel)),
            dict(timing=dict(easing=False, offset=None, ease_start=None, last_input=0.,
                ease_end=.1, weighted_time=0., output_time=0.)),
            dict(timing=dict(easing=False, offset=-.5, ease_start=None, last_input=0.,
                ease_end=sentinel, weighted_time=0., output_time=0.)),
            dict(inactive=True, timing=dict(easing=False, offset=-1e8, ease_start=1e8, last_input=None,
                ease_end=1e8, weighted_time=sentinel, output_time=sentinel), retirement=dict(duration=.1, start_clock=1e8)),
        ]
        for index, change in enumerate(cases):
            with self.subTest(index=index):
                state = self.getup_graph_state(); graph = state["native_getup_playback"][0]
                sequence = graph["sequences"][0]; sequence.update(change)
                graph["resident_sequence"] = 0 if sequence["inactive"] or sequence["retirement"] is not None else 3
                state["native_animation_clocks"][0]["clock"] = 1e8 if index == 5 else .5
                wire = state_io.encode_payload(state)
                self.assertEqual(state_io.encode_payload(state_io.decode_payload(wire)), wire)
        state = self.getup_graph_state(); sequence = state["native_getup_playback"][0]["sequences"][0]
        sequence.update(cases[0]); sequence["retirement"]["start_clock"] = .5
        state["native_getup_playback"][0]["resident_sequence"] = 0
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)

    @staticmethod
    def combat_controller_state():
        state = make_state(); state["schema_version"] = 68; state["ai_rng_state"] = 1
        player = state["player"]["reference"]
        state["native_actor_values"] = [{"actor": player, "base": "content:oblivion.esm:000007",
            "owner": 0, "process": 0, "values": [[0., None, None, None] for _ in range(72)]}]
        for key in ("content:oblivion.esm:000901", "content:oblivion.esm:000902"):
            base = "content:oblivion.esm:000800"
            state["references"].append({"key": key, "base": base, "cell": state["player"]["cell"],
                "enabled": True, "deleted": False, "position": [0.] * 6, "inventory": [],
                "custom_state": {}, "owner": None, "lock_level": 0})
            state["native_actor_values"].append({"actor": key, "base": base, "owner": 1, "process": 1,
                "values": [[0., None, None, None] for _ in range(72)], "player_form_values": None})
        return state

    def test_inventory_script97_identity_roundtrip_rejects_shared_and_dangling_context(self):
        state = self.combat_controller_state()
        state["schema_version"] = 97
        owner = "dynamic:inventory-script:0000000000000001"
        state["next_dynamic_serial"] = 2
        state["player"]["inventory"] = [dict(base="content:oblivion.esm:0250a0", count=1,
            condition=-1., charge=-1., equipped_slots=0, hotkey=-1, owner="null",
            remaining_usage_time=-1., script_owner=owner)]
        state["script_instances"] = [dict(unit="original-inventory-script", context=owner, locals=[])]
        wire = state_io.encode_payload(state)
        loaded = state_io.decode_payload(wire)
        self.assertEqual(loaded["player"]["inventory"][0]["script_owner"], owner)
        self.assertNotEqual(owner, state["player"]["reference"])
        self.assertEqual(state_io.encode_payload(loaded), wire)
        for field, value in (("count", 2), ("script_owner", None),
                             ("script_owner", "dynamic:player:0000000000000001")):
            bad = copy.deepcopy(state)
            bad["player"]["inventory"][0][field] = value
            with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(bad)
        bad = copy.deepcopy(state)
        bad["references"][0]["inventory"].append(copy.deepcopy(state["player"]["inventory"][0]))
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(bad)
        state["schema_version"] = 96
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)

    def test_fire_weakness_preserves_source_and_remaining_time(self):
        state = self.combat_controller_state()
        state["schema_version"] = 113
        actor = state["native_actor_values"][1]
        effect = {"spell": "content:oblivion.esm:088b62", "magnitude": 1.0, "remaining": 7.25}
        actor["fire_weakness"] = [effect]
        loaded = state_io.decode_payload(state_io.encode_payload(state))
        self.assertEqual(next(a["fire_weakness"] for a in loaded["native_actor_values"]
                              if a["actor"] == actor["actor"]), [effect])
        actor["fire_weakness"].append(effect)
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)
        actor["fire_weakness"].pop()
        state["schema_version"] = 112
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)
        del actor["fire_weakness"]
        self.assertNotIn("fire_weakness", state_io.decode_payload(state_io.encode_payload(state))["native_actor_values"][1])

    def test_ingredient92_preserves_remaining_time_and_rejects_invalid_owners(self):
        state = self.combat_controller_state()
        state["schema_version"] = 92
        actor = state["native_actor_values"][0]
        actor["ingredient_restoration"] = [{"ingredient": "content:oblivion.esm:033681", "elapsed": .25}]
        wire = state_io.encode_payload(state)
        restored = state_io.decode_payload(wire)
        self.assertEqual(next(a for a in restored["native_actor_values"] if a["owner"] == 0)["ingredient_restoration"], actor["ingredient_restoration"])
        self.assertEqual(state_io.encode_payload(restored), wire)
        for change in ({"elapsed": 1}, {"elapsed": -1}, {"elapsed": math.nan},
                       {"ingredient": "dynamic:item:0000000000000001"}):
            bad = copy.deepcopy(state)
            bad["native_actor_values"][0]["ingredient_restoration"][0].update(change)
            with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(bad)
        state["native_actor_values"][1]["ingredient_restoration"] = actor["ingredient_restoration"]
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        del state["native_actor_values"][1]["ingredient_restoration"]
        state["schema_version"] = 91
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        del actor["ingredient_restoration"]
        self.assertNotIn("ingredient_restoration", state_io.decode_payload(state_io.encode_payload(state))["native_actor_values"][0])

    def test_ingredient98_retains_resolved_damage_and_rejects_legacy_downgrade(self):
        state = self.combat_controller_state()
        state["schema_version"] = 98
        effect = {"ingredient": "content:oblivion.esm:01ebff", "elapsed": 2,
                  "magnitude": -1, "duration": 3}
        state["native_actor_values"][0]["ingredient_restoration"] = [effect]
        wire = state_io.encode_payload(state)
        restored = state_io.decode_payload(wire)
        self.assertEqual(next(a for a in restored["native_actor_values"] if a["owner"] == 0)["ingredient_restoration"], [effect])
        self.assertEqual(state_io.encode_payload(restored), wire)
        for change in ({"elapsed": 3}, {"magnitude": -3}, {"duration": 1}, {"duration": math.nan}):
            bad = copy.deepcopy(state)
            bad["native_actor_values"][0]["ingredient_restoration"][0].update(change)
            with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(bad)
        state["schema_version"] = 97
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        state["native_actor_values"][0]["ingredient_restoration"] = [
            {"ingredient": "content:oblivion.esm:033681", "elapsed": .25}]
        old = state_io.decode_payload(state_io.encode_payload(state))
        old["schema_version"] = 98
        self.assertEqual(next(a for a in state_io.decode_payload(state_io.encode_payload(old))["native_actor_values"] if a["owner"] == 0)["ingredient_restoration"],
                         next(a for a in old["native_actor_values"] if a["owner"] == 0)["ingredient_restoration"])

    def test_endurance_ingredient102_roundtrip_and_legacy_rejection(self):
        state = self.combat_controller_state()
        state['schema_version'] = 102
        effect = dict(ingredient='content:oblivion.esm:03366c', elapsed=.25, actor_value=5)
        state['native_actor_values'][0]['ingredient_restoration'] = [effect]
        wire = state_io.encode_payload(state)
        restored = state_io.decode_payload(wire)
        self.assertEqual(next(a for a in restored['native_actor_values'] if a['owner'] == 0)
                         ['ingredient_restoration'], [effect])
        self.assertEqual(state_io.encode_payload(restored), wire)
        for change in ({'actor_value': 4}, {'elapsed': 1}, {'magnitude': -5, 'duration': 1}):
            bad = copy.deepcopy(state)
            bad['native_actor_values'][0]['ingredient_restoration'][0].update(change)
            with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(bad)
        state['schema_version'] = 101
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)

    def test_appearance133_complete_bases_and_legacy_absence(self):
        state = self.combat_controller_state()
        state["schema_version"] = 133
        face = dict(hair="content:oblivion.esm:090475", eyes="null", hair_length=0.5, hair_colour=[75, 50, 25],
                    shape=[0.25] * 50, asymmetry=[-0.5] * 30, texture=[1.0] * 50)
        state["player"]["appearance"] = face
        wire = state_io.encode_payload(state)
        restored = state_io.decode_payload(wire)
        self.assertEqual(restored["player"]["appearance"], face)
        self.assertEqual(state_io.encode_payload(restored), wire)
        for name, invalid in (("hair_length", -1), ("hair_colour", [0, 0, 256]), ("shape", [0] * 49),
                              ("eyes", "dynamic:eye:0000000000000001"), ("texture", [math.nan] * 50)):
            bad = copy.deepcopy(state)
            bad["player"]["appearance"][name] = invalid
            with self.assertRaises(state_io.RuntimeStateError):
                state_io.encode_payload(bad)
        state["schema_version"] = 132
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)
        del state["player"]["appearance"]
        self.assertNotIn("appearance", state_io.decode_payload(state_io.encode_payload(state))["player"])

    def test_skill_book101_history_roundtrip_and_legacy_absence(self):
        state = self.combat_controller_state()
        state['schema_version'] = 101
        books = ['content:oblivion.esm:0243fc', 'content:oblivion.esm:0243fd']
        state['player']['awarded_skill_books'] = books
        wire = state_io.encode_payload(state)
        restored = state_io.decode_payload(wire)
        self.assertEqual(restored['player']['awarded_skill_books'], books)
        self.assertEqual(state_io.encode_payload(restored), wire)
        for invalid in ([books[0], books[0]], ['dynamic:book:0000000000000001'], ['null']):
            bad = copy.deepcopy(state)
            bad['player']['awarded_skill_books'] = invalid
            with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(bad)
        state['schema_version'] = 100
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        del state['player']['awarded_skill_books']
        self.assertNotIn('awarded_skill_books', state_io.decode_payload(state_io.encode_payload(state))['player'])

    def test_ingredient100_preserves_separate_health_drains(self):
        state = self.combat_controller_state()
        state["schema_version"] = 100
        effect = dict(ingredient="content:oblivion.esm:04e940", elapsed=.25,
                      magnitude=-5, duration=1, actor_value=8)
        state["native_actor_values"][0]["ingredient_restoration"] = [effect, dict(effect, elapsed=.5)]
        wire = state_io.encode_payload(state)
        restored = state_io.decode_payload(wire)
        self.assertEqual(next(a for a in restored["native_actor_values"] if a["owner"] == 0)["ingredient_restoration"],
                         state["native_actor_values"][0]["ingredient_restoration"])
        self.assertEqual(state_io.encode_payload(restored), wire)
        for change in ({"elapsed": 1}, {"actor_value": 3}, {"duration": 120}, {"magnitude": 5}):
            bad = copy.deepcopy(state)
            bad["native_actor_values"][0]["ingredient_restoration"][0].update(change)
            with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(bad)
        state["schema_version"] = 99
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)

    def test_health_ingredient_restore_preserves_resource_and_remaining_time(self):
        state = self.combat_controller_state()
        state["schema_version"] = 101
        actor = next(a for a in state["native_actor_values"] if a["owner"] == 0)
        restore = dict(ingredient="content:oblivion.esm:06251e", elapsed=.5,
                       magnitude=1, duration=3, actor_value=8)
        drain = dict(ingredient="content:oblivion.esm:04e940", elapsed=.25,
                     magnitude=-5, duration=1, actor_value=8)
        actor["ingredient_restoration"] = [restore, drain]
        wire = state_io.encode_payload(state)
        loaded = state_io.decode_payload(wire)
        self.assertEqual(state_io.encode_payload(loaded), wire)
        self.assertEqual(next(a for a in loaded["native_actor_values"] if a["owner"] == 0)
                         ["ingredient_restoration"], [restore, drain])
        restore.update(magnitude=3, duration=6, elapsed=4.5)
        loaded = state_io.decode_payload(state_io.encode_payload(state))
        self.assertEqual(next(a for a in loaded["native_actor_values"] if a["owner"] == 0)
                         ["ingredient_restoration"][0], restore)
        restore.update(magnitude=1, duration=3, elapsed=.5)
        for change in ({"elapsed": 3}, {"duration": 1}, {"actor_value": 10}, {"magnitude": 4}):
            bad = copy.deepcopy(state)
            next(a for a in bad["native_actor_values"] if a["owner"] == 0)["ingredient_restoration"][0].update(change)
            with self.assertRaises(state_io.RuntimeStateError):
                state_io.encode_payload(bad)
        state["schema_version"] = 99
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)

    def test_scroll_chameleon93_preserves_sources_and_rejects_invented_lifetimes(self):
        state = self.combat_controller_state()
        state["schema_version"] = 93
        player = lambda s: next(a for a in s["native_actor_values"] if a["owner"] == 0)
        actor = player(state)
        actor["values"][46][1] = 25.
        effect = dict(scroll="content:oblivion.esm:084aeb", enchantment="content:oblivion.esm:05b044",
                      magnitude=25., elapsed=12.)
        actor["scroll_chameleon"] = [effect]
        wire = state_io.encode_payload(state)
        loaded = state_io.decode_payload(wire)
        self.assertEqual(state_io.encode_payload(loaded), wire)
        self.assertEqual(player(loaded)["scroll_chameleon"], [effect])
        for change in ({"elapsed": 30.}, {"elapsed": -1.}, {"elapsed": math.nan},
                       {"magnitude": 0.}, {"scroll": "dynamic:item:0000000000000001"}):
            bad = copy.deepcopy(state)
            player(bad)["scroll_chameleon"][0].update(change)
            with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(bad)
        bad = copy.deepcopy(state)
        player(bad)["scroll_chameleon"].append(effect)
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(bad)
        state["schema_version"] = 92
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        del actor["scroll_chameleon"]
        loaded = state_io.decode_payload(state_io.encode_payload(state))
        self.assertNotIn("scroll_chameleon", player(loaded))
        self.assertEqual(player(loaded)["values"][46], actor["values"][46])

    def test_fortify_effects_round_trip_with_independent_durations(self):
        state = self.combat_controller_state()
        state["schema_version"] = 124
        actor = next(a for a in state["native_actor_values"] if a["owner"] == 0)
        actor["fortify_effects"] = [
            dict(spell="content:oblivion.esm:177204", actor_value=8, magnitude=10., remaining=599.),
            dict(spell="content:oblivion.esm:177206", actor_value=9, magnitude=10., remaining=590.),
        ]
        encoded = state_io.encode_payload(state)
        decoded = state_io.decode_payload(encoded)
        restored = next(a for a in decoded["native_actor_values"] if a["owner"] == 0)
        self.assertEqual(restored["fortify_effects"], actor["fortify_effects"])
        self.assertEqual(state_io.encode_payload(decoded), encoded)

        actor["fortify_effects"].append(actor["fortify_effects"][0])
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)
        actor["fortify_effects"].pop()
        state["schema_version"] = 123
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)
        del actor["fortify_effects"]
        restored = next(a for a in state_io.decode_payload(state_io.encode_payload(state))["native_actor_values"]
                        if a["owner"] == 0)
        self.assertNotIn("fortify_effects", restored)

    def test_xeddefen_embrace_fortify_round_trips_on_a_nonplayer_actor(self):
        state = self.combat_controller_state()
        state["schema_version"] = 124
        actor = next(a for a in state["native_actor_values"] if a["owner"] == 1)
        effect = dict(spell="content:oblivion.esm:01706a", actor_value=8, magnitude=30., remaining=21.)
        actor["fortify_effects"] = [effect]
        encoded = state_io.encode_payload(state)
        restored = next(a for a in state_io.decode_payload(encoded)["native_actor_values"]
                        if a["actor"] == actor["actor"])
        self.assertEqual(restored["fortify_effects"], [effect])
        actor["fortify_effects"] = [dict(effect, spell="content:oblivion.esm:177204")]
        state_io.encode_payload(state)
        actor["fortify_effects"][0]["actor_value"] = 9
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)

    def test_captured_soul135_belongs_to_the_stack_or_loose_reference(self):
        state = make_state()
        state.update(schema_version=135, ai_rng_state=1)
        gem = state["player"]["inventory"][0]
        gem.update(base="content:oblivion.esm:000193", condition=-1, charge=-1, equipped_slots=0,
                   remaining_usage_time=-1, soul_level=2)
        loose = dict(key="content:oblivion.esm:000901", base="content:oblivion.esm:015b8e",
                     cell=state["player"]["cell"], enabled=True, deleted=False, position=[0.] * 6,
                     inventory=[], custom_state={}, owner=None, lock_level=0, soul_level=4)
        state["references"].append(loose)
        encoded = state_io.encode_payload(state)
        decoded = state_io.decode_payload(encoded)
        self.assertEqual(decoded["player"]["inventory"][0]["soul_level"], 2)
        self.assertEqual(decoded["references"][0]["soul_level"], 4)
        self.assertEqual(state_io.encode_payload(decoded), encoded)
        for obj in (gem, loose):
            level = obj["soul_level"]
            for invalid in (False, -1, 1.5, 6):
                obj["soul_level"] = invalid
                with self.assertRaises(state_io.RuntimeStateError):
                    state_io.encode_payload(state)
            obj["soul_level"] = level
        state["schema_version"] = 134
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)
        del gem["soul_level"]
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)
        del loose["soul_level"]
        old = state_io.decode_payload(state_io.encode_payload(state))
        self.assertNotIn("soul_level", old["player"]["inventory"][0])
        self.assertNotIn("soul_level", old["references"][0])

    def test_timed_magic134_preserves_independent_applications_and_legacy_absence(self):
        state = self.combat_controller_state()
        state["schema_version"] = 134
        actor = state["native_actor_values"][0]
        effect = dict(source="dynamic:shared-item:0000000000000001", origin=0, application=1,
                      code=int.from_bytes(b"REHE", "little"), actor_value=8, magnitude=3., duration=8., elapsed=2.5)
        actor["timed_magic"] = [effect, dict(effect, application=2, elapsed=0.)]
        wire = state_io.encode_payload(state)
        restored = state_io.decode_payload(wire)
        loaded_actor = next(a for a in restored["native_actor_values"] if a["actor"] == actor["actor"])
        self.assertEqual(loaded_actor["timed_magic"], actor["timed_magic"])
        self.assertEqual(state_io.encode_payload(restored), wire)
        for key, invalid in (("source", "dynamic:player:0000000000000001"), ("origin", 7), ("actor_value", 72),
                             ("application", 0), ("code", 0), ("elapsed", 8.), ("magnitude", math.nan)):
            bad = copy.deepcopy(state)
            bad["native_actor_values"][0]["timed_magic"][0][key] = invalid
            with self.assertRaises(state_io.RuntimeStateError):
                state_io.encode_payload(bad)
        state["schema_version"] = 133
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)
        del actor["timed_magic"]
        old = state_io.decode_payload(state_io.encode_payload(state))
        self.assertNotIn("timed_magic", old["native_actor_values"][0])

    def test_crafted_weapon_poison105_preserves_elapsed_and_rejects_legacy_loss(self):
        state = self.combat_controller_state()
        state["schema_version"] = 105
        actor = next(a for a in state["native_actor_values"] if a["owner"] == 1)
        recipient = actor["actor"]
        selected = lambda data: next(a for a in data["native_actor_values"] if a["actor"] == recipient)
        effect = dict(poison="dynamic:shared-item:0000000000000001",
                      attacker="dynamic:player:0000000000000001", magnitude=1., duration=5., elapsed=2.)
        actor["weapon_poison_effects"] = [effect]
        state["player"]["inventory"][0]["weapon_poison"] = effect["poison"]
        wire = state_io.encode_payload(state)
        loaded = state_io.decode_payload(wire)
        self.assertEqual(selected(loaded)["weapon_poison_effects"], [effect])
        self.assertEqual(state_io.encode_payload(loaded), wire)
        for mutation in ({"elapsed": 5.}, {"elapsed": -1.}, {"elapsed": math.nan},
                         {"magnitude": 2.}, {"duration": 6.}, {"attacker": "null"},
                         {"poison": "dynamic:native-reference:0000000000000001"}):
            bad = copy.deepcopy(state)
            selected(bad)["weapon_poison_effects"][0].update(mutation)
            with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(bad)
        state["schema_version"] = 104
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        del actor["weapon_poison_effects"]
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        state["player"]["inventory"][0]["weapon_poison"] = None
        self.assertNotIn("weapon_poison_effects", selected(state_io.decode_payload(state_io.encode_payload(state))))

    def test_timed_melee_enchantment_modifiers_round_trip(self):
        state = self.combat_controller_state()
        state["schema_version"] = 117
        recipient = next(a for a in state["native_actor_values"] if a["owner"] == 1)
        attacker = next(a["actor"] for a in state["native_actor_values"] if a["owner"] == 0)
        modifier = dict(enchantment="content:oblivion.esm:0cbc57", other_actor=attacker,
                        actor_value=49, delta=1., remaining=3.)
        fire = dict(modifier, enchantment="content:knights.esp:000dc4", actor_value=8, delta=-2., remaining=1.5)
        fear = dict(fire, actor_value=255, delta=1., remaining=5.)
        shock = dict(fire, enchantment="content:oblivion.esm:090c46", delta=-30.)
        weakness = dict(shock, actor_value=68, delta=-100.)
        recipient["melee_enchantment_modifiers"] = [modifier, fire, fear, shock, weakness]
        wire = state_io.encode_payload(state)
        loaded = state_io.decode_payload(wire)
        actor = next(a for a in loaded["native_actor_values"] if a["owner"] == 1)
        self.assertEqual(actor["melee_enchantment_modifiers"], [modifier, fire, fear, shock, weakness])
        self.assertEqual(state_io.encode_payload(loaded), wire)
        recipient["melee_enchantment_modifiers"].append(modifier)
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)
        recipient["melee_enchantment_modifiers"].pop()
        state["schema_version"] = 116
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)

    def test_potion_attributes94_preserve_stacked_sources_and_legacy_unknown_modifiers(self):
        state = self.combat_controller_state()
        state["schema_version"] = 94
        player = lambda s: next(a for a in s["native_actor_values"] if a["owner"] == 0)
        actor = player(state)
        actor["values"][1][1] = actor["values"][2][1] = -2.
        effect = dict(potion="content:oblivion.esm:0b1201", duration=60., elapsed=39.,
                      modifiers=[dict(attribute=1, delta=-1.), dict(attribute=2, delta=-1.)])
        second = copy.deepcopy(effect); second["elapsed"] = 12.
        actor["potion_attribute_effects"] = [effect, second]
        payload = state_io.encode_payload(state)
        loaded = state_io.decode_payload(payload)
        self.assertEqual(player(loaded)["potion_attribute_effects"], [effect, second])
        self.assertEqual(state_io.encode_payload(loaded), payload)
        for mutation in ({"elapsed": 60.}, {"elapsed": -1.}, {"duration": 0.},
                         {"elapsed": math.nan}, {"potion": "dynamic:item:0000000000000001"},
                         {"modifiers": []}, {"modifiers": [dict(attribute=8, delta=-1.)]},
                         {"modifiers": [dict(attribute=1, delta=0.)]},
                         {"modifiers": [dict(attribute=1, delta=math.inf)]},
                         {"modifiers": [dict(attribute=1, delta=-1.), dict(attribute=1, delta=-1.)]}):
            bad = copy.deepcopy(state)
            player(bad)["potion_attribute_effects"][0].update(mutation)
            with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(bad)
        literal = struct.pack("<ffIBfBf", 60., 39., 2, 1, -1., 2, -1.)
        offset = payload.index(literal)
        bad = bytearray(payload); struct.pack_into("<I", bad, offset + 8, 9)
        with self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(bytes(bad))
        state["schema_version"] = 93
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        del actor["potion_attribute_effects"]
        loaded = state_io.decode_payload(state_io.encode_payload(state))
        self.assertNotIn("potion_attribute_effects", player(loaded))
        self.assertEqual(player(loaded)["values"][1:3], actor["values"][1:3])

    def test_greater_power95_history_roundtrip_malformed_and_legacy_unknown(self):
        state = self.combat_controller_state()
        state["schema_version"] = 95
        player = lambda s: next(a for a in s["native_actor_values"] if a["owner"] == 0)
        power = dict(spell="content:oblivion.esm:047ade", used_at=23.75)
        player(state)["used_powers"] = [power]
        wire = state_io.encode_payload(state)
        loaded = state_io.decode_payload(wire)
        self.assertEqual(player(loaded)["used_powers"], [power])
        self.assertEqual(state_io.encode_payload(loaded), wire)
        for mutation in ({"used_at": -1.}, {"used_at": math.nan}, {"used_at": True},
                         {"spell": "dynamic:spell:0000000000000001"}):
            bad = copy.deepcopy(state)
            player(bad)["used_powers"][0].update(mutation)
            with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(bad)
        bad = copy.deepcopy(state)
        player(bad)["used_powers"].append(power)
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(bad)
        state["schema_version"] = 94
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        del player(state)["used_powers"]
        loaded = state_io.decode_payload(state_io.encode_payload(state))
        self.assertNotIn("used_powers", player(loaded))

    def test_arrow96_launch_snapshot_roundtrip_and_invalid_ownership(self):
        state = self.combat_controller_state()
        state["schema_version"] = 96
        state["next_arrow_projectile"] = 2
        arrow = dict(id=1, caster=state["player"]["reference"],
                     bow="content:oblivion.esm:047aca", ammunition="content:oblivion.esm:017829",
                     cell=state["player"]["cell"], position=[10., -0., 30.], velocity=[100., 0., 50.],
                     damage=8., gravity_factor=2., distance=0., maximum_distance=12000.,
                     model="weapons/iron/arrow.nif")
        state["native_arrow_projectiles"] = [arrow]
        wire = state_io.encode_payload(state)
        loaded = state_io.decode_payload(wire)
        self.assertEqual(loaded["native_arrow_projectiles"], [arrow])
        self.assertEqual(state_io.encode_payload(loaded), wire)
        self.assertEqual(math.copysign(1., loaded["native_arrow_projectiles"][0]["position"][1]), -1.)
        current = copy.deepcopy(state)
        current["schema_version"] = 115
        for charged in (True, False):
            current["native_arrow_projectiles"][0]["enchanted"] = charged
            decoded = state_io.decode_payload(state_io.encode_payload(current))
            self.assertIs(decoded["native_arrow_projectiles"][0]["enchanted"], charged)
        current["schema_version"] = 114
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(current)
        current["schema_version"] = 125
        current["native_arrow_projectiles"][0]["poison"] = "content:oblivion.esm:013205"
        decoded = state_io.decode_payload(state_io.encode_payload(current))
        self.assertEqual(decoded["native_arrow_projectiles"], current["native_arrow_projectiles"])
        current["schema_version"] = 124
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(current)
        current["native_arrow_projectiles"][0]["poison"] = "dynamic:shared-item:0000000000000002"
        current["schema_version"] = 133
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(current)
        current["schema_version"] = 134
        decoded = state_io.decode_payload(state_io.encode_payload(current))
        self.assertEqual(decoded["native_arrow_projectiles"], current["native_arrow_projectiles"])
        crafted_bow = copy.deepcopy(current)
        shot = crafted_bow["native_arrow_projectiles"][0]
        shot.update(enchanted=True, bow="dynamic:shared-item:0000000000000003")
        decoded = state_io.decode_payload(state_io.encode_payload(crafted_bow))
        self.assertEqual(decoded["native_arrow_projectiles"][0], shot)
        shot["enchanted"] = False
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(crafted_bow)
        shot.update(enchanted=True, bow="dynamic:reference:0000000000000003")
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(crafted_bow)
        current["native_arrow_projectiles"][0]["poison"] = "dynamic:reference:0000000000000002"
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(current)
        for mutation in ({"caster": "content:oblivion.esm:001234"}, {"id": 2},
                         {"gravity_factor": -1.}, {"damage": math.nan}, {"model": ""}):
            bad = copy.deepcopy(state)
            bad["native_arrow_projectiles"][0].update(mutation)
            with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(bad)
        bad = copy.deepcopy(state)
        bad["native_arrow_projectiles"].append(arrow)
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(bad)
        state["schema_version"] = 95
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        state["native_arrow_projectiles"] = []
        state["next_arrow_projectile"] = 1
        loaded = state_io.decode_payload(state_io.encode_payload(state))
        self.assertNotIn("native_arrow_projectiles", loaded)

    @classmethod
    def melee_paralysis_state(cls):
        state = cls.combat_controller_state()
        state["schema_version"] = 70
        state["physical_actions"] = {"next": 4, "pending": []}
        state["native_actor_values"].sort(key=lambda actor: actor["actor"])
        actor = state["native_actor_values"][1]
        actor["values"][48][1] = 1.
        actor["melee_paralysis"] = [
            dict(cause=1, duration=10., elapsed=0., applied=False, terminated=True, removed=False),
            dict(cause=2, duration=10., elapsed=2., applied=True, terminated=False, removed=False),
            dict(cause=3, duration=10., elapsed=10., applied=True, terminated=True, removed=True)]
        return state

    def test_melee_paralysis70_preserves_ordered_lifecycle_and_modifier(self):
        state = self.melee_paralysis_state()
        payload = state_io.encode_payload(state)
        loaded = state_io.decode_payload(payload)
        self.assertEqual(loaded["native_actor_values"][1]["melee_paralysis"],
                         state["native_actor_values"][1]["melee_paralysis"])
        self.assertEqual(loaded["native_actor_values"][1]["values"], state["native_actor_values"][1]["values"])
        self.assertEqual(state_io.encode_payload(loaded), payload)
        state["schema_version"] = 69
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        with self.assertRaises(state_io.RuntimeStateError): state_io.mutate_for_acceptance(state, "legacy")
        del state["native_actor_values"][1]["melee_paralysis"]
        legacy = state_io.decode_payload(state_io.encode_payload(state))
        legacy["schema_version"] = 70
        migrated = state_io.decode_payload(state_io.encode_payload(legacy))
        self.assertNotIn("melee_paralysis", migrated["native_actor_values"][1])
        self.assertEqual(migrated["native_actor_values"][1]["values"][48][1], 1.)

    def test_melee_paralysis70_literal_wire_and_corruption(self):
        state = self.melee_paralysis_state()
        effect = state["native_actor_values"][1]["melee_paralysis"][1]
        effect["cause"] = 0x1122334455667788
        state["physical_actions"]["next"] = effect["cause"] + 1
        state["native_actor_values"][1]["melee_paralysis"] = [effect]
        wire = state_io.encode_payload(state)
        literal = struct.pack("<QffB", effect["cause"], 10., 2., 1)
        offset = wire.index(literal)
        for flags in (4, 8, 255):
            bad = bytearray(wire); bad[offset + 16] = flags
            with self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(bytes(bad))
        bad = bytearray(wire); struct.pack_into("<I", bad, offset - 4, 0xffffffff)
        with self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(bytes(bad))
        with self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(wire[:offset + 16])

    def test_melee_paralysis70_rejects_invalid_lifecycle_and_identity(self):
        cases = [("cause", 0), ("cause", 3), ("cause", 4), ("cause", True),
            ("duration", -1.), ("duration", float("inf")), ("elapsed", -1.),
            ("elapsed", 11.), ("elapsed", 10.), ("applied", False),
            ("removed", True), ("applied", 1)]
        for key, value in cases:
            with self.subTest(key=key, value=value):
                state = self.melee_paralysis_state()
                state["native_actor_values"][1]["melee_paralysis"][1][key] = value
                with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        state = self.melee_paralysis_state(); state["physical_actions"]["pending"] = [2]
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        # Sparse modifier storage and effect ownership are independent.
        state = self.melee_paralysis_state(); state["native_actor_values"][1]["values"][48][1] = None
        loaded = state_io.decode_payload(state_io.encode_payload(state))
        self.assertIsNone(loaded["native_actor_values"][1]["values"][48][1])
        self.assertEqual(loaded["native_actor_values"][1]["melee_paralysis"],
                         state["native_actor_values"][1]["melee_paralysis"])

    def test_combat_controllers68_literal_wire_and_legacy_rewrite(self):
        state = self.combat_controller_state(); state["schema_version"] = 67
        legacy = state_io.encode_payload(state)
        owner, other = [r["key"] for r in state["references"]]
        player = state["player"]["reference"]
        state["schema_version"] = 68
        state["combat_controllers"] = {owner: [
            {"target": player, "priority": (1 << 31) - 1, "marker": 255, "value_0c": -0.0, "value_10": 1.25},
            {"target": other, "priority": -(1 << 31), "marker": 0, "value_0c": -2.5, "value_10": -0.0}], other: []}
        def key(value):
            raw = value.encode(); return struct.pack("<I", len(raw)) + raw
        suffix = (struct.pack("<I", 2) + key(owner) + struct.pack("<I", 2)
            + key(player) + struct.pack("<iBII", (1 << 31) - 1, 255, 0x80000000, 0x3fa00000)
            + key(other) + struct.pack("<iBII", -(1 << 31), 0, 0xc0200000, 0x80000000)
            + key(other) + struct.pack("<I", 0))
        prefix = bytearray(legacy); struct.pack_into("<I", prefix, len(state_io.MAGIC), 68)
        expected = bytes(prefix) + suffix
        self.assertEqual(state_io.encode_payload(state), expected)
        loaded = state_io.decode_payload(expected)
        self.assertEqual(loaded["combat_controllers"], state["combat_controllers"])
        self.assertEqual(state_io.encode_payload(loaded), expected)
        self.assertEqual(struct.pack("<f", loaded["combat_controllers"][owner][0]["value_0c"]), b"\x00\x00\x00\x80")
        for size in range(len(legacy), len(expected)):
            with self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(expected[:size])
        self.assertNotIn("combat_controllers", state_io.decode_payload(legacy))
        body = struct.pack("<4sII", b"VERS", 4, 67) + struct.pack("<4sI", b"DATA", len(legacy)) + legacy
        record = struct.pack("<4sIII", b"T4ST", len(body), 0, 0) + body
        with tempfile.TemporaryDirectory() as directory:
            source = Path(directory)/"old.omwsave"; target = Path(directory)/"new.omwsave"
            source.write_bytes(record)
            state_io.write_save(source, target, state_io.decode_payload(legacy))
            self.assertEqual(state_io.load_save(target)["combat_controllers"], {})

    def test_combat_controllers68_reject_invalid_owners_targets_payloads_and_order(self):
        state = self.combat_controller_state()
        owner, other = [r["key"] for r in state["references"]]
        player = state["player"]["reference"]
        entry = {"target": player, "priority": 200, "marker": 1, "value_0c": 0., "value_10": 0.}
        state["combat_controllers"] = {owner: [entry]}
        state_io.encode_payload(state)
        for key in ("null", player, "content:oblivion.esm:000014", "content:oblivion.esm:00dead"):
            bad = copy.deepcopy(state); bad["combat_controllers"][key] = []
            with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(bad)
        for field, values in {"target": ("null", owner, "content:oblivion.esm:000014", "content:oblivion.esm:00dead"),
                "priority": (True, 1 << 31, -(1 << 31) - 1), "marker": (True, -1, 256),
                "value_0c": (float('nan'), float('inf'), 1e100),
                "value_10": (float('nan'), float('inf'), 1e100)}.items():
            for value in values:
                bad = copy.deepcopy(state); bad["combat_controllers"][owner][0][field] = value
                with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(bad)
        bad = copy.deepcopy(state); bad["combat_controllers"][owner].append(copy.deepcopy(entry))
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(bad)
        bad["combat_controllers"][owner][1].update(target=other, priority=201)
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(bad)
        state["schema_version"] = 67
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)

    def test_hidden_player_combat_package69_preserves_wire_and_legacy_rejection(self):
        state = self.combat_controller_state(); state["schema_version"] = 69
        player, target = state["player"]["reference"], state["references"][0]["key"]
        state["combat_controllers"] = {player: [{"target": target, "priority": 200,
            "marker": 1, "value_0c": -0., "value_10": 1.25}]}
        raw = state_io.encode_payload(state)
        loaded = state_io.decode_payload(raw)
        self.assertEqual(loaded["combat_controllers"], state["combat_controllers"])
        self.assertEqual(state_io.encode_payload(loaded), raw)
        self.assertEqual(struct.pack("<f", loaded["combat_controllers"][player][0]["value_0c"]), b"\x00\x00\x00\x80")
        old = bytearray(raw); struct.pack_into("<I", old, len(state_io.MAGIC), 68)
        with self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(old)
        state["schema_version"] = 68
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        state["combat_controllers"] = {}
        migrated = state_io.decode_payload(state_io.encode_payload(state)); migrated["schema_version"] = 69
        self.assertEqual(state_io.decode_payload(state_io.encode_payload(migrated))["combat_controllers"], {})
        state["schema_version"] = 69; state["combat_controllers"] = {player: []}
        self.assertEqual(state_io.decode_payload(state_io.encode_payload(state))["combat_controllers"], {player: []})
        state["combat_controllers"][player] = [{"target": player, "priority": 200,
            "marker": 1, "value_0c": 0., "value_10": 0.}]
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)

    def test_friend_hits67_preserves_empty_owner_duplicates_and_exact_timer_bits(self):
        state = make_state(); state["schema_version"] = 67; state["ai_rng_state"] = 1
        actor = state["player"]["reference"]
        state["native_actor_values"] = [{"actor": actor, "base": "content:oblivion.esm:000007",
            "owner": 0, "process": 0, "values": [[0., None, None, None] for _ in range(72)]}]
        entries = [{"target": actor, "count": 0, "elapsed": -0.0},
                   {"target": actor, "count": 65535, "elapsed": 1.25},
                   {"target": actor, "count": 1, "elapsed": -2.5}]
        state["friend_hit_counters"] = {actor: entries}
        payload = state_io.encode_payload(state)
        loaded = state_io.decode_payload(payload)
        self.assertEqual(loaded["friend_hit_counters"], state["friend_hit_counters"])
        self.assertEqual(struct.pack("<f", loaded["friend_hit_counters"][actor][0]["elapsed"]), b"\x00\x00\x00\x80")
        self.assertEqual(state_io.encode_payload(loaded), payload)
        with self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(payload[:-1])
        state["friend_hit_counters"][actor] = []
        self.assertEqual(state_io.decode_payload(state_io.encode_payload(state))["friend_hit_counters"], {actor: []})
        state["schema_version"] = 66
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        state["friend_hit_counters"] = {}
        self.assertNotIn("friend_hit_counters", state_io.decode_payload(state_io.encode_payload(state)))

    def test_friend_hits67_rejects_invalid_owners_counts_targets_and_timers(self):
        state = make_state(); state["schema_version"] = 67; state["ai_rng_state"] = 1
        actor = state["player"]["reference"]
        state["native_actor_values"] = [{"actor": actor, "base": "content:oblivion.esm:000007",
            "owner": 0, "process": 0, "values": [[0., None, None, None] for _ in range(72)]}]
        for field, values in {"count": (True, -1, 65536), "elapsed": (float('nan'), float('inf'), 1e100),
                              "target": ('null', 'content:oblivion.esm:000014', 'content:oblivion.esm:00dead')}.items():
            for value in values:
                entry = {"target": actor, "count": 1, "elapsed": 0.0}; entry[field] = value
                state["friend_hit_counters"] = {actor: [entry]}
                with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        state["friend_hit_counters"] = {'content:oblivion.esm:00dead': []}
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)


    def test_disposition_v66_preserves_signed_entries_and_rejects_old_or_dangling_state(self):
        state = make_state()
        state["schema_version"] = 66
        state["ai_rng_state"] = 1
        actor = state["player"]["reference"]
        state["native_actor_values"] = [{"actor": actor, "base": "content:oblivion.esm:000007",
            "owner": 0, "process": 0, "values": [[0., None, None, None] for _ in range(72)]}]
        for value in (0, -7, -(1 << 31), (1 << 31) - 1):
            state["disposition_modifiers"] = [{"actor": actor, "target": actor, "value": value}]
            payload = state_io.encode_payload(state)
            self.assertEqual(state_io.decode_payload(payload)["disposition_modifiers"], state["disposition_modifiers"])
            with self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(payload[:-1])
        for value in (True, 1 << 31, -(1 << 31) - 1):
            bad = copy.deepcopy(state); bad["disposition_modifiers"][0]["value"] = value
            with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(bad)
        bad = copy.deepcopy(state); bad["disposition_modifiers"][0]["target"] = "content:oblivion.esm:00dead"
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(bad)
        state["schema_version"] = 65
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        state["disposition_modifiers"] = []
        self.assertNotIn("disposition_modifiers", state_io.decode_payload(state_io.encode_payload(state)))

    def test_friendly_hit_flags65_exact_wire_and_migration(self):
        state = self.movement_state(); state['schema_version'] = 64
        legacy = state_io.encode_payload(state)
        self.assertNotIn('ignore_friendly_hits', state_io.decode_payload(legacy))
        prefix = bytearray(legacy); struct.pack_into('<I',prefix,len(state_io.MAGIC),65)
        state['schema_version'] = 65
        a = 'content:oblivion.esm:000321'; b = state['player']['reference']
        state['ignore_friendly_hits'] = {b:True,a:False}
        def wire(rows):
            result = bytes(prefix) + struct.pack('<I',len(rows))
            for key,ignored in rows:
                raw = key.encode(); result += struct.pack('<I',len(raw)) + raw + bytes([ignored])
            return result
        payload = state_io.encode_payload(state)
        self.assertEqual(payload,wire([(a,0),(b,1)]))
        self.assertEqual(state_io.decode_payload(payload)['ignore_friendly_hits'],{a:False,b:True})
        for rows in ([(a,0),(a,1)],[(b,0),(a,1)],[(a,2)],[('null',0)],
                     [('content:Oblivion.esm:000321',0)],[('content:oblivion.esm:000014',0)],
                     [('dynamic:missing-reference:0000000000000001',0)]):
            with self.subTest(rows=rows),self.assertRaises(state_io.RuntimeStateError):state_io.decode_payload(wire(rows))
        with self.assertRaises(state_io.RuntimeStateError):state_io.decode_payload(payload[:-1])
        for bad in (None,[],{a:0},{a:1},{a:'false'},{'null':False}):
            state['ignore_friendly_hits']=bad
            with self.subTest(bad=bad),self.assertRaises(state_io.RuntimeStateError):state_io.encode_payload(state)
        state['schema_version']=64; state['ignore_friendly_hits']={a:False}
        with self.assertRaises(state_io.RuntimeStateError):state_io._upgrade_friendly_hit_flags(state)
        state['ignore_friendly_hits']={}; state_io._upgrade_friendly_hit_flags(state)
        self.assertEqual(state['ignore_friendly_hits'],{})

    def test_spoken_history_migration_preserves_current_and_rejects_legacy_invention(self):
        a = "content:oblivion.esm:0150c7"
        state = self.movement_state()
        state_io._upgrade_spoken_dialogue_history(state)
        self.assertEqual(state["spoken_dialogue_infos"], [])
        state["spoken_dialogue_infos"] = [a]
        with self.assertRaises(state_io.RuntimeStateError):
            state_io._upgrade_spoken_dialogue_history(state)
        state["schema_version"] = 64
        state_io._upgrade_spoken_dialogue_history(state)
        self.assertEqual(state["spoken_dialogue_infos"], [a])

    def test_spoken_history64_exact_wire_legacy_and_rejections(self):
        state = self.movement_state()
        old = state_io.encode_payload(state)
        self.assertNotIn("spoken_dialogue_infos", state_io.decode_payload(old))
        state["schema_version"] = 64
        a, b = "content:oblivion.esm:0150c7", "dynamic:dialogue:0000000000000001"
        state["spoken_dialogue_infos"] = [b, a]
        prefix = bytearray(old)
        struct.pack_into("<I", prefix, len(state_io.MAGIC), 64)
        def wire(keys):
            tail = struct.pack("<I", len(keys))
            for key in keys:
                raw = key.encode()
                tail += struct.pack("<I", len(raw)) + raw
            return bytes(prefix) + tail
        payload = state_io.encode_payload(state)
        self.assertEqual(payload, wire([a, b]))
        self.assertEqual(state_io.decode_payload(payload)["spoken_dialogue_infos"], [a, b])
        for keys in ([a,a], [b,a], ["null"], ["content:Oblivion.esm:0150c7"],
                     ["content:oblivion.esm:150c7"], ["dynamic:dialogue:0000000000000000"]):
            with self.subTest(keys=keys), self.assertRaises(state_io.RuntimeStateError):
                state_io.decode_payload(wire(keys))
        for bad in (payload[:-1], bytes(prefix) + struct.pack("<I", 0xffffffff)):
            with self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(bad)
        for keys in ([a,a], ["null"], None, {}, [True]):
            state["spoken_dialogue_infos"] = keys
            with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        state["spoken_dialogue_infos"] = [a]
        state["schema_version"] = 63
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)


    def loose_weapon_state(self):
        state = self.ownership_state(); state["schema_version"] = 53
        state["native_loose_weapons"] = [{
            "reference": state["references"][0]["key"], "base": state["references"][0]["base"],
            "model": "meshes/weapons/iron/shortsword.nif", "asset_hash": "00112233445566778899aabbccddeeff",
            "physical_scale": 1.25, "scene_collision_flags": 0x010d,
            "body": {"record": 12, "node_record": 8, "rotation": [1.,0.,0.,0.,1.,0.,0.,0.,1.],
                "position": [1.25,-2.,64.], "linear_velocity": [3.,4.,-5.], "angular_velocity": [-.5,.25,-0.],
                "native_packed_velocity": {"linear": [1.,2.,3.,-0.], "angular": [4.,5.,6.,.125]}, "native_motion": 1},
            "root_local": {"rotation": [1.,0.,0.,0.,1.,0.,0.,0.,1.], "position": [2.,3.,4.], "scale": .75}}]
        return state

    def test_loose_weapon53_literal_wire_legacy_absence_and_corruption(self):
        state = self.loose_weapon_state()
        old = copy.deepcopy(state); old["schema_version"] = 52; del old["native_loose_weapons"]
        legacy = state_io.encode_payload(old)
        self.assertNotIn("native_loose_weapons", state_io.decode_payload(legacy))
        prefix = bytearray(legacy); prefix[len(state_io.MAGIC)] = 53
        suffix = bytes.fromhex(
        "010000002500000064796e616d69633a64726f707065642d6974656d3a303030303030303030303030303030311b0000"
        "00636f6e74656e743a6f626c6976696f6e2e65736d3a303030323030220000006d65736865732f776561706f6e732f69"
        "726f6e2f73686f727473776f72642e6e6966200000003030313132323333343435353636373738383939616162626363"
        "6464656566660000a03f0d010c000000080000000000803f0000000000000000000000000000803f0000000000000000"
        "000000000000803f0000a03f000000c00000804200004040000080400000a0c0000000bf0000803e000000800000803f"
        "000000400000404000000080000080400000a0400000c0400000003e01010000803f0000000000000000000000000000"
        "803f0000000000000000000000000000803f0000004000004040000080400000403f")
        # Namespace-prefix punctuation must follow native FormKey tuple order,
        # independent of the input owner list or the serialized ':' delimiter.
        multiple = self.loose_weapon_state()
        keys = ["dynamic:a:0000000000000001", "dynamic:a-:0000000000000001"]
        refs = [copy.deepcopy(multiple["references"][0]) for _ in keys]
        weapons = [copy.deepcopy(multiple["native_loose_weapons"][0]) for _ in keys]
        for key, ref, weapon in zip(keys, refs, weapons):
            ref["key"] = key; weapon["reference"] = key
        multiple["references"] = refs
        multiple["native_loose_weapons"] = list(reversed(weapons))
        old_key_size = len(state["native_loose_weapons"][0]["reference"].encode())
        entry_tail = suffix[4 + 4 + old_key_size:]
        ordered_suffix = struct.pack("<I", 2) + b"".join(
            struct.pack("<I", len(key)) + key.encode() + entry_tail for key in keys)
        encoded = state_io.encode_payload(multiple)
        self.assertEqual(encoded[-len(ordered_suffix):], ordered_suffix)
        self.assertEqual([entry["reference"] for entry in state_io.decode_payload(encoded)["native_loose_weapons"]], keys)
        expected = bytes(prefix) + suffix
        self.assertEqual(state_io.encode_payload(state), expected)
        restored = state_io.decode_payload(expected)
        self.assertEqual(state_io.encode_payload(restored), expected)
        self.assertEqual(restored["native_loose_weapons"], state["native_loose_weapons"])
        self.assertEqual(math.copysign(1, restored["native_loose_weapons"][0]["body"]["angular_velocity"][2]), -1)
        self.assertEqual(math.copysign(1, restored["native_loose_weapons"][0]["body"]["native_packed_velocity"]["linear"][3]), -1)
        del state["native_loose_weapons"][0]["root_local"]
        absent = expected[:-53] + b"\0"
        self.assertEqual(state_io.encode_payload(state), absent)
        self.assertNotIn("root_local", state_io.decode_payload(absent)["native_loose_weapons"][0])
        old["schema_version"] = 53
        self.assertEqual(state_io.encode_payload(old), bytes(prefix) + bytes(4))
        for cut in range(len(prefix), len(expected)):
            with self.subTest(cut=cut), self.assertRaises(state_io.RuntimeStateError):
                state_io.decode_payload(expected[:cut])
        duplicate = bytes(prefix) + b"\2\0\0\0" + suffix[4:] * 2
        with self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(duplicate)
        for offset, value in ((-53, 2), (-54, 6)):
            bad = bytearray(expected); bad[offset] = value
            with self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(bytes(bad))

    def test_loose_weapon53_save_rewrite_preserves_snapshot_and_opaque_records(self):
        state = self.loose_weapon_state()
        legacy = copy.deepcopy(state); legacy["schema_version"] = 52; del legacy["native_loose_weapons"]
        payload = state_io.encode_payload(legacy)
        body = struct.pack("<4sII", b"VERS", 4, 52) + struct.pack("<4sI", b"DATA", len(payload)) + payload
        record = struct.pack("<4sIII", b"T4ST", len(body), 0, 0) + body
        tail = struct.pack("<4sIII", b"TEST", 12, 0, 0) + struct.pack("<4sI", b"DATA", 4) + b"keep"
        with tempfile.TemporaryDirectory() as directory:
            source = Path(directory)/"source.omwsave"; target = Path(directory)/"target.omwsave"
            source.write_bytes(record + tail)
            state_io.write_save(source, target, legacy)
            self.assertEqual(state_io.load_save(target)["native_loose_weapons"], [])
            state_io.write_save(source, target, state)
            self.assertEqual(state_io.load_save(target)["native_loose_weapons"], state["native_loose_weapons"])
            self.assertTrue(target.read_bytes().endswith(tail))
            self.assertEqual(source.read_bytes(), record + tail)
            before = target.read_bytes()
            invalid = copy.deepcopy(state); invalid["schema_version"] = 52
            with self.assertRaises(state_io.RuntimeStateError): state_io.write_save(source, target, invalid)
            self.assertEqual(target.read_bytes(), before)

    def test_loose_weapon53_rejects_invalid_identity_motion_geometry(self):
        original = self.loose_weapon_state()
        for path, value in (
            (("schema_version",), 52), (("references",), []),
            (("native_loose_weapons",0,"base"), "content:oblivion.esm:000007"),
            (("native_loose_weapons",0,"reference"), original["player"]["reference"]),
            (("native_loose_weapons",0,"model"), "meshes/../weapon.nif"),
            (("native_loose_weapons",0,"asset_hash"), "A"*32),
            (("native_loose_weapons",0,"physical_scale"), 0),
            (("native_loose_weapons",0,"scene_collision_flags"), 65536),
            (("native_loose_weapons",0,"body","native_motion"), 6),
            (("native_loose_weapons",0,"body","rotation",0), -1),
            (("native_loose_weapons",0,"body","linear_velocity",0), math.inf),
            (("native_loose_weapons",0,"body","native_packed_velocity","angular",3), math.nan),
            (("native_loose_weapons",0,"root_local","scale"), -1),
            (("native_loose_weapons",0,"root_local","rotation",4), 2)):
            state = copy.deepcopy(original); target = state
            for part in path[:-1]: target = target[part]
            target[path[-1]] = value
            with self.subTest(path=path), self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        for field in ("native_packed_velocity", "native_motion"):
            state = copy.deepcopy(original); del state["native_loose_weapons"][0]["body"][field]
            with self.subTest(field=field), self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)

    def ownership_state(self):
        state = make_state()
        state["ai_rng_state"] = 1
        state["references"] = [{
            "key": "dynamic:dropped-item:0000000000000001",
            "base": "content:oblivion.esm:000200",
            "cell": state["player"]["cell"], "enabled": True, "deleted": False,
            "position": [0.] * 6, "owner": None, "lock_level": 0,
            "inventory": [], "custom_state": {}}]
        return state

    def test_inventory_extra_scale48_preserves_presence_bits_and_rejects_bad_wire(self):
        state = self.ownership_state(); state["schema_version"] = 48
        item = state["player"]["inventory"][0]
        state["references"][0]["inventory"] = [copy.deepcopy(item)]
        state["references"][0]["inventory"][0]["hotkey"] = -1
        for bits in (None, 0, 0x80000000, 1, 0x80000001, 0x3F800000,
                     0x3E051EB8, 0xC0000000, 0x7F7FFFFF, 0xFF7FFFFF):
            value = None if bits is None else struct.unpack("<f", struct.pack("<I", bits))[0]
            for target in (item, state["references"][0]["inventory"][0]):
                target["extra_scale"] = value
            payload = state_io.encode_payload(state)
            restored = state_io.decode_payload(payload)
            for target in (restored["player"]["inventory"][0], restored["references"][0]["inventory"][0]):
                if bits is None: self.assertIsNone(target["extra_scale"])
                else: self.assertEqual(struct.unpack("<I", struct.pack("<f", target["extra_scale"]))[0], bits)
            self.assertEqual(state_io.encode_payload(restored), payload)
            prefix = struct.pack("<f", 812.5) + b"\0" + struct.pack("<I", 4) + b"null"
            offset = payload.index(prefix) + len(prefix)
            bad = bytearray(payload); bad[offset] = 2
            with self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(bytes(bad))
            if bits is not None:
                bad = bytearray(payload); bad[offset+1:offset+5] = struct.pack("<I", 0x7F800000)
                with self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(bytes(bad))

    def test_inventory_extra_scale48_rejects_bad_types_and_lossy_legacy_writes(self):
        for value in (True, False, "1", [], float("inf"), float("-inf"), float("nan"), 10**400):
            state = self.ownership_state(); state["schema_version"] = 48
            state["player"]["inventory"][0]["extra_scale"] = value
            with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        for version in range(1, 48):
            state = {"schema_version": version, "profile": "oblivion", "next_dynamic_serial": 1,
                     "content": [], "clock": {"year": 1, "month": 0, "day": 1, "hour": 0., "time_scale": 30.},
                     "player": {"reference": "dynamic:player:0000000000000001", "cell": "content:items.esm:000001",
                                "position": [0.] * 6, "actor_values": {},
                                "inventory": [{"base": "content:items.esm:000004", "count": 1}]},
                     "globals": {}, "references": [], "ai_rng_state": 1}
            if version >= 3:
                state["player"].update(name="", race="content:items.esm:000002", **{"class": "content:items.esm:000003"})
            restored = state_io.decode_payload(state_io.encode_payload(state))
            self.assertNotIn("extra_scale", restored["player"]["inventory"][0])
            for value in (0., 1., -.5):
                state["player"]["inventory"][0]["extra_scale"] = value
                with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
            state["player"]["inventory"][0].pop("extra_scale")

    def test_drop_relations47_independent_wire_order_presence_and_legacy(self):
        state = self.ownership_state()
        state["schema_version"] = 46
        ref = state["references"][0]
        ref["ownership_global"] = "content:oblivion.esm:deadbe"
        old = state_io.encode_payload(state)
        marker = ref["ownership_global"].encode()
        boundary = old.index(marker) + len(marker)
        key = lambda text: struct.pack("<I", len(text)) + text.encode()
        actor = "content:oblivion.esm:000902"
        ordered = ["dynamic:native-reference:0000000000000003", "content:oblivion.esm:000960"]
        state["schema_version"] = 47
        for dropper in (None, actor):
            for items in (None, [], ordered):
                with self.subTest(dropper=dropper, items=items):
                    ref.update(dropper=dropper, dropped_items=items)
                    extra = bytes([dropper is not None]) + (key(dropper) if dropper else b"")
                    extra += bytes([items is not None])
                    if items is not None:
                        extra += struct.pack("<I", len(items)) + b"".join(key(item) for item in items)
                    expected = bytearray(old)
                    struct.pack_into("<I", expected, len(state_io.MAGIC), 47)
                    expected[boundary:boundary] = extra
                    self.assertEqual(state_io.encode_payload(state), bytes(expected))
                    decoded = state_io.decode_payload(bytes(expected))["references"][0]
                    self.assertEqual(decoded["dropper"], dropper)
                    self.assertEqual(decoded["dropped_items"], items)
                    for offset in (boundary, boundary + 1 + (len(key(dropper)) if dropper else 0)):
                        bad = bytearray(expected); bad[offset] = 2
                        with self.assertRaises(state_io.RuntimeStateError):
                            state_io.decode_payload(bytes(bad))
                    if dropper is not None or items is not None:
                        legacy = copy.deepcopy(state); legacy["schema_version"] = 46
                        with self.assertRaises(state_io.RuntimeStateError):
                            state_io.encode_payload(legacy)
        self.assertNotIn("dropper", state_io.decode_payload(old)["references"][0])
        self.assertEqual(state_io.encode_payload(state_io.decode_payload(old)), old)

    def test_drop_relations47_rejects_invalid_identity_type_duplicate_and_wire(self):
        state = self.ownership_state(); state["schema_version"] = 47
        ref = state["references"][0]
        for identity in ("null", "content:Oblivion.esm:000001", "content:oblivion.esm:1000000",
                         "dynamic:native-reference:0000000000000000", "dynamic:bad:namespace:1", 3, True):
            for field, value in (("dropper", identity), ("dropped_items", [identity])):
                with self.subTest(field=field, identity=identity):
                    ref.update(dropper=None, dropped_items=None); ref[field] = value
                    with self.assertRaises(state_io.RuntimeStateError):
                        state_io.encode_payload(state)
        valid = "dynamic:native-reference:0000000000000003"
        for value in ([valid, valid], valid, {}, True):
            ref.update(dropper=None, dropped_items=value)
            with self.assertRaises(state_io.RuntimeStateError):
                state_io.encode_payload(state)
        ref.update(dropper=valid, dropped_items=None)
        payload = state_io.encode_payload(state)
        bad = payload.replace(valid.encode(), valid.encode().replace(b"dynamic", b"Dynamic"))
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.decode_payload(bad)

    def test_drop_relations47_legacy_rewrite_preserves_opaque_records(self):
        state = self.ownership_state(); state["schema_version"] = 46
        payload = state_io.encode_payload(state)
        body = struct.pack("<4sII", b"VERS", 4, 46) + struct.pack("<4sI", b"DATA", len(payload)) + payload
        record = struct.pack("<4sIII", b"T4ST", len(body), 0, 0) + body
        tail = struct.pack("<4sIII", b"TEST", 12, 0, 0) + struct.pack("<4sI", b"DATA", 4) + b"keep"
        with tempfile.TemporaryDirectory() as directory:
            source = Path(directory)/"source.omwsave"; target = Path(directory)/"target.omwsave"
            source.write_bytes(record + tail)
            state_io.write_save(source, target, state)
            decoded = state_io.load_save(target)
            self.assertEqual(decoded["schema_version"], state_io.CURRENT_VERSION)
            self.assertIsNone(decoded["references"][0]["dropper"])
            self.assertIsNone(decoded["references"][0]["dropped_items"])
            self.assertEqual(decoded["next_dynamic_serial"], state["next_dynamic_serial"])
            self.assertTrue(target.read_bytes().endswith(tail))

    def test_native_ownership41_exact_wire_inventory_and_legacy_defaults(self):
        state = self.ownership_state()
        state["schema_version"] = 41
        state["ai_rng_state"] = 1
        marker = "native-ownership-wire-boundary"
        ref = state["references"][0]
        ref["actor_draw_state"] = None
        ref["item_condition"] = None
        ref["item_charge"] = None
        ref["custom_state"] = {"boundary": marker}
        ranks = (None, -2147483648, -2, -1, 0, 1, 9, 2147483647)
        for rank in ranks:
            for global_ in ("null", "content:oblivion.esm:000034"):
                with self.subTest(rank=rank, global_=global_):
                    ref["ownership_rank"] = rank
                    ref["ownership_global"] = global_
                    item = state["player"]["inventory"][0]
                    item["ownership_rank"] = rank
                    item["ownership_global"] = global_
                    payload = state_io.encode_payload(state)
                    boundary = payload.index(marker.encode()) + len(marker) + 3
                    expected = bytes([int(rank is not None)])
                    if rank is not None:
                        expected += struct.pack("<i", rank)
                    expected += struct.pack("<I", len(global_)) + global_.encode()
                    self.assertEqual(payload[boundary:boundary + len(expected)], expected)
                    restored = state_io.decode_payload(payload)
                    for value in (restored["references"][0], restored["player"]["inventory"][0]):
                        self.assertEqual(value["ownership_rank"], rank)
                        self.assertEqual(value["ownership_global"], global_)
                    corrupt = bytearray(payload)
                    corrupt[boundary] = 2
                    with self.assertRaises(state_io.RuntimeStateError):
                        state_io.decode_payload(bytes(corrupt))
        for version in range(1, 41):
            old = self.ownership_state()
            old["schema_version"] = version
            old["script_instances"] = []; old["quests"] = []; old["script_event_sequence"] = 0
            if version < 3:
                for name in ("name", "race", "class", "birthsign", "female", "character_generation_flags"):
                    old["player"].pop(name, None)
            if version < 4:
                for item in old["player"]["inventory"]:
                    for name in ("condition", "charge", "equipped_slots", "hotkey", "owner", "remaining_usage_time"):
                        item.pop(name, None)
                for reference in old["references"]:
                    for item in reference["inventory"]:
                        for name in ("condition", "charge", "equipped_slots", "hotkey", "owner", "remaining_usage_time"):
                            item.pop(name, None)
            restored = state_io.decode_payload(state_io.encode_payload(old))
            self.assertNotIn("ownership_rank", restored["player"]["inventory"][0])
            self.assertNotIn("ownership_global", restored["references"][0])

    def test_native_ownership41_rejects_loss_bad_types_and_dynamic_global(self):
        for target in ("item", "reference"):
            for field, value in (("ownership_rank", -1), ("ownership_global", "content:oblivion.esm:000034")):
                state = self.ownership_state(); state["schema_version"] = 40
                entry = state["player"]["inventory"][0] if target == "item" else state["references"][0]
                entry[field] = value
                with self.assertRaises(state_io.RuntimeStateError):
                    state_io.encode_payload(state)
            for rank in (True, False, 1.5, "1", -2147483649, 2147483648):
                state = self.ownership_state(); state["schema_version"] = 41
                entry = state["player"]["inventory"][0] if target == "item" else state["references"][0]
                entry["ownership_rank"] = rank
                with self.assertRaises(state_io.RuntimeStateError):
                    state_io.encode_payload(state)
            for global_ in ("dynamic:global:0000000000000001", "", None, True,
                            "content:oblivion.esm:000000", "content:oblivion.esm:1000000"):
                state = self.ownership_state(); state["schema_version"] = 41
                entry = state["player"]["inventory"][0] if target == "item" else state["references"][0]
                entry["ownership_global"] = global_
                with self.assertRaises(state_io.RuntimeStateError):
                    state_io.encode_payload(state)

    def test_loose_item40_exact_nullable_wire_invalid_flags_values_and_legacy_absence(self):
        old = make_state()
        old["schema_version"] = 39
        old["ai_rng_state"] = 1
        old["player"]["inventory"] = []
        old["script_instances"] = []; old["quests"] = []; old["script_event_sequence"] = 0
        old["references"] = [{
            "key": "dynamic:dropped-item:0000000000000001", "base": "content:oblivion.esm:000200",
            "cell": old["player"]["cell"], "enabled": True, "deleted": False,
            "position": [0.] * 6, "owner": None, "lock_level": 0, "inventory": [],
            "custom_state": {}, "actor_draw_state": None}]
        reference = old["references"][0]
        marker = "loose-item-extras-wire-boundary"
        reference["custom_state"] = {"boundary": marker}
        payload = state_io.encode_payload(old)
        boundary = payload.index(marker.encode()) + len(marker) + 1
        values = (None, 0., -0., .1, 49.8,
                  struct.unpack("<f", struct.pack("<I", 1))[0],
                  struct.unpack("<f", struct.pack("<I", 0x00800000))[0],
                  7.25, struct.unpack("<f", struct.pack("<I", 0x7f7fffff))[0])
        for condition in values:
            for charge in values:
                state = copy.deepcopy(old)
                state["schema_version"] = 40
                state["references"][0].update(item_condition=condition, item_charge=charge)
                extras = b"".join(b"\0" if value is None else b"\1" + struct.pack("<f", value)
                                  for value in (condition, charge))
                expected = bytearray(payload)
                struct.pack_into("<I", expected, len(state_io.MAGIC), 40)
                expected[boundary:boundary] = extras
                binary = state_io.encode_payload(state)
                self.assertEqual(binary, bytes(expected))
                decoded = state_io.decode_payload(binary)
                self.assertEqual(state_io.encode_payload(decoded), binary)
                for offset in (boundary, boundary + (5 if condition is not None else 1)):
                    invalid = bytearray(binary); invalid[offset] = 2
                    with self.assertRaises(state_io.RuntimeStateError):
                        state_io.decode_payload(bytes(invalid))
                for offset in (boundary, boundary + len(extras) - 1):
                    with self.assertRaises(state_io.RuntimeStateError):
                        state_io.decode_payload(binary[:offset])
                for name, value in (("item_condition", condition), ("item_charge", charge)):
                    actual = decoded["references"][0][name]
                    if value is None:
                        self.assertIsNone(actual)
                    else:
                        self.assertEqual(struct.pack("<f", actual), struct.pack("<f", value))
        for version in range(1, 40):
            state = copy.deepcopy(old); state["schema_version"] = version
            if version < 3:
                for name in ("name", "race", "class", "birthsign", "female", "character_generation_flags"):
                    state["player"].pop(name, None)
            for reference in state["references"]:
                reference.pop("item_condition", None); reference.pop("item_charge", None)
            decoded = state_io.decode_payload(state_io.encode_payload(state))
            for reference in decoded["references"]:
                self.assertNotIn("item_condition", reference)
                self.assertNotIn("item_charge", reference)
            for name in ("item_condition", "item_charge"):
                invalid = copy.deepcopy(state)
                invalid["references"][0][name] = 0.
                with self.assertRaises(state_io.RuntimeStateError):
                    state_io.encode_payload(invalid)
        for name in ("item_condition", "item_charge"):
            for bad in (-1., float("inf"), float("-inf"), float("nan"), True, "0", 1e100):
                state = copy.deepcopy(old)
                state["schema_version"] = 40
                state["references"][0][name] = bad
                with self.assertRaises(state_io.RuntimeStateError):
                    state_io.encode_payload(state)
        state = self.melee_state(); state["schema_version"] = 40
        state["references"][0]["item_condition"] = 0.
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)
        upgraded = copy.deepcopy(old)
        state_io._upgrade_reference_item_extras(upgraded)
        self.assertIsNone(upgraded["references"][0]["item_condition"])
        self.assertIsNone(upgraded["references"][0]["item_charge"])


    def bow_state(self):
        state = self.melee_state()
        state["native_melee_states"] = []
        state_io._upgrade_actor_draw(state)
        state["schema_version"] = 38
        actor = state["native_actor_values"][0]["actor"]
        state["native_animation_clocks"] = [{"actor": actor, "clock": .5}]
        state["native_bow_states"] = [{"actor": actor, "id": 2,
            "bow_base": "content:oblivion.esm:025231", "ammo_base": "content:oblivion.esm:017829",
            "animation_group": "bowattack", "playback_rate": 1.5, "phase": 1, "sequence_offset": -0.,
            "key_times": [0., .25, 1., 1.5, 2.], "action": 4, "release_committed": False}]
        return state

    def test_bow39_hold_latch_independent_wire_corruption_and_legacy_upgrade(self):
        old = self.bow_state()
        player = old["player"]["reference"]
        old["native_bow_states"][0]["actor"] = player
        old["native_animation_clocks"][0]["actor"] = player
        for owner in old["physical_action_owners"]:
            if owner["id"] == 2: owner["actor"] = player
        payload = state_io.encode_payload(old)
        for latch in (False, True):
            state = copy.deepcopy(old); state["schema_version"] = 39
            state["native_bow_states"][0]["player_hold_latched"] = latch
            expected = bytearray(payload)
            struct.pack_into("<I", expected, len(state_io.MAGIC), 39)
            expected += bytes([latch])
            self.assertEqual(state_io.encode_payload(state), expected)
            self.assertEqual(state_io.decode_payload(expected)["native_bow_states"], state["native_bow_states"])
            bad = expected[:-1] + bytes([2])
            with self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(bad)
            with self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(expected[:-1])
            state["schema_version"] = 38
            with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        upgraded = copy.deepcopy(old)
        state_io._upgrade_bow_states(upgraded); upgraded["schema_version"] = 39
        self.assertFalse(upgraded["native_bow_states"][0]["player_hold_latched"])
        self.assertFalse(state_io.decode_payload(state_io.encode_payload(upgraded))["native_bow_states"][0]["player_hold_latched"])
        upgraded["native_bow_states"][0]["player_hold_latched"] = 1
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(upgraded)

    def test_bow38_independent_wire_legacy_and_committed_continuation(self):
        state = self.bow_state()
        old = copy.deepcopy(state); old["schema_version"] = 37; del old["native_bow_states"]
        legacy = state_io.encode_payload(old); expected = bytearray(legacy)
        struct.pack_into("<I", expected, len(state_io.MAGIC), 38)
        expected += struct.pack("<I", 1)
        bow = state["native_bow_states"][0]
        def text(value):
            data = value.encode(); return struct.pack("<I", len(data)) + data
        expected += text(bow["actor"]) + struct.pack("<Q", 2)
        for field in ("bow_base", "ammo_base", "animation_group"): expected += text(bow[field])
        expected += bytes.fromhex("0000c03f0100000080000000000000803e0000803f0000c03f00000040040000")
        payload = state_io.encode_payload(state)
        self.assertEqual(payload, expected)
        decoded = state_io.decode_payload(payload)
        self.assertEqual(decoded["native_bow_states"], state["native_bow_states"])
        self.assertEqual(struct.pack("<f", decoded["native_bow_states"][0]["sequence_offset"]), bytes.fromhex("00000080"))
        self.assertNotIn("native_bow_states", state_io.decode_payload(legacy))
        bow.update(action=3, phase=3, release_committed=True)
        state["physical_actions"]["pending"].remove(2)
        state["physical_action_owners"] = [x for x in state["physical_action_owners"] if x["id"] != 2]
        self.assertEqual(state_io.decode_payload(state_io.encode_payload(state))["native_bow_states"], [bow])


    def test_bow38_legacy_rewrite_has_no_invented_draw_or_identity(self):
        state = self.bow_state(); state["schema_version"] = 37; del state["native_bow_states"]
        payload = state_io.encode_payload(state)
        body = struct.pack("<4sII", b"VERS", 4, 37) + struct.pack("<4sI", b"DATA", len(payload)) + payload
        record = struct.pack("<4sIII", b"T4ST", len(body), 0, 0) + body
        tail = struct.pack("<4sIII", b"TEST", 12, 0, 0) + struct.pack("<4sI", b"DATA", 4) + b"keep"
        with tempfile.TemporaryDirectory() as directory:
            source = Path(directory)/"source.omwsave"; target = Path(directory)/"target.omwsave"
            source.write_bytes(record + tail)
            state_io.write_save(source, target, state)
            decoded = state_io.load_save(target)
            self.assertEqual(decoded["schema_version"], state_io.CURRENT_VERSION)
            self.assertEqual(decoded["native_bow_states"], [])
            self.assertEqual(decoded["physical_actions"], state_io.decode_payload(payload)["physical_actions"])
            self.assertEqual(decoded["physical_action_owners"], sorted(state["physical_action_owners"], key=lambda x:x["id"]))
            self.assertTrue(target.read_bytes().endswith(tail))
            invalid = self.bow_state(); invalid["schema_version"] = 37
            before = target.read_bytes()
            with self.assertRaises(state_io.RuntimeStateError): state_io.write_save(source, target, invalid)
            self.assertEqual(target.read_bytes(), before)

    def test_bow38_rejects_corruption_replay_and_incoherent_states(self):
        state = self.bow_state()
        def bow(s): return s["native_bow_states"][0]
        changes = [
            lambda s: s.update(schema_version=37),
            lambda s: s["native_bow_states"].append(copy.deepcopy(bow(s))),
            lambda s: s.update(native_animation_clocks=[]),
            lambda s: s.update(native_actor_life=[]),
            lambda s: s.update(physical_action_owners=[]),
            lambda s: bow(s).update(actor="null"),
            lambda s: bow(s).update(bow_base="Content:oblivion.esm:025231"),
            lambda s: bow(s).update(ammo_base="null"),
            lambda s: bow(s).update(animation_group=""),
            lambda s: bow(s).update(id=True),
            lambda s: bow(s).update(phase=2),
            lambda s: bow(s).update(action=6),
            lambda s: bow(s).update(release_committed=True),
            lambda s: bow(s).update(playback_rate=float("inf")),
            lambda s: bow(s).update(sequence_offset=float("nan")),
            lambda s: bow(s).update(key_times=[0, .25, .125, 1.5, 2])]
        for index, mutate in enumerate(changes):
            bad = copy.deepcopy(state); mutate(bad)
            with self.subTest(index=index), self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(bad)
        payload = state_io.encode_payload(state)
        for cut in range(1, 41):
            with self.subTest(cut=cut), self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(payload[:-cut])
        with self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(payload[:-1] + b"\x02")
        with self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(payload + b"\x00")

    def test_player_bow_timer_v37_golden_and_legacy_absence(self):
        old = make_state(); old["schema_version"] = 36; old["ai_rng_state"] = 1
        legacy = state_io.encode_payload(old)
        prefix = bytearray(legacy); struct.pack_into("<I", prefix, len(b"OMW4STATE"), 37)
        state = copy.deepcopy(old); state["schema_version"] = 37
        state["native_player_bow_timer"] = -0.
        expected = bytes(prefix) + bytes.fromhex("0100000080")
        self.assertEqual(state_io.encode_payload(state), expected)
        decoded = state_io.decode_payload(expected)
        self.assertEqual(struct.pack("<f", decoded["native_player_bow_timer"]), bytes.fromhex("00000080"))
        self.assertEqual(state_io.encode_payload(decoded), expected)
        self.assertNotIn("native_player_bow_timer", state_io.decode_payload(legacy))
        del state["native_player_bow_timer"]
        self.assertEqual(state_io.encode_payload(state), bytes(prefix) + bytes([0]))
        for timer in (-.25, .625, 3.4028234663852886e38):
            state["native_player_bow_timer"] = timer
            self.assertEqual(state_io.decode_payload(state_io.encode_payload(state))["native_player_bow_timer"], timer)

    def test_player_bow_timer_rejects_corruption_and_lossy_downgrade(self):
        state = make_state(); state["schema_version"] = 37; state["ai_rng_state"] = 1; state["native_player_bow_timer"] = .625
        payload = state_io.encode_payload(state)
        for timer in (math.inf, math.nan, None, True, []):
            bad = copy.deepcopy(state); bad["native_player_bow_timer"] = timer
            with self.subTest(timer=timer), self.assertRaises(state_io.RuntimeStateError):
                state_io.encode_payload(bad)
        for corrupt in (payload[:-1], payload + bytes([0]), payload[:-5] + bytes([2]) + payload[-4:],
                        payload[:-4] + struct.pack("<f", math.nan)):
            with self.subTest(corrupt=corrupt[-5:]), self.assertRaises(state_io.RuntimeStateError):
                state_io.decode_payload(corrupt)
        state["schema_version"] = 36
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        del state["native_player_bow_timer"]
        state_io.encode_payload(state)

    def test_leveled_contact_spells79_keep_known_none_and_reject_rerolling_legacy_history(self):
        state = self.ownership_state(); state["schema_version"] = 78; state["ai_rng_state"] = 1
        actor = {"actor": state["references"][0]["key"], "base": state["references"][0]["base"],
                 "owner": 1, "process": 0, "values": [[0., None, None, None] for _ in range(72)],
                 "player_form_values": None, "nonplayer_form_health": 1234567, "passive_abilities": None}
        actor["values"][8][0] = 1234567.
        state["native_actor_values"] = [actor]
        legacy = state_io.encode_payload(state)
        self.assertNotIn("leveled_contact_spells", state_io.decode_payload(legacy)["native_actor_values"][0])
        expected = bytearray(legacy)
        struct.pack_into("<I", expected, len(state_io.MAGIC), 79)
        marker = struct.pack("<BiB", 1, 1234567, 0)
        offset = legacy.index(marker) + len(marker)
        expected[offset:offset] = b"\0"
        state["schema_version"] = 79
        self.assertEqual(state_io.encode_payload(state), bytes(expected))
        self.assertNotIn("leveled_contact_spells", state_io.decode_payload(bytes(expected))["native_actor_values"][0])
        actor["leveled_contact_spells"] = []
        expected[offset:offset + 1] = b"\1" + struct.pack("<I", 0)
        self.assertEqual(state_io.encode_payload(state), bytes(expected))
        self.assertEqual(state_io.decode_payload(bytes(expected))["native_actor_values"][0]["leveled_contact_spells"], [])
        spell = "content:oblivion.esm:098416"
        actor["leveled_contact_spells"] = [spell]
        expected[offset + 1:offset + 5] = struct.pack("<I", 1)
        expected[offset + 5:offset + 5] = struct.pack("<I", len(spell)) + spell.encode("ascii")
        payload = state_io.encode_payload(state)
        self.assertEqual(payload, bytes(expected))
        self.assertEqual(state_io.encode_payload(state_io.decode_payload(payload)), payload)
        state["schema_version"] = 78
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        state["schema_version"] = 79
        for bad in ([spell, spell], ["null"]):
            actor["leveled_contact_spells"] = bad
            with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        expected[offset] = 2
        with self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(bytes(expected))

    def test_passive_vampirism_fatigue_drain_and_invisibility_round_trip(self):
        state = make_state()
        state["schema_version"] = 78
        state["ai_rng_state"] = 1
        abilities = [
            {"spell": "content:oblivion.esm:03db3a", "spell_type": 4,
             "effects": [[0, int.from_bytes(b"VAMP", "little"), 69, 25., 25.]]},
            {"spell": "content:oblivion.esm:03db3d", "spell_type": 1,
             "effects": [[0, int.from_bytes(b"DRFA", "little"), 10, -5., 5.]]},
            {"spell": "content:abilities.esp:000123", "spell_type": 4,
             "effects": [[0, int.from_bytes(b"INVI", "little"), 47, 1., 1.]]},
        ]
        state["native_actor_values"] = [{
            "actor": state["player"]["reference"], "base": "content:oblivion.esm:000007",
            "owner": 0, "process": 0, "values": [[0., None, None, None] for _ in range(72)],
            "player_form_values": None, "nonplayer_form_health": None, "passive_abilities": abilities,
        }]
        payload = state_io.encode_payload(state)
        restored = state_io.decode_payload(payload)
        self.assertEqual(restored["native_actor_values"][0]["passive_abilities"], abilities)
        self.assertEqual(state_io.encode_payload(restored), payload)
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.decode_payload(payload.replace(b"VAMP", b"SEFF"))

    def test_disease78_preserves_writer_identity_and_rejects_lossy_downgrade(self):
        state = make_state()
        state["schema_version"] = 77
        state["ai_rng_state"] = 1
        spell = "content:oblivion.esm:098416"
        ability = {"spell": spell, "effects": [[0, int.from_bytes(b"DRAT", "little"), 1, -3., 5.]]}
        actor = {"actor": state["player"]["reference"], "base": "content:oblivion.esm:000007",
                 "owner": 0, "process": 0, "values": [[0., None, None, None] for _ in range(72)],
                 "player_form_values": None, "nonplayer_form_health": None, "passive_abilities": [ability]}
        state["native_actor_values"] = [actor]
        legacy = state_io.encode_payload(state)
        self.assertEqual(state_io.encode_payload(state_io.decode_payload(legacy)), legacy)
        self.assertNotIn("spell_type", state_io.decode_payload(legacy)["native_actor_values"][0]["passive_abilities"][0])
        expected = bytearray(legacy)
        struct.pack_into("<I", expected, len(state_io.MAGIC), 78)
        offset = legacy.index(spell.encode("ascii")) + len(spell)
        expected[offset:offset] = struct.pack("<I", 4)
        state["schema_version"] = 78
        self.assertEqual(state_io.encode_payload(state), bytes(expected))
        ability["spell_type"] = 1
        struct.pack_into("<I", expected, offset, 1)
        payload = state_io.encode_payload(state)
        self.assertEqual(payload, bytes(expected))
        restored = state_io.decode_payload(payload)
        self.assertEqual(restored["native_actor_values"][0]["passive_abilities"], [ability])
        self.assertEqual(state_io.encode_payload(restored), payload)
        state["schema_version"] = 77
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        state["schema_version"] = 78
        for kind in (0, 2, 3, 5, 0xffffffff, True, 1.0):
            ability["spell_type"] = kind
            with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        for kind in (0, 2, 3, 5, 0xffffffff):
            struct.pack_into("<I", expected, offset, kind)
            with self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(bytes(expected))

    def test_passive_initial_magnitude_v19_wire_and_v18_unknown(self):
        state = make_state()
        state["schema_version"] = 18
        state["ai_rng_state"] = 1
        effect = [7, int.from_bytes(b"FOAT", "little"), 5, -10.]
        actor = {"actor": state["player"]["reference"], "base": "content:oblivion.esm:000007",
                 "owner": 0, "process": 0, "values": [[0., None, None, None] for _ in range(72)],
                 "player_form_values": None, "nonplayer_form_health": None,
                 "passive_abilities": [{"spell": "content:abilities.esp:000123", "effects": [effect]}]}
        state["native_actor_values"] = [actor]
        legacy = state_io.encode_payload(state)
        state["schema_version"] = 19
        state["ai_rng_state"] = 1
        effect.append(25.)
        expected = bytearray(legacy)
        struct.pack_into("<I", expected, len(state_io.MAGIC), 19)
        expected[len(legacy) - 40:len(legacy) - 40] = b"\x01" + struct.pack("<f", 25.)
        payload = state_io.encode_payload(state)
        self.assertEqual(payload, bytes(expected))
        decoded = state_io.decode_payload(payload)
        self.assertEqual(decoded["native_actor_values"], [actor])
        self.assertEqual(state_io.encode_payload(decoded), payload)
        old = state_io.decode_payload(legacy)
        self.assertEqual(len(old["native_actor_values"][0]["passive_abilities"][0]["effects"][0]), 4)
        effect[4] = None
        unknown = state_io.encode_payload(state)
        expected = bytearray(legacy)
        struct.pack_into("<I", expected, len(state_io.MAGIC), 19)
        expected[len(legacy) - 40:len(legacy) - 40] = b"\x00"
        self.assertEqual(unknown, bytes(expected))
        self.assertIsNone(state_io.decode_payload(unknown)["native_actor_values"][0]["passive_abilities"][0]["effects"][0][4])

    def test_passive_initial_magnitude_rejects_downgrade_nonfinite_and_presence(self):
        state = make_state()
        state["schema_version"] = 19
        state["ai_rng_state"] = 1
        effect = [7, int.from_bytes(b"FOAT", "little"), 5, -10., -0.]
        actor = {"actor": state["player"]["reference"], "base": "content:oblivion.esm:000007",
                 "owner": 0, "process": 0, "values": [[0., None, None, None] for _ in range(72)],
                 "player_form_values": None, "nonplayer_form_health": None,
                 "passive_abilities": [{"spell": "content:abilities.esp:000123", "effects": [effect]}]}
        state["native_actor_values"] = [actor]
        payload = state_io.encode_payload(state)
        restored_effect = state_io.decode_payload(payload)["native_actor_values"][0]["passive_abilities"][0]["effects"][0]
        self.assertEqual(struct.pack("<f", restored_effect[4]), b"\0\0\0\x80")
        state["schema_version"] = 18
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)
        state["schema_version"] = 19
        state["ai_rng_state"] = 1
        for value in (math.inf, math.nan, True):
            effect[4] = value
            with self.assertRaises(state_io.RuntimeStateError):
                state_io.encode_payload(state)
        corrupt = bytearray(payload)
        corrupt[len(payload) - 45] = 2
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.decode_payload(bytes(corrupt))
        for size in range(5):
            with self.assertRaises(state_io.RuntimeStateError):
                state_io.decode_payload(payload[:len(payload) - 45 + size])

    def test_global_formkeys_reject_invalid_text_on_encode_and_decode(self):
        valid_key = "content:oblivion.esm:000001"
        source = make_state()
        source["globals"] = {valid_key: 1}
        payload = state_io.encode_payload(source)
        needle = struct.pack("<I", len(valid_key)) + valid_key.encode()
        self.assertEqual(payload.count(needle), 1)
        for key in ["chargenstate", "", "null", "unknown:global:1", "content::1",
                    "content:folder/:1", "content:oblivion.esm:0", "content:oblivion.esm:1000000",
                    "dynamic:global:0", "dynamic:global:10000000000000000",
                    "dynamic::1", "dynamic:global:+1", "dynamic:global:0x1",
                    "dynamic:global: 1", "dynamic:global:1:2", "dynamic:global:gg"]:
            with self.subTest(key=key):
                state = make_state()
                state["globals"] = {key: 1}
                with self.assertRaises(state_io.RuntimeStateError):
                    state_io.encode_payload(state)
                replacement = struct.pack("<I", len(key)) + key.encode()
                with self.assertRaises(state_io.RuntimeStateError):
                    state_io.decode_payload(payload.replace(needle, replacement))
        source["globals"] = {42: 1}
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(source)

    def test_global_formkeys_detect_native_normalization_collisions(self):
        for alias in ["content:Oblivion.esm:1", "content:folder/oblivion.esm:000001",
                      "content:oblivion.esm:00000001"]:
            with self.subTest(alias=alias):
                state = make_state()
                state["globals"] = {"content:oblivion.esm:000001": 1, alias: 2}
                with self.assertRaisesRegex(state_io.RuntimeStateError, "Duplicate"):
                    state_io.encode_payload(state)
        state = make_state()
        state["globals"] = {"content:oblivion.esm:000001": 1, "content:oblivion.esm:000002": 2}
        payload = state_io.encode_payload(state)
        # Distinct wire strings can represent one native key after hex parsing.
        with self.assertRaisesRegex(state_io.RuntimeStateError, "Duplicate"):
            state_io.decode_payload(payload.replace(b"content:oblivion.esm:000002", b"content:Oblivion.esm:000001"))

    def test_global_formkeys_preserve_compatible_legacy_spellings(self):
        state = make_state()
        state["globals"] = {"content:folder/Oblivion.esm:Ab": 1,
                            "dynamic:Global:FFFFFFFFFFFFFFFF": 2,
                            "dynamic:global:1": 3}
        payload = state_io.encode_payload(state)
        decoded = state_io.decode_payload(payload)
        self.assertEqual(decoded["globals"], state["globals"])
        self.assertEqual(state_io.encode_payload(decoded), payload)

    def test_m7_payload_round_trip_preserves_typed_locals_and_quests(self) -> None:
        expected = make_state()
        expected["content"][0]["plugin"] = "oblivion.esm"
        payload = state_io.encode_payload(make_state())
        self.assertEqual(state_io.decode_payload(payload), expected)
        self.assertEqual(state_io.encode_payload(state_io.decode_payload(payload)), payload)

    def test_m14_payload_round_trip_preserves_ai_intent_relations_and_timers(self) -> None:
        expected = make_m14_state()
        payload = state_io.encode_payload(expected)
        self.assertEqual(state_io.decode_payload(payload), expected)
        self.assertEqual(state_io.encode_payload(state_io.decode_payload(payload)), payload)

    def test_scripted_reference_persistence_and_validation(self) -> None:
        state = make_m14_state()
        state["references"] = [{
            "key": "content:oblivion.esm:000001", "base": "content:oblivion.esm:000002",
            "cell": state["player"]["cell"], "position": [0.0] * 6, "enabled": True,
            "deleted": False, "owner": None, "lock_level": 0, "inventory": [],
            "custom_state": {key: state["player"]["reference"] for key in (
                "obscript.look_target", "obscript.last_activator")},
        }]
        decoded = state_io.decode_payload(state_io.encode_payload(state))
        self.assertEqual(decoded["references"], state["references"])
        self.assertEqual(decoded["actor_ai"], state["actor_ai"])
        for key in ("obscript.look_target", "obscript.last_activator"):
            for value in (True, "null", "garbage", "content:oblivion.esm:000000",
                          "content:Oblivion.esm:000001", "dynamic:player:0000000000000000"):
                with self.subTest(key=key, value=value), self.assertRaises(state_io.RuntimeStateError):
                    state["references"][0]["custom_state"][key] = value
                    state_io.encode_payload(state)
            state["references"][0]["custom_state"][key] = state["player"]["reference"]

    def test_version_six_preserves_pending_package_completion_fifo(self) -> None:
        state = make_m14_state()
        state["schema_version"] = 6
        actor = state["actor_ai"][0]
        event = {"actor": actor["actor"], "package": actor["package"]}
        state["pending_package_done"] = [event, {**event, "package": "content:oblivion.esm:000001"}, event]
        decoded = state_io.decode_payload(state_io.encode_payload(state))
        self.assertEqual(decoded, state)
        decoded["pending_package_done"].pop(0)
        self.assertEqual(state_io.decode_payload(state_io.encode_payload(decoded)), decoded)
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.decode_payload(state_io.encode_payload(state)[:-1])
        state["schema_version"] = 5
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)
        state["schema_version"] = 6
        state["pending_package_done"] = [{"actor": "null", "package": event["package"]}]
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)

    def test_m14_idle_actor_uses_unknown_package_type(self) -> None:
        expected = make_state()
        expected["schema_version"] = 5
        expected["ai_rng_state"] = 1
        expected["actor_ai"] = [{
            "actor": "content:oblivion.esm:000600",
            "base": "content:oblivion.esm:000601",
            "cell": expected["player"]["cell"],
            "source": 0,
            "package_type": 255,
            "procedure": 0,
        }]
        payload = state_io.encode_payload(expected)
        restored = state_io.decode_payload(payload)["actor_ai"][0]
        self.assertEqual(restored["package"], "null")
        self.assertEqual(restored["package_type"], 255)
        self.assertEqual(restored["procedure"], 0)

    def test_m14_previous_rider_can_remember_the_players_mount(self) -> None:
        state = make_state()
        state["schema_version"] = 5
        state["ai_rng_state"] = 1
        horse = "content:oblivion.esm:03f6fd"
        previous = dict(horse=horse, rider="content:oblivion.esm:0293f8",
                        owner="null", last_ridden=horse, mounted=False)
        player = dict(previous, rider="dynamic:player:0000000000000001", mounted=True)
        state["mounts"] = [previous, player]
        for mounted in (True, False):
            player["mounted"] = mounted
            saved = state_io.decode_payload(state_io.encode_payload(state))
            self.assertEqual(saved["mounts"], state["mounts"])
        previous["mounted"] = player["mounted"] = True
        with self.assertRaisesRegex(state_io.RuntimeStateError, "duplicate"):
            state_io.encode_payload(state)
        previous.update(mounted=False, rider=player["rider"])
        with self.assertRaisesRegex(state_io.RuntimeStateError, "duplicate"):
            state_io.encode_payload(state)

    def test_m14_rejects_non_reciprocal_mounted_actor_state(self) -> None:
        state = make_state()
        state["schema_version"] = 5
        state["ai_rng_state"] = 1
        horse = {
            "actor": "content:oblivion.esm:000610",
            "base": "content:oblivion.esm:000611",
            "cell": state["player"]["cell"],
            "rider": "content:oblivion.esm:000620",
            "source": 0,
            "package_type": 255,
            "procedure": 0,
        }
        rider = {
            "actor": "content:oblivion.esm:000620",
            "base": "content:oblivion.esm:000621",
            "cell": state["player"]["cell"],
            "mount": "null",
            "source": 0,
            "package_type": 255,
            "procedure": 0,
        }
        state["actor_ai"] = [horse, rider]
        state["mounts"] = [{
            "horse": horse["actor"],
            "rider": rider["actor"],
            "owner": horse["base"],
            "last_ridden": "null",
            "mounted": True,
        }]
        with self.assertRaisesRegex(state_io.RuntimeStateError, "reciprocal"):
            state_io.encode_payload(state)

    def test_version_one_payload_loads_with_empty_m7_state(self) -> None:
        old = make_state()
        old["script_event_sequence"] = 0
        old["script_instances"] = []
        old["quests"] = []
        old["schema_version"] = 1
        old["player"]["inventory"] = []
        for key in ("name", "race", "class", "birthsign", "female", "character_generation_flags"):
            del old["player"][key]
        loaded = state_io.decode_payload(state_io.encode_payload(old))
        self.assertEqual(loaded["schema_version"], 1)
        self.assertNotIn("script_event_sequence", loaded)
        self.assertNotIn("script_instances", loaded)
        self.assertNotIn("quests", loaded)

    def test_version_two_payload_loads_without_m12_character_state(self) -> None:
        old = make_state()
        old["schema_version"] = 2
        old["player"]["inventory"] = []
        for key in ("name", "race", "class", "birthsign", "female", "character_generation_flags"):
            del old["player"][key]
        loaded = state_io.decode_payload(state_io.encode_payload(old))
        self.assertEqual(loaded["schema_version"], 2)
        self.assertNotIn("race", loaded["player"])

    def test_version_three_payload_loads_without_m13_item_metadata(self) -> None:
        old = make_state()
        old["schema_version"] = 3
        old["player"]["inventory"] = [
            {"base": "content:oblivion.esm:018baa", "count": 2}
        ]
        loaded = state_io.decode_payload(state_io.encode_payload(old))
        self.assertEqual(loaded["schema_version"], 3)
        self.assertEqual(
            loaded["player"]["inventory"],
            [{"base": "content:oblivion.esm:018baa", "count": 2}],
        )

    def test_script_state_rejects_non_finite_and_canonicalizes_stages(self) -> None:
        invalid = make_state()
        invalid["script_instances"][0]["locals"][2]["value"] = float("nan")
        with self.assertRaisesRegex(state_io.RuntimeStateError, "not finite"):
            state_io.encode_payload(invalid)

        invalid = make_state()
        invalid["quests"][0]["completed_stages"] = [19, 19]
        # Encoding canonicalizes stages, and decoding independently rejects a
        # non-canonical wire representation; the canonical payload is unique.
        decoded = state_io.decode_payload(state_io.encode_payload(invalid))
        self.assertEqual(decoded["quests"][0]["completed_stages"], [19])

    def test_timed_script_effect_round_trip_and_rejects_invalid_owners(self):
        state = make_state()
        state["schema_version"] = 126
        state["ai_rng_state"] = 1
        script = state["script_instances"][0]
        script["context"] = state["player"]["reference"]
        script["timed_effect"] = {"source": "content:oblivion.esm:019867", "remaining_seconds": 3.125}
        self.assertEqual(state_io.decode_payload(state_io.encode_payload(state))["script_instances"], [script])

        for version, context, source, remaining in (
            (125, script["context"], script["timed_effect"]["source"], 3.125),
            (126, "content:oblivion.esm:01fc41", script["timed_effect"]["source"], 3.125),
            (126, script["context"], "null", 3.125),
            (126, script["context"], script["timed_effect"]["source"], float("inf")),
            (126, script["context"], script["timed_effect"]["source"], -1),
        ):
            with self.subTest(version=version, context=context, source=source, remaining=remaining):
                invalid = copy.deepcopy(state)
                invalid["schema_version"] = version
                invalid["script_instances"][0]["context"] = context
                invalid["script_instances"][0]["timed_effect"] = {"source": source, "remaining_seconds": remaining}
                with self.assertRaisesRegex(state_io.RuntimeStateError, "Invalid timed TES4 script effect"):
                    state_io.encode_payload(invalid)

        target = "content:oblivion.esm:013b45"
        state["references"].append({
            "key": target, "base": "content:oblivion.esm:01362c", "cell": state["player"]["cell"],
            "enabled": True, "deleted": False, "position": [0.0] * 6, "lock_level": 0, "owner": None,
            "inventory": [], "custom_state": {},
        })
        script["context"] = target
        script["timed_effect"]["source"] = "content:oblivion.esm:07ff2b"
        self.assertEqual(state_io.decode_payload(state_io.encode_payload(state))["script_instances"], [script])

        state["schema_version"] = 132
        script["timed_effect"]["caster"] = state["player"]["reference"]
        self.assertEqual(state_io.decode_payload(state_io.encode_payload(state))["script_instances"], [script])
        script["timed_effect"]["caster"] = "content:other.esp:000123"
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)

    def test_inventory_rejects_conflicts_duplicate_hotkeys_and_bad_metadata(self) -> None:
        for field, value, message in (
            ("charge", float("nan"), "metadata"),
            ("remaining_usage_time", -2.0, "metadata"),
            ("condition", -2, "metadata"),
            ("equipped_slots", 1 << 19, "metadata"),
            ("hotkey", 8, "metadata"),
        ):
            invalid = make_state()
            invalid["player"]["inventory"][0][field] = value
            with self.assertRaisesRegex(state_io.RuntimeStateError, message):
                state_io.encode_payload(invalid)

        invalid = make_state()
        duplicate = dict(invalid["player"]["inventory"][0])
        duplicate["base"] = "content:oblivion.esm:018bab"
        invalid["player"]["inventory"].append(duplicate)
        with self.assertRaisesRegex(state_io.RuntimeStateError, "Conflicting"):
            state_io.encode_payload(invalid)

        invalid["player"]["inventory"][1]["equipped_slots"] = 0
        with self.assertRaisesRegex(state_io.RuntimeStateError, "Duplicate"):
            state_io.encode_payload(invalid)

    def test_native_values_match_cpp_sparse_wire_layout_and_reject_corruption(self) -> None:
        state = make_state()
        state["schema_version"] = 9
        state["ai_rng_state"] = 1
        empty = state_io.encode_payload(state)
        actor = {"actor": state["player"]["reference"], "base": "content:oblivion.esm:000007",
                 "owner": 0, "process": 1, "values": [[0.0, None, None, None] for _ in range(72)]}
        actor["values"][-1] = [1.25, 0.0, None, -0.0]
        state["native_actor_values"] = [actor]
        payload = state_io.encode_payload(state)
        self.assertEqual(payload[-13:], bytes([0, 0, 160, 63, 5, 0, 0, 0, 0, 0, 0, 0, 128]))
        restored = state_io.decode_payload(payload)
        value = restored["native_actor_values"][0]["values"][-1]
        self.assertEqual(value, actor["values"][-1])
        self.assertEqual(math.copysign(1, value[1]), 1)
        self.assertEqual(math.copysign(1, value[3]), -1)
        self.assertEqual(state_io.encode_payload(restored), payload)
        for removed in range(1, 361):
            with self.subTest(removed=removed), self.assertRaises(state_io.RuntimeStateError):
                state_io.decode_payload(payload[:-removed])
        corrupt = bytearray(payload)
        corrupt[-9] = 8
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.decode_payload(bytes(corrupt))
        offset = len(empty) - 4
        corrupt = bytearray(payload)
        corrupt[offset:offset + 4] = b"\xff" * 4
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.decode_payload(bytes(corrupt))
        duplicate = bytearray(payload)
        duplicate[offset] = 2
        duplicate.extend(payload[offset + 4:])
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.decode_payload(bytes(duplicate))

    def test_shared_npc_class_roundtrips_and_requires_version_131(self) -> None:
        state = make_state()
        state.update(schema_version=131, ai_rng_state=1)
        base = {"base": "content:oblivion.esm:011fa0", "kind": 0,
                "values": [], "essential": None, "factions": None,
                "class": "content:oblivion.esm:044c4a"}
        state["native_actor_bases"] = [base]
        payload = state_io.encode_payload(state)
        decoded = state_io.decode_payload(payload)
        self.assertEqual(decoded["native_actor_bases"], [base])
        self.assertEqual(state_io.encode_payload(decoded), payload)

        state["schema_version"] = 130
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)
        del base["class"]
        base["essential"] = False
        legacy = state_io.decode_payload(state_io.encode_payload(state))
        self.assertNotIn("class", legacy["native_actor_bases"][0])

        state["schema_version"] = 131
        base["class"] = "content:oblivion.esm:044c4a"
        base["kind"] = 1
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)

    def test_shared_base_overrides_have_typed_canonical_version_eleven_wire(self) -> None:
        state = make_state()
        state["schema_version"] = 11
        state["ai_rng_state"] = 1
        base = {"base": "content:oblivion.esm:000007", "kind": 0,
                "values": [[8, 0, 16777217], [9, 0, 65535], [40, 1, 2147483648.0]]}
        state["native_actor_bases"] = [base]
        payload = state_io.encode_payload(state)
        key = base["base"].encode()
        suffix = (struct.pack("<II", 1, len(key)) + key + struct.pack("<BI", 0, 3)
                  + struct.pack("<BBi", 8, 0, 16777217) + struct.pack("<BBi", 9, 0, 65535)
                  + struct.pack("<BBf", 40, 1, 2147483648.0))
        self.assertTrue(payload.endswith(suffix))
        self.assertEqual(state_io.decode_payload(payload)["native_actor_bases"], [base])
        base["values"].reverse()
        self.assertEqual(state_io.encode_payload(state), payload)
        for cut in range(len(payload) - len(suffix), len(payload)):
            with self.assertRaises(state_io.RuntimeStateError):
                state_io.decode_payload(payload[:cut])
        for index, value in ((len(payload) - 5, 2), (len(payload) - 6, 72)):
            corrupt = bytearray(payload)
            corrupt[index] = value
            with self.assertRaises(state_io.RuntimeStateError):
                state_io.decode_payload(bytes(corrupt))
        state["schema_version"] = 10
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)
        state["native_actor_bases"] = []
        legacy = state_io.decode_payload(state_io.encode_payload(state))
        self.assertNotIn("native_actor_bases", legacy)
        legacy["schema_version"] = 11
        self.assertEqual(state_io.decode_payload(state_io.encode_payload(legacy))["native_actor_bases"], [])

    def test_shared_base_overrides_reject_bad_identity_kind_shape_and_storage(self) -> None:
        state = make_state()
        state["schema_version"] = 11
        state["ai_rng_state"] = 1
        valid = {"base": "content:oblivion.esm:000007", "kind": 0, "values": [[8, 0, 16777217]]}
        state["native_actor_bases"] = [valid]
        state_io.encode_payload(state)
        invalids = [dict(valid, base="null"), dict(valid, base="content:Oblivion.esm:000007"),
                    dict(valid, kind=2), dict(valid, kind=True), dict(valid, values=[]),
                    dict(valid, values=[[8, 0, 1], [8, 0, 2]]),
                    dict(valid, kind=1, values=[[28, 0, 1]])]
        for value in ([0, 0, -1], [7, 0, 256], [9, 0, 65536], [10, 0, -1], [8, 1, 1.0],
                      [40, 0, 1], [11, 0, 0], [37, 0, 0], [72, 1, 0], [40, 1, math.inf],
                      [8, 0, True], [8, False, 1], [8, 0, 2147483648]):
            invalids.append(dict(valid, values=[value]))
        for invalid in invalids:
            with self.subTest(invalid=invalid):
                state["native_actor_bases"] = [invalid]
                with self.assertRaises(state_io.RuntimeStateError):
                    state_io.encode_payload(state)
        state["native_actor_bases"] = [valid, valid]
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)

    def test_passive_ownership_version_eighteen_matches_independent_wire_and_preserves_order(self):
        state = make_state()
        state["schema_version"] = 17
        state["ai_rng_state"] = 1
        actor = {"actor": state["player"]["reference"], "base": "content:oblivion.esm:000007",
                 "owner": 0, "process": 0, "values": [[0., None, None, None] for _ in range(72)],
                 "player_form_values": None, "nonplayer_form_health": None}
        state["native_actor_values"] = [actor]
        legacy = state_io.encode_payload(state)
        spell = "content:abilities.esp:000123"
        foat, fosp = [int.from_bytes(code.encode("ascii"), "little") for code in ("FOAT", "FOSP")]
        ability = {"spell": spell, "effects": [[7, foat, 5, -0.], [2, fosp, 9, 50.]]}
        state["schema_version"] = 18
        actor["passive_abilities"] = [ability]
        field = b"\x01" + struct.pack("<II", 1, len(spell)) + spell.encode("ascii") + struct.pack("<I", 2)
        field += struct.pack("<IIII", 7, foat, 5, 0x80000000)
        field += struct.pack("<IIIf", 2, fosp, 9, 50.)
        expected = bytearray(legacy)
        struct.pack_into("<I", expected, len(state_io.MAGIC), 18)
        offset = len(legacy) - 40
        expected[offset:offset] = field
        payload = state_io.encode_payload(state)
        self.assertEqual(payload, bytes(expected))
        decoded = state_io.decode_payload(payload)
        self.assertEqual(decoded["native_actor_values"], [actor])
        self.assertEqual(struct.pack("<f", decoded["native_actor_values"][0]["passive_abilities"][0]["effects"][0][3]), b"\0\0\0\x80")
        self.assertEqual(state_io.encode_payload(decoded), payload)
        corrupt = bytearray(payload)
        corrupt[offset] = 2
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.decode_payload(bytes(corrupt))
        for size in range(len(field)):
            with self.assertRaises(state_io.RuntimeStateError):
                state_io.decode_payload(payload[:offset + size])
        state["schema_version"] = 17
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)
        old = state_io.decode_payload(legacy)
        self.assertNotIn("passive_abilities", old["native_actor_values"][0])
        self.assertEqual(state_io.encode_payload(old), legacy)
        old["schema_version"] = 18
        unknown = state_io.encode_payload(old)
        self.assertIsNone(state_io.decode_payload(unknown)["native_actor_values"][0]["passive_abilities"])
        old["native_actor_values"][0]["passive_abilities"] = []
        known = state_io.encode_payload(old)
        self.assertNotEqual(known, unknown)
        self.assertEqual(state_io.decode_payload(known)["native_actor_values"][0]["passive_abilities"], [])

    def test_original_undead_bone_resistances_retains_all_owned_effects(self):
        state = make_state()
        state.update(schema_version=78, ai_rng_state=1)
        # Original SPEL02b532; WABR's compiled NoMagnitude resolves to one.
        authored = [("RSDI", 63, 100), ("RSPO", 67, 100), ("RSFR", 62, 70),
                    ("WABR", 55, 1), ("RSPA", 66, 100), ("RSNW", 65, 100)]
        effects = [[i, int.from_bytes(code.encode("ascii"), "little"), av, value, value]
                   for i, (code, av, value) in enumerate(authored)]
        ability = {"spell": "content:oblivion.esm:02b532", "spell_type": 4, "effects": effects}
        actor = {"actor": state["player"]["reference"], "base": "content:oblivion.esm:000007",
                 "owner": 0, "process": 0, "values": [[0., None, None, None] for _ in range(72)],
                 "passive_abilities": [ability]}
        state["native_actor_values"] = [actor]
        payload = state_io.encode_payload(state)
        decoded = state_io.decode_payload(payload)
        self.assertEqual(decoded["native_actor_values"][0]["passive_abilities"], [ability])
        self.assertEqual(state_io.encode_payload(decoded), payload)

    def test_ogre_weakness_to_poison_retains_signed_modifier(self):
        state = make_state()
        state.update(schema_version=78, ai_rng_state=1)
        ability = {"spell": "content:oblivion.esm:0088a1", "spell_type": 4,
                   "effects": [[0, int.from_bytes(b"WKPO", "little"), 67, -25, 25]]}
        key, base = "content:oblivion.esm:0869a2", "content:oblivion.esm:08699e"
        state["references"] = [
            {"key": key, "base": base, "cell": state["player"]["cell"],
             "enabled": True, "deleted": False, "position": [0.] * 6, "inventory": [],
             "custom_state": {}, "owner": None, "lock_level": 0}
        ]
        state["native_actor_values"] = [
            {"actor": key, "base": base, "owner": 1, "process": 0,
             "values": [[0., None, None, None] for _ in range(72)],
             "passive_abilities": [ability]}
        ]
        payload = state_io.encode_payload(state)
        decoded = state_io.decode_payload(payload)
        self.assertEqual(decoded["native_actor_values"][0]["passive_abilities"], [ability])
        self.assertEqual(state_io.encode_payload(decoded), payload)

    def test_passive_ownership_rejects_malformed_duplicates_and_unsupported_effects(self):
        state = make_state()
        state["schema_version"] = 18
        state["ai_rng_state"] = 1
        effect = [0, int.from_bytes(b"FOAT", "little"), 5, -10.]
        valid = {"spell": "content:abilities.esp:000123", "effects": [effect]}
        actor = {"actor": state["player"]["reference"], "base": "content:oblivion.esm:000007",
                 "owner": 0, "process": 0, "values": [[0., None, None, None] for _ in range(72)]}
        state["native_actor_values"] = [actor]
        invalids = [True, {}, [valid, valid], [{**valid, "spell": "null"}],
                    [{**valid, "spell": "content:Abilities.esp:000123"}], [{**valid, "effects": []}],
                    [{**valid, "effects": [effect, effect]}]]
        for index, values in ((0, (-1, 1 << 32, True)), (1, (0, int.from_bytes(b"SEFF", "little"), True)),
                              (2, (-1, 72, True)), (3, (math.inf, math.nan, True, "1"))):
            for value in values:
                bad_effect = list(effect)
                bad_effect[index] = value
                invalids.append([{**valid, "effects": [bad_effect]}])
        invalids.extend([{**valid, "effects": [malformed]}] for malformed in ([], [0, 1, 5], "bad"))
        for invalid in invalids:
            actor["passive_abilities"] = invalid
            with self.subTest(invalid=invalid), self.assertRaises(state_io.RuntimeStateError):
                state_io.encode_payload(state)
        actor["passive_abilities"] = [valid]
        state_io.encode_payload(state)
        actor["passive_abilities"] = []
        state_io.encode_payload(state)
        state["schema_version"] = 17
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)

    def test_nonplayer_form_health_matches_version_seventeen_wire_and_legacy_absence(self):
        state = make_state()
        state["schema_version"] = 17
        state["ai_rng_state"] = 1
        key, base = "content:oblivion.esm:000901", "content:oblivion.esm:000800"
        state["references"] = [{"key": key, "base": base, "cell": state["player"]["cell"],
            "enabled": True, "deleted": False, "position": [0.] * 6, "inventory": [],
            "custom_state": {}, "owner": None, "lock_level": 0}]
        actor = {"actor": key, "base": base, "owner": 1, "process": 1,
            "values": [[0., None, None, None] for _ in range(72)], "player_form_values": None}
        state["native_actor_values"] = [actor]
        for health in (-(1 << 31), -16777217, 0, 16777217, (1 << 31) - 1):
            actor["nonplayer_form_health"] = health
            actor["values"][8][0] = struct.unpack("<f", struct.pack("<f", health))[0]
            payload = state_io.encode_payload(state)
            offset = len(payload) - 40 - 5
            self.assertEqual(payload[offset:offset + 5], b"\x01" + struct.pack("<i", health))
            self.assertEqual(state_io.decode_payload(payload)["native_actor_values"], [actor])
            legacy_state = copy.deepcopy(state)
            legacy_state["schema_version"] = 16
            del legacy_state["native_actor_values"][0]["nonplayer_form_health"]
            legacy = state_io.encode_payload(legacy_state)
            # Independent v16 -> v17 wire insertion: version header and optional field only.
            expected = bytearray(legacy)
            struct.pack_into("<I", expected, len(state_io.MAGIC), 17)
            expected[-40:-40] = b"\x01" + struct.pack("<i", health)
            self.assertEqual(payload, bytes(expected))
            decoded = state_io.decode_payload(legacy)
            self.assertNotIn("nonplayer_form_health", decoded["native_actor_values"][0])
            self.assertEqual(state_io.encode_payload(decoded), legacy)
            decoded["schema_version"] = 17
            promoted = state_io.decode_payload(state_io.encode_payload(decoded))
            self.assertIsNone(promoted["native_actor_values"][0]["nonplayer_form_health"])
            corrupt = bytearray(payload)
            corrupt[offset] = 2
            with self.assertRaises(state_io.RuntimeStateError):
                state_io.decode_payload(bytes(corrupt))
            for remove in range(1, 6):
                with self.assertRaises(state_io.RuntimeStateError):
                    state_io.decode_payload(payload[:offset + 5 - remove])
        for invalid in (True, 1., "1", -(1 << 31) - 1, 1 << 31):
            actor["nonplayer_form_health"] = invalid
            with self.assertRaises(state_io.RuntimeStateError):
                state_io.encode_payload(state)
        actor["nonplayer_form_health"] = 16777217
        actor["values"][8][0] = 16777218.
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)
        actor["values"][8][0] = 16777216.
        state["schema_version"] = 16
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)
        state["schema_version"] = 17
        actor.update(actor=state["player"]["reference"], owner=0)
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)

    def owned_bounty_state(self) -> dict:
        state = make_state()
        state["schema_version"] = 44
        state["ai_rng_state"] = 1
        state["native_actor_values"] = [{
            "actor": state["player"]["reference"], "base": "content:bounty-wire.esm:000009",
            "owner": 0, "process": 0, "values": [[0.0, None, None, None] for _ in range(72)],
            "bounty": {"normal": .25, "shivering_isles": -3.5, "player_in_shivering_isles": True},
        }]
        return state

    def test_reputation46_matches_independent_signed_wire_and_presence(self) -> None:
        state = self.owned_bounty_state()
        state["schema_version"] = 45
        actor = state["native_actor_values"][0]
        actor["values"][38] = [0., .5, .75, -.25]
        legacy = state_io.encode_payload(state)
        base = actor["base"].encode()
        offset = legacy.index(base) + len(base) + 2 + 72 * 5 + 12 + 2 + 10
        state["schema_version"] = 46
        actor["reputation"] = {"fame": 16777217, "infamy": -3, "bounty_accumulator": 777}
        expected = bytearray(legacy)
        struct.pack_into("<I", expected, len(b"OMW4STATE"), 46)
        expected = expected[:offset] + bytes.fromhex("0101000001fdffffff0109030000") + expected[offset:]
        payload = state_io.encode_payload(state)
        self.assertEqual(payload, bytes(expected))
        self.assertEqual(state_io.decode_payload(payload)["native_actor_values"][0]["reputation"], actor["reputation"])
        for flag in (offset, offset + 9):
            bad = bytearray(payload)
            bad[flag] = 2
            with self.assertRaises(state_io.RuntimeStateError):
                state_io.decode_payload(bytes(bad))
        for value in (None, 0, -(1 << 31), (1 << 31) - 1):
            actor["reputation"]["bounty_accumulator"] = value
            encoded = state_io.encode_payload(state)
            self.assertEqual(state_io.decode_payload(encoded)["native_actor_values"][0]["reputation"], actor["reputation"])
        for field in ("fame", "infamy", "bounty_accumulator"):
            for value in (True, 1.5, 1 << 31, -(1 << 31) - 1):
                bad = copy.deepcopy(state)
                bad["native_actor_values"][0]["reputation"][field] = value
                with self.assertRaises(state_io.RuntimeStateError):
                    state_io.encode_payload(bad)
        for version in (45, 46):
            bad = copy.deepcopy(state)
            bad["schema_version"] = version
            if version == 46:
                bad["player"]["actor_values"]["infamy"] = -3
            with self.assertRaises(state_io.RuntimeStateError):
                state_io.encode_payload(bad)

    def test_bounty45_preserves44_payload_layout(self) -> None:
        state = self.owned_bounty_state()
        legacy = state_io.encode_payload(state)
        state["schema_version"] = 45
        current = state_io.encode_payload(state)
        expected = bytearray(legacy)
        struct.pack_into("<I", expected, len(b"OMW4STATE"), 45)
        self.assertEqual(current, bytes(expected))
        self.assertEqual(state_io.decode_payload(legacy)["native_actor_values"],
                         state_io.decode_payload(current)["native_actor_values"])

    def test_owned_bounty44_matches_independent_wire_and_preserves_raw_float_bits(self) -> None:
        state = self.owned_bounty_state()
        payload = state_io.encode_payload(state)
        actor = state["native_actor_values"][0]
        base = actor["base"].encode()
        offset = payload.index(base) + len(base) + 2 + 72 * 5 + 2
        self.assertEqual(payload[offset:offset + 10], bytes.fromhex("01 0000803e 000060c0 01"))
        decoded = state_io.decode_payload(payload)
        self.assertEqual(decoded["native_actor_values"][0]["bounty"], actor["bounty"])
        self.assertEqual(state_io.encode_payload(decoded), payload)
        for flag in (offset, offset + 9):
            bad = bytearray(payload)
            bad[flag] = 2
            with self.assertRaises(state_io.RuntimeStateError):
                state_io.decode_payload(bytes(bad))
        for value in (-0.0, 2 ** -149, struct.unpack("<f", bytes.fromhex("ffff7f7f"))[0]):
            actor["bounty"].update(normal=value, shivering_isles=-value)
            bounty = state_io.decode_payload(state_io.encode_payload(state))["native_actor_values"][0]["bounty"]
            self.assertEqual(struct.pack("<ff", bounty["normal"], bounty["shivering_isles"]),
                             struct.pack("<ff", value, -value))

    def test_owned_bounty44_rejects_malformed_storage_duplicate_authority_and_downgrades(self) -> None:
        state = self.owned_bounty_state()
        # Bind each value now rather than sharing a late-bound loop variable.
        changes = [lambda a, x=x: a["bounty"].update(normal=x)
                   for x in (-1, math.inf, math.nan, True, 1e100)]
        max_float = (2 - 2 ** -23) * 2 ** 127
        changes += [lambda a: (a["bounty"].update(normal=max_float), a["values"][37].__setitem__(1, max_float))]
        changes += [lambda a: a["bounty"].update(shivering_isles=math.inf),
                    lambda a: a["bounty"].update(player_in_shivering_isles=1),
                    lambda a: a["bounty"].update(unknown=0),
                    lambda a: a["bounty"].pop("normal")]
        changes += [lambda a, channel=channel: a["values"][37].__setitem__(channel, .25)
                    for channel in (0,)]
        for change in changes:
            bad = copy.deepcopy(state)
            change(bad["native_actor_values"][0])
            with self.assertRaises(state_io.RuntimeStateError):
                state_io.encode_payload(bad)
        for channel in (1, 2, 3):
            valid = copy.deepcopy(state)
            valid["native_actor_values"][0]["values"][37][channel] = .25
            self.assertEqual(state_io.decode_payload(state_io.encode_payload(valid))["native_actor_values"][0]["values"][37],
                             valid["native_actor_values"][0]["values"][37])
        for version in range(9, 44):
            bad = copy.deepcopy(state)
            bad["schema_version"] = version
            with self.assertRaises(state_io.RuntimeStateError):
                state_io.encode_payload(bad)
        state["references"] = [{
            "key": "content:oblivion.esm:000001", "base": "content:oblivion.esm:000002",
            "cell": state["player"]["cell"], "position": [0.0] * 6, "enabled": True,
            "deleted": False, "owner": None, "lock_level": 0, "inventory": [], "custom_state": {},
        }]
        actor = state["native_actor_values"][0]
        actor.update(owner=1, actor=state["references"][0]["key"], base=state["references"][0]["base"])
        for alternate, realm in [(-1, False), (0, True)]:
            actor["bounty"].update(shivering_isles=alternate, player_in_shivering_isles=realm)
            with self.assertRaises(state_io.RuntimeStateError):
                state_io.encode_payload(state)
        actor["bounty"].update(shivering_isles=0, player_in_shivering_isles=False)
        state_io.encode_payload(state)

    def test_owned_bounty44_preserves_all_legacy_scalars_without_guessing_realm(self) -> None:
        for version in range(9, 44):
            state = self.owned_bounty_state()
            state["schema_version"] = version
            actor = state["native_actor_values"][0]
            del actor["bounty"]
            actor["values"][37] = [.25, 1.0, None, -0.0]
            payload = state_io.encode_payload(state)
            decoded = state_io.decode_payload(payload)
            self.assertNotIn("bounty", decoded["native_actor_values"][0])
            self.assertEqual(state_io.encode_payload(decoded), payload)
            decoded["schema_version"] = 44
            promoted = state_io.decode_payload(state_io.encode_payload(decoded))["native_actor_values"][0]
            self.assertIsNone(promoted["bounty"])
            self.assertEqual(promoted["values"][37], actor["values"][37])

    def test_player_form_values_match_cpp_version_ten_wire_and_preserve_legacy_absence(self) -> None:
        state = make_state()
        state["schema_version"] = 10
        state["ai_rng_state"] = 1
        actor = {"actor": state["player"]["reference"], "base": "content:oblivion.esm:000007",
                 "owner": 0, "process": 1, "values": [[0.0, None, None, None] for _ in range(72)],
                 "player_form_values": [-1, 0, -(1 << 31), (1 << 31) - 1]}
        actor["values"][8][0] = 123.0
        state["native_actor_values"] = [actor]
        payload = state_io.encode_payload(state)
        self.assertEqual(payload[-17:], bytes([1, 255, 255, 255, 255, 0, 0, 0, 0,
                                              0, 0, 0, 128, 255, 255, 255, 127]))
        self.assertEqual(state_io.decode_payload(payload)["native_actor_values"], [actor])
        nonplayer = copy.deepcopy(state)
        nonplayer_actor = nonplayer["native_actor_values"][0]
        nonplayer["references"] = [{
            "key": "content:oblivion.esm:000001", "base": "content:oblivion.esm:000002",
            "cell": state["player"]["cell"], "position": [0.0] * 6, "enabled": True,
            "deleted": False, "owner": None, "lock_level": 0, "inventory": [], "custom_state": {},
        }]
        nonplayer_actor.update(owner=1, actor=nonplayer["references"][0]["key"],
                               base=nonplayer["references"][0]["base"])
        with self.assertRaisesRegex(state_io.RuntimeStateError, "player ownership"):
            state_io.encode_payload(nonplayer)
        for removed in range(1, 18):
            with self.subTest(removed=removed), self.assertRaises(state_io.RuntimeStateError):
                state_io.decode_payload(payload[:-removed])
        corrupt = bytearray(payload)
        corrupt[-17] = 2
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.decode_payload(bytes(corrupt))
        for value in ([], [0] * 3, [0] * 5, [True, 0, 0, 0], [1.0, 0, 0, 0],
                      [1 << 31, 0, 0, 0], [-(1 << 31) - 1, 0, 0, 0], "0000"):
            actor["player_form_values"] = value
            with self.subTest(value=value), self.assertRaises(state_io.RuntimeStateError):
                state_io.encode_payload(state)
        actor["player_form_values"] = [0] * 4
        state["schema_version"] = 9
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)
        del actor["player_form_values"]
        legacy = state_io.decode_payload(state_io.encode_payload(state))
        self.assertNotIn("player_form_values", legacy["native_actor_values"][0])
        legacy["schema_version"] = 10
        migrated = state_io.decode_payload(state_io.encode_payload(legacy))
        self.assertIsNone(migrated["native_actor_values"][0]["player_form_values"])
        self.assertEqual(migrated["native_actor_values"][0]["values"][8][0], 123.0)

    def test_native_values_validate_identity_shape_enums_and_numeric_domain(self) -> None:
        state = make_state()
        state["schema_version"] = 9
        state["ai_rng_state"] = 1
        actor = {"actor": state["player"]["reference"], "base": "content:oblivion.esm:000007",
                 "owner": 0, "process": 1, "values": [[0.0, None, None, None] for _ in range(72)]}
        cases = []
        for key, value in (("actor", "null"), ("base", ""), ("base", "broken"), ("base", "content:oblivion.esm:000000"), ("owner", 1), ("owner", 2),
                           ("owner", False), ("process", 2), ("process", 1.0), ("values", [])):
            invalid = copy.deepcopy(actor)
            invalid[key] = value
            cases.append([invalid])
        for value in ([None, None, None, None], [True, None, None, None],
                      [1, None, None], [1, 0, float("nan"), 0], [1e100, None, None, None],
                      [3e38, 3e38, None, None]):
            invalid = copy.deepcopy(actor)
            invalid["values"][-1] = value
            cases.append([invalid])
        cases.append([actor, actor])
        invalid = copy.deepcopy(actor)
        invalid["actor"] = "content:oblivion.esm:000100"
        invalid["owner"] = 1
        cases.append([invalid])
        for actors in cases:
            state["native_actor_values"] = actors
            with self.subTest(actors=actors), self.assertRaises(state_io.RuntimeStateError):
                state_io.encode_payload(state)
        state["native_actor_values"] = [actor]
        state["schema_version"] = 8
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)

    def test_all_legacy_schemas_have_no_native_modifier_categories(self) -> None:
        for version in range(1, 9):
            state = make_state()
            state["schema_version"] = version
            state["ai_rng_state"] = 1
            state["player"]["inventory"] = []
            if version < 3:
                for key in ("name", "race", "class", "birthsign", "female", "character_generation_flags"):
                    state["player"].pop(key)
            if version < 2:
                state["script_event_sequence"] = 0
                state["script_instances"] = []
                state["quests"] = []
            restored = state_io.decode_payload(state_io.encode_payload(state))
            self.assertNotIn("native_actor_values", restored)
            restored["schema_version"] = 9
            restored["ai_rng_state"] = 1
            restored["player"].setdefault("name", "")
            restored["player"]["race"] = state_io.DEFAULT_MIGRATION_RACE
            restored["player"]["class"] = state_io.DEFAULT_MIGRATION_CLASS
            promoted = state_io.decode_payload(state_io.encode_payload(restored))
            self.assertEqual(promoted["native_actor_values"], [])

    def test_version_eight_physical_actions_have_canonical_cpp_wire_layout(self) -> None:
        state = make_state()
        state["schema_version"] = 8
        state["ai_rng_state"] = 1
        state["physical_actions"] = {"next": 5, "pending": [3, 1]}
        payload = state_io.encode_payload(state)
        self.assertEqual(payload[-28:], bytes([
            5, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0, 0,
            1, 0, 0, 0, 0, 0, 0, 0, 3, 0, 0, 0, 0, 0, 0, 0]))
        restored = state_io.decode_payload(payload)
        self.assertEqual(restored["physical_actions"], {"next": 5, "pending": [1, 3]})
        self.assertEqual(state_io.encode_payload(restored), payload)
        for removed in range(1, 29):
            with self.subTest(removed=removed), self.assertRaises(state_io.RuntimeStateError):
                state_io.decode_payload(payload[:-removed])
        for offset, value in ((-28, 0), (-8, 1), (-20, 255)):
            corrupt = bytearray(payload)
            corrupt[offset] = value
            with self.subTest(offset=offset), self.assertRaises(state_io.RuntimeStateError):
                state_io.decode_payload(bytes(corrupt))

    def test_version_eight_rejects_invalid_or_legacy_physical_actions(self) -> None:
        state = make_state()
        state["schema_version"] = 8
        state["ai_rng_state"] = 1
        for invalid in (
            None, {}, {"next": 0, "pending": []}, {"next": True, "pending": []},
            {"next": 2**64, "pending": []}, {"next": 5, "pending": [1, 1]},
            {"next": 5, "pending": [0]}, {"next": 5, "pending": [5]},
            {"next": 5, "pending": [True]}, {"next": 5, "pending": [1.0]},
            {"next": 5, "pending": "1"},
        ):
            state["physical_actions"] = invalid
            with self.subTest(invalid=invalid), self.assertRaises(state_io.RuntimeStateError):
                state_io.encode_payload(state)
        state["physical_actions"] = {"next": 2**64 - 1, "pending": [2**64 - 2]}
        restored = state_io.decode_payload(state_io.encode_payload(state))
        self.assertEqual(restored["physical_actions"], state["physical_actions"])
        state["schema_version"] = 7
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)

    def test_all_legacy_versions_promote_without_importing_ai_or_script_ids(self) -> None:
        for version in range(1, 8):
            with self.subTest(version=version):
                state = make_state()
                state["schema_version"] = version
                state["ai_rng_state"] = 1
                state["player"]["inventory"] = []
                if version < 3:
                    for key in ("name", "race", "class", "birthsign", "female", "character_generation_flags"):
                        state["player"].pop(key)
                if version < 2:
                    for key in ("script_event_sequence", "script_instances", "quests"):
                        state.pop(key)
                restored = state_io.decode_payload(state_io.encode_payload(state))
                self.assertNotIn("physical_actions", restored)
                payload = state_io.encode_payload(state)
                body = (struct.pack("<4sII", b"VERS", 4, version)
                        + struct.pack("<4sI", b"DATA", len(payload)) + payload)
                with tempfile.TemporaryDirectory() as directory:
                    source = Path(directory) / "old.omwsave"
                    target = Path(directory) / "new.omwsave"
                    source.write_bytes(struct.pack("<4sIII", b"T4ST", len(body), 0, 0) + body)
                    state_io.write_save(source, target, restored)
                    promoted = state_io.load_save(target)
                self.assertEqual(promoted["physical_actions"], {"next": 1, "pending": []})

    def test_captured_soul135_preserves_a_pending_kill_and_rejects_downgrade(self):
        state = self.combat_controller_state()
        state["schema_version"] = 135
        actor = state["references"][0]
        state["native_actor_life"] = [dict(actor=actor["key"], base=actor["base"], phase=1,
                                           recovery_remaining=0.0, killer="null")]
        state["next_death_event"] = 2
        event = dict(id=1, actor=actor["key"], killer=state["player"]["reference"], soul_trapped=True)
        state["pending_death_events"] = [event]
        encoded = state_io.encode_payload(state)
        loaded = state_io.decode_payload(encoded)
        self.assertEqual(loaded["pending_death_events"], [event])
        self.assertEqual(state_io.encode_payload(loaded), encoded)
        state["schema_version"] = 134
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)

    def test_lifecycle_preserves_fifo_and_fractional_timer(self) -> None:
        state = make_state()
        state["schema_version"] = 12
        state["ai_rng_state"] = 1
        actor = state["player"]["reference"]
        state["native_actor_life"] = [{"actor": actor, "base": "dynamic:player-base:0000000000000001",
                                       "phase": 2, "recovery_remaining": 3.125, "killer": "null"}]
        state["next_death_event"] = 9
        state["pending_death_events"] = [{"id": 2, "actor": actor, "killer": "null"},
                                          {"id": 8, "actor": actor, "killer": actor}]
        payload = state_io.encode_payload(state)
        loaded = state_io.decode_payload(payload)
        for key in ("native_actor_life", "next_death_event", "pending_death_events"):
            self.assertEqual(loaded[key], state[key])
        self.assertEqual(state_io.encode_payload(loaded), payload)
        for remove in range(1, 60):
            with self.subTest(remove=remove), self.assertRaises(state_io.RuntimeStateError):
                state_io.decode_payload(payload[:-remove])
        for field, value in (("phase", True), ("phase", 3), ("recovery_remaining", -1),
                             ("recovery_remaining", math.inf), ("recovery_remaining", True),
                             ("killer", "content:missing.esm:000001"), ("actor", actor.upper()), ("base", "null")):
            broken = copy.deepcopy(state)
            broken["native_actor_life"][0][field] = value
            with self.subTest(field=field, value=value), self.assertRaises(state_io.RuntimeStateError):
                state_io.encode_payload(broken)
        for events in (list(reversed(state["pending_death_events"])), [state["pending_death_events"][0]] * 2,
                       [{"id": 0, "actor": actor, "killer": "null"}],
                       [{"id": 9, "actor": actor, "killer": "null"}],
                       [{"id": True, "actor": actor, "killer": "null"}],
                       [{"id": 2, "actor": "null", "killer": "null"}]):
            broken = copy.deepcopy(state)
            broken["pending_death_events"] = events
            with self.subTest(events=events), self.assertRaises(state_io.RuntimeStateError):
                state_io.encode_payload(broken)
        for identity in (0, True, 2**64):
            broken = copy.deepcopy(state)
            broken["next_death_event"] = identity
            with self.assertRaises(state_io.RuntimeStateError):
                state_io.encode_payload(broken)
        state["schema_version"] = 11
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)

    def test_lifecycle_rejects_legacy_dead_conflict(self) -> None:
        state = make_state()
        state["schema_version"] = 12
        state["ai_rng_state"] = 1
        key, base = "content:oblivion.esm:000100", "content:oblivion.esm:000200"
        state["references"] = [{"key": key, "base": base, "cell": state["player"]["cell"],
                                "enabled": True, "deleted": False, "position": [0] * 6, "inventory": [],
                                "owner": None, "lock_level": 0, "custom_state": {"obscript.dead": True}}]
        state["native_actor_life"] = [{"actor": key, "base": base, "phase": 1,
                                       "recovery_remaining": 0, "killer": "null"}]
        self.assertEqual(state_io.decode_payload(state_io.encode_payload(state))["native_actor_life"],
                         state["native_actor_life"])
        for dead in (False, 1, "true"):
            state["references"][0]["custom_state"]["obscript.dead"] = dead
            with self.subTest(dead=dead), self.assertRaises(state_io.RuntimeStateError):
                state_io.encode_payload(state)
        state["references"][0]["custom_state"]["obscript.dead"] = False
        state["native_actor_life"][0]["phase"] = 2
        state["native_actor_life"][0]["recovery_remaining"] = .125
        state_io.encode_payload(state)

    def test_legacy_lifecycle_defaults_do_not_infer_death_from_health(self) -> None:
        for version in range(1, 12):
            state = make_state()
            state["schema_version"] = version
            state["ai_rng_state"] = 1
            state["player"]["inventory"] = []
            state["player"]["actor_values"]["health.current"] = -10
            if version < 3:
                for key in ("name", "race", "class", "birthsign", "female", "character_generation_flags"):
                    state["player"].pop(key)
            if version < 2:
                state["script_event_sequence"] = 0
                state["script_instances"] = []
                state["quests"] = []
            loaded = state_io.decode_payload(state_io.encode_payload(state))
            self.assertNotIn("native_actor_life", loaded)
            self.assertNotIn("pending_death_events", loaded)
            self.assertNotIn("next_death_event", loaded)

    def test_native_death_counter_storage_and_rejection(self):
        state = make_state()
        state["ai_rng_state"] = 1
        state["schema_version"] = 13
        state["native_death_counts"] = [{"base": "content:actors.esm:000123", "count": 65535},
                                         {"base": "dynamic:player-base:0000000000000001", "count": 32768}]
        encoded = state_io.encode_payload(state)
        self.assertEqual(state_io.decode_payload(encoded)["native_death_counts"], state["native_death_counts"])
        for count in [-1, 65536, True, 1.5]:
            broken = copy.deepcopy(state)
            broken["native_death_counts"][0]["count"] = count
            with self.subTest(count=count), self.assertRaises(state_io.RuntimeStateError):
                state_io.encode_payload(broken)
        for base in ["null", "content:Actors.esm:000123", "bad"]:
            broken = copy.deepcopy(state)
            broken["native_death_counts"][0]["base"] = base
            with self.subTest(base=base), self.assertRaises(state_io.RuntimeStateError):
                state_io.encode_payload(broken)
        broken = copy.deepcopy(state)
        broken["native_death_counts"].append(broken["native_death_counts"][0])
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(broken)
        state["schema_version"] = 12
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.decode_payload(encoded[:-1])

    def test_old_payload_does_not_invent_death_counts(self):
        state = make_state()
        state["ai_rng_state"] = 1
        for version in range(4, 13):
            state["schema_version"] = version
            self.assertNotIn("native_death_counts", state_io.decode_payload(state_io.encode_payload(state)))

    def test_native_breath_round_trip_and_strict_validation(self):
        state = make_state()
        state["schema_version"] = 14
        state["ai_rng_state"] = 1
        actor = state["player"]["reference"]
        state["native_actor_values"] = [{"actor": actor,
            "base": "dynamic:player-base:0000000000000001", "owner": 0, "process": 1,
            "values": [[0, None, None, None] for _ in range(72)]}]
        for remaining in (0, -.125, .125, 20, 3.4028234663852886e38):
            state["native_actor_breath"] = [{"actor": actor, "remaining": remaining}]
            encoded = state_io.encode_payload(state)
            restored = state_io.decode_payload(encoded)
            self.assertEqual(restored["native_actor_breath"], state["native_actor_breath"])
            self.assertEqual(state_io.encode_payload(restored), encoded)
        for entry in ({"actor": actor, "remaining": float("nan")},
                      {"actor": actor, "remaining": float("inf")},
                      {"actor": actor, "remaining": -float("inf")},
                      {"actor": actor, "remaining": 1e40},
                      {"actor": actor, "remaining": True},
                      {"actor": "dynamic:missing:0000000000000001", "remaining": 1},
                      {"actor": "null", "remaining": 1},
                      {"actor": actor}, {"actor": actor, "remaining": 1, "extra": 1}):
            broken = copy.deepcopy(state)
            broken["native_actor_breath"] = [entry]
            with self.subTest(entry=entry), self.assertRaises(state_io.RuntimeStateError):
                state_io.encode_payload(broken)
        state["native_actor_breath"] = [{"actor": actor, "remaining": .125}] * 2
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)
        state["native_actor_breath"].pop()
        state["schema_version"] = 13
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)

    def test_native_breath_rejects_corrupt_binary_tail(self):
        state = make_state()
        state["schema_version"] = 14
        state["ai_rng_state"] = 1
        actor = state["player"]["reference"]
        state["native_actor_values"] = [{"actor": actor,
            "base": "dynamic:player-base:0000000000000001", "owner": 0, "process": 1,
            "values": [[0, None, None, None] for _ in range(72)]}]
        state["native_actor_breath"] = [{"actor": actor, "remaining": .125}]
        payload = state_io.encode_payload(state)
        entry = struct.pack("<I", len(actor)) + actor.encode() + struct.pack("<f", .125)
        self.assertEqual(payload[-len(entry)-4:], struct.pack("<I", 1) + entry)
        prefix = payload[:-len(entry)-4]
        for tail in (struct.pack("<I", 2) + entry * 2,
                     struct.pack("<I", 0xffffffff),
                     struct.pack("<I", 1) + entry[:-4] + struct.pack("<f", float("inf")),
                     struct.pack("<I", 1) + entry.replace(b"dynamic:", b"Dynamic:")):
            with self.subTest(tail=tail), self.assertRaises(state_io.RuntimeStateError):
                state_io.decode_payload(prefix + tail)
        for count in range(1, len(entry) + 5):
            with self.subTest(count=count), self.assertRaises(state_io.RuntimeStateError):
                state_io.decode_payload(payload[:-count])

    def test_legacy_payloads_leave_native_breath_absent(self):
        for version in range(1, 14):
            state = make_state()
            state["schema_version"] = version
            state["ai_rng_state"] = 1
            state["player"]["inventory"] = []
            if version < 3:
                for key in ("name", "race", "class", "birthsign", "female", "character_generation_flags"):
                    state["player"].pop(key)
            if version < 2:
                for key in ("script_event_sequence", "script_instances", "quests"):
                    state.pop(key)
            loaded = state_io.decode_payload(state_io.encode_payload(state))
            self.assertNotIn("native_actor_breath", loaded)



    def engagement_state(self):
        state = make_state()
        state["schema_version"] = 15
        state["ai_rng_state"] = 1
        actor, base = "content:actors.esm:000001", "content:actors.esm:000002"
        state["references"] = [{"key": actor, "base": base, "cell": state["player"]["cell"],
                                "position": [0.0] * 6, "enabled": True, "deleted": False,
                                "inventory": [], "custom_state": {}, "owner": None, "lock_level": 0}]
        player = state["player"]["reference"]
        state["native_actor_values"] = [
            {"actor": key, "base": record, "owner": owner, "process": 1,
             "values": [[0, None, None, None] for _ in range(72)]}
            for key, record, owner in [(actor, base, 1), (player, "dynamic:player-base:0000000000000001", 0)]]
        state["native_actor_life"] = [
            {"actor": value["actor"], "base": value["base"], "phase": 0, "recovery_remaining": 0, "killer": "null"}
            for value in state["native_actor_values"]]
        state["native_combat_engagements"] = [{"first": actor, "second": player}]
        return state

    def test_owned_physical_action_v20_wire_legacy_and_invalid_bindings(self):
        state = self.engagement_state()
        state["schema_version"] = 20
        actor = state["native_actor_values"][0]["actor"]
        state["physical_actions"] = {"next": 7, "pending": [5, 2, 1]}
        state["physical_action_owners"] = [{"id": 5, "actor": actor}, {"id": 2, "actor": actor}]
        payload = state_io.encode_payload(state)
        decoded = state_io.decode_payload(payload)
        self.assertEqual(decoded["physical_action_owners"], list(reversed(state["physical_action_owners"])))
        self.assertEqual(state_io.encode_payload(decoded), payload)
        entry = struct.pack("<QI", 2, len(actor)) + actor.encode()
        tail = struct.pack("<I", 2) + entry + struct.pack("<QI", 5, len(actor)) + actor.encode()
        self.assertEqual(payload[-len(tail):], tail)
        prefix = payload[:-len(tail)]
        for bad in (struct.pack("<I", 2) + entry * 2, struct.pack("<I", 0xffffffff),
                    tail.replace(b"content:", b"Content:", 1)):
            with self.assertRaises(state_io.RuntimeStateError):
                state_io.decode_payload(prefix + bad)
        for cut in range(1, len(tail) + 1):
            with self.assertRaises(state_io.RuntimeStateError):
                state_io.decode_payload(payload[:-cut])
        for change in (lambda x: x.update(schema_version=19),
                       lambda x: x["physical_action_owners"][0].update(id=0),
                       lambda x: x["physical_action_owners"][0].update(id=3),
                       lambda x: x["physical_action_owners"][0].update(id=True),
                       lambda x: x["physical_action_owners"][0].update(actor="null"),
                       lambda x: x["physical_action_owners"][0].update(actor="content:missing.esm:000001"),
                       lambda x: x["native_actor_values"].clear(),
                       lambda x: x["native_actor_life"].clear(),
                       lambda x: x["native_actor_life"][0].update(phase=1),
                       lambda x: x["native_actor_life"][0].update(phase=2)):
            broken = copy.deepcopy(state); change(broken)
            with self.assertRaises(state_io.RuntimeStateError):
                state_io.encode_payload(broken)
        state["schema_version"] = 19
        state["physical_action_owners"] = []
        old = state_io.encode_payload(state)
        self.assertNotIn("physical_action_owners", state_io.decode_payload(old))
        state["schema_version"] = 20
        expected = bytearray(old)
        struct.pack_into("<I", expected, len(state_io.MAGIC), 20)
        self.assertEqual(state_io.encode_payload(state), bytes(expected) + struct.pack("<I", 0))

    def test_native_combat_engagement_roundtrip_and_validation(self):
        state = self.engagement_state()
        restored = state_io.decode_payload(state_io.encode_payload(state))
        self.assertEqual(restored["native_combat_engagements"], state["native_combat_engagements"])
        first, second = state["native_combat_engagements"][0].values()
        for entries in ([{"first": first, "second": first}], [{"first": second, "second": first}],
                        [{"first": "null", "second": second}], [{"first": first}],
                        [{"first": first, "second": second, "extra": 1}],
                        state["native_combat_engagements"] * 2):
            invalid = copy.deepcopy(state)
            invalid["native_combat_engagements"] = entries
            with self.subTest(entries=entries), self.assertRaises(state_io.RuntimeStateError):
                state_io.encode_payload(invalid)
        for change in (lambda s: s.update(schema_version=14), lambda s: s["native_actor_values"].pop(),
                       lambda s: s["native_actor_life"].pop(),
                       lambda s: s["native_actor_life"][0].update(phase=1)):
            invalid = copy.deepcopy(state)
            change(invalid)
            with self.assertRaises(state_io.RuntimeStateError):
                state_io.encode_payload(invalid)
        state["native_actor_life"][0]["phase"] = 2
        state_io.encode_payload(state)

    def test_native_combat_engagement_corrupt_wire_tail(self):
        state = self.engagement_state()
        payload = state_io.encode_payload(state)
        pair = state["native_combat_engagements"][0]
        entry = b"".join(struct.pack("<I", len(key)) + key.encode() for key in pair.values())
        self.assertEqual(payload[-len(entry)-4:], struct.pack("<I", 1) + entry)
        prefix = payload[:-len(entry)-4]
        for tail in (struct.pack("<I", 2) + entry * 2, struct.pack("<I", 0xffffffff),
                     struct.pack("<I", 1) + entry.replace(b"content:", b"Content:")):
            with self.subTest(tail=tail), self.assertRaises(state_io.RuntimeStateError):
                state_io.decode_payload(prefix + tail)
        for cut in range(1, len(entry) + 5):
            with self.subTest(cut=cut), self.assertRaises(state_io.RuntimeStateError):
                state_io.decode_payload(payload[:-cut])

    def test_legacy_versions_do_not_invent_combat_membership(self):
        for version in range(1, 15):
            state = make_state()
            state["schema_version"] = version
            state["ai_rng_state"] = 1
            state["player"]["inventory"] = []
            if version < 3:
                for key in ("name", "race", "class", "birthsign", "female", "character_generation_flags"):
                    state["player"].pop(key)
            if version < 2:
                for key in ("script_event_sequence", "script_instances", "quests"):
                    state.pop(key)
            loaded = state_io.decode_payload(state_io.encode_payload(state))
            self.assertNotIn("native_combat_engagements", loaded)

    @staticmethod
    def clock_state():
        state = make_state()
        state["schema_version"] = 16
        state["ai_rng_state"] = 1
        actor = state["player"]["reference"]
        state["native_actor_values"] = [{"actor": actor,
            "base": "dynamic:player-base:0000000000000001", "owner": 0, "process": 1,
            "values": [[0, None, None, None] for _ in range(72)]}]
        state["native_actor_manager_time"] = .125
        state["native_actor_update_times"] = [{"actor": actor, "time": 100000.0}]
        return state

    def test_scripted_chameleon_round_trip(self):
        state = make_state()
        effect = {"spell": "content:oblivion.esm:083600", "magnitude": 100.0, "remaining": 2870.0}
        actor = {"actor": "content:oblivion.esm:01cef1", "base": "content:oblivion.esm:02d01e",
                 "owner": 1, "process": 1, "values": [[0, None, None, None] for _ in range(72)],
                 "spell_chameleon": [effect]}
        state.update(schema_version=119, ai_rng_state=1, native_actor_values=[actor])
        state["references"].append(dict(key=actor["actor"], base=actor["base"], cell=state["player"]["cell"],
                                        position=[0.0] * 6, enabled=True, deleted=False, lock_level=0,
                                        owner=None, inventory=[], custom_state={}))
        payload = state_io.encode_payload(state)
        self.assertEqual(state_io.decode_payload(payload)["native_actor_values"][0]["spell_chameleon"], [effect])
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(dict(state, schema_version=118))
        actor["spell_chameleon"].append(effect)
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)

    def test_buoyancy_round_trip_and_legacy_save(self):
        state = self.clock_state()
        state["schema_version"] = 120
        actor = state["native_actor_values"][0]
        effect = {"spell": "content:oblivion.esm:01fbb4", "magnitude": 4.5, "remaining": 20}
        actor["buoyancy"] = effect
        restored = state_io.decode_payload(state_io.encode_payload(state))
        self.assertEqual(restored["native_actor_values"][0]["buoyancy"], effect)
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(dict(state, schema_version=119))
        del actor["buoyancy"]
        restored = state_io.decode_payload(state_io.encode_payload(dict(state, schema_version=119)))
        self.assertNotIn("buoyancy", restored["native_actor_values"][0])

    def test_frost_shell_round_trip_and_legacy_save(self):
        state = self.clock_state()
        state["schema_version"] = 121
        actor = state["native_actor_values"][0]
        effect = {"source": "content:oblivion.esm:0888ef", "magnitude": 10, "remaining": 18}
        actor["frost_shell"] = effect
        restored = state_io.decode_payload(state_io.encode_payload(state))
        self.assertEqual(restored["native_actor_values"][0]["frost_shell"], effect)
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(dict(state, schema_version=120))
        actor["frost_shell"] = dict(effect, remaining=31)
        state_io.encode_payload(state)
        actor["frost_shell"]["remaining"] = 0
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)
        del actor["frost_shell"]
        restored = state_io.decode_payload(state_io.encode_payload(dict(state, schema_version=120)))
        self.assertNotIn("frost_shell", restored["native_actor_values"][0])

    def test_native_clock_round_trip_and_invalid_state(self):
        state = self.clock_state()
        for value in (0.0, -0.0, -.125, .125, 100000, -3.4028234663852886e38):
            state["native_actor_manager_time"] = value
            state["native_actor_update_times"][0]["time"] = value
            payload = state_io.encode_payload(state)
            restored = state_io.decode_payload(payload)
            self.assertEqual(restored["native_actor_manager_time"], value)
            self.assertEqual(math.copysign(1, restored["native_actor_manager_time"]), math.copysign(1, value))
            self.assertEqual(restored["native_actor_update_times"], state["native_actor_update_times"])
            self.assertEqual(state_io.encode_payload(restored), payload)
        for invalid in (100000.0078125, float("inf"), -float("inf"), float("nan"), 1e100, True, "0", None):
            broken = self.clock_state()
            broken["native_actor_manager_time"] = invalid
            with self.assertRaises(state_io.RuntimeStateError):
                state_io.encode_payload(broken)
            broken = self.clock_state()
            broken["native_actor_update_times"][0]["time"] = invalid
            with self.assertRaises(state_io.RuntimeStateError):
                state_io.encode_payload(broken)
        for entries in ([{"actor": "dynamic:missing:0000000000000001", "time": 0}],
                        state["native_actor_update_times"] * 2, [{"actor": state["player"]["reference"]}]):
            broken = self.clock_state()
            broken["native_actor_update_times"] = entries
            with self.assertRaises(state_io.RuntimeStateError):
                state_io.encode_payload(broken)
        state = self.clock_state()
        state["schema_version"] = 15
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)

    def test_native_clock_wire_negative_cases(self):
        state = self.clock_state()
        payload = state_io.encode_payload(state)
        entry = state["native_actor_update_times"][0]
        wire_entry = struct.pack("<I", len(entry["actor"])) + entry["actor"].encode() + struct.pack("<f", entry["time"])
        suffix = struct.pack("<fI", .125, 1) + wire_entry
        self.assertEqual(payload[-len(suffix):], suffix)
        prefix = payload[:-len(suffix)]
        for tail in (struct.pack("<fI", .125, 2) + wire_entry * 2,
                     struct.pack("<fI", .125, 0xffffffff),
                     struct.pack("<fI", float("inf"), 1) + wire_entry,
                     suffix[:-4] + struct.pack("<f", float("nan")),
                     suffix.replace(b"dynamic:", b"Dynamic:", 1)):
            with self.assertRaises(state_io.RuntimeStateError):
                state_io.decode_payload(prefix + tail)
        for cut in range(1, len(suffix) + 1):
            with self.assertRaises(state_io.RuntimeStateError):
                state_io.decode_payload(payload[:-cut])

    def test_legacy_versions_do_not_invent_actor_clocks(self):
        for version in range(1, 16):
            state = make_state()
            state["schema_version"] = version
            state["ai_rng_state"] = 1
            state["player"]["inventory"] = []
            if version < 3:
                for key in ("name", "race", "class", "birthsign", "female", "character_generation_flags"):
                    state["player"].pop(key)
            if version < 2:
                for key in ("script_event_sequence", "script_instances", "quests"):
                    state.pop(key)
            loaded = state_io.decode_payload(state_io.encode_payload(state))
            self.assertNotIn("native_actor_manager_time", loaded)
            self.assertNotIn("native_actor_update_times", loaded)



    def melee_state(self):
        state = self.engagement_state()
        state["schema_version"] = 21
        actor = state["native_actor_values"][0]["actor"]
        state["physical_actions"] = {"next": 7, "pending": [5, 2, 1]}
        state["physical_action_owners"] = [{"id": 5, "actor": actor}, {"id": 2, "actor": actor}]
        state["native_melee_states"] = [{"actor": actor,
            "input": {"held_seconds": .25, "input_held": True, "prefer_left": False, "queued": 2},
            "strike": {"id": 2, "kind": 3, "weapon_base": "content:oblivion.esm:000400",
                "animation_group": "onehandattackforwardpower", "playback_speed": 1.25,
                "animation_time": .5, "contact_committed": False}}]
        return state

    def dodge_state(self):
        old = self.first_person_strike_state()
        payload = state_io.encode_payload(old)
        body = struct.pack("<4sII", b"VERS", 4, old["schema_version"]) + struct.pack("<4sI", b"DATA", len(payload)) + payload
        with tempfile.TemporaryDirectory() as directory:
            source, target = Path(directory) / "old.omwsave", Path(directory) / "new.omwsave"
            source.write_bytes(struct.pack("<4sIII", b"T4ST", len(body), 0, 0) + body)
            state_io.write_save(source, target, old)
            state = state_io.load_save(target)
        melee = state["native_melee_states"][0]
        for view in (melee, melee["first_person"]):
            view["strike"] = None
        identity = state["physical_actions"]["next"]
        state["physical_actions"]["next"] += 1
        melee["dodge"] = {"action": identity, "group": 11,
            "body": {"group": "dodgeforward", "time": .25, "begin": 0., "end": 1., "rate": 1.5},
            "first_person": {"group": "dodgeforward", "time": .125, "begin": 0., "end": .75, "rate": .75}}
        next(x for x in state["native_actor_values"] if x["actor"] == melee["actor"]).update(process_action=9, process_knocked_state=0)
        return state

    def test_dodge77_preserves_both_samples_and_directions_without_legacy_invention(self):
        for group, name in enumerate(("dodgeforward", "dodgeback", "dodgeleft", "dodgeright"), 11):
            state = self.dodge_state()
            dodge = state["native_melee_states"][0]["dodge"]
            dodge["group"] = group
            for view in (dodge["body"], dodge["first_person"]): view["group"] = name
            payload = state_io.encode_payload(state)
            self.assertEqual(state_io.decode_payload(payload), state)
            self.assertEqual(state_io.encode_payload(state_io.decode_payload(payload)), payload)
        state = self.dodge_state()
        melee = state["native_melee_states"][0]
        melee.pop("dodge")
        next(x for x in state["native_actor_values"] if x["actor"] == melee["actor"])["process_action"] = -1
        state["schema_version"] = 76
        self.assertNotIn("dodge", state_io.decode_payload(state_io.encode_payload(state))["native_melee_states"][0])

    def test_dodge77_rejects_lost_owner_replay_bad_views_and_legacy_payload(self):
        for fault in range(13):
            with self.subTest(fault=fault):
                state = self.dodge_state(); melee = state["native_melee_states"][0]; dodge = melee["dodge"]
                values = next(x for x in state["native_actor_values"] if x["actor"] == melee["actor"])
                if fault == 0: values["process_action"] = 6
                if fault == 1: values["process_knocked_state"] = 1
                if fault == 2: state["physical_actions"]["pending"].append(dodge["action"])
                if fault == 3: dodge["action"] = state["physical_actions"]["next"]
                if fault == 4: dodge["group"] = 10
                if fault == 5: dodge["body"]["group"] = "dodgeright"
                if fault == 6: dodge["body"]["rate"] = 0
                if fault == 7: dodge["first_person"]["time"] = 1
                if fault == 8: dodge["body"]["end"] = 0
                if fault == 9: dodge["first_person"]["rate"] = float("nan")
                if fault == 10: state["native_animation_clocks"] = []
                if fault == 11: state["schema_version"] = 76
                if fault == 12: melee["dodge"] = None
                with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)

    def test_dodge77_retains_fading_block_history_but_rejects_resident_block(self):
        state = self.dodge_state()
        melee = state["native_melee_states"][0]
        fading = dict(animation_group="handtohandblockidle", animation_time=0.,
            sequence_timing=dict(easing=False, offset=None, ease_start=None, last_input=None,
                ease_end=0., weighted_time=0., output_time=0.),
            retirement=dict(duration=.5, start_clock=None), inactive=False, pose_snapshot=None)
        for view in (melee, melee["first_person"]):
            view["held_blocks"] = [copy.deepcopy(fading)]
        wire = state_io.encode_payload(state)
        self.assertEqual(state_io.decode_payload(wire), state)
        for first in (False, True):
            broken = copy.deepcopy(state)
            view = broken["native_melee_states"][0]
            if first: view = view["first_person"]
            view["held_blocks"][0]["retirement"] = None
            with self.subTest(first=first), self.assertRaisesRegex(state_io.RuntimeStateError, "Conflicting"):
                state_io.encode_payload(broken)

    def test_melee_v76_release_requirement_roundtrip_and_legacy_promotion(self):
        old = self.melee_state()
        entry = old["native_melee_states"][0]
        entry["strike"] = None
        entry["input"].update(held_seconds=0, input_held=True, queued=0)
        payload = state_io.encode_payload(old)
        body = struct.pack("<4sII", b"VERS", 4, 21) + struct.pack("<4sI", b"DATA", len(payload)) + payload
        with tempfile.TemporaryDirectory() as directory:
            source, target = Path(directory) / "old.omwsave", Path(directory) / "new.omwsave"
            source.write_bytes(struct.pack("<4sIII", b"T4ST", len(body), 0, 0) + body)
            state_io.write_save(source, target, old)
            promoted = state_io.load_save(target)
        self.assertEqual(promoted["schema_version"], state_io.CURRENT_VERSION)
        control = promoted["native_melee_states"][0]["input"]
        self.assertFalse(control["require_release"])
        control["require_release"] = True
        wire = state_io.encode_payload(promoted)
        self.assertEqual(state_io.decode_payload(wire), promoted)
        self.assertEqual(state_io.encode_payload(state_io.decode_payload(old_payload := payload)), old_payload)
        for version in (21, 75):
            bad = copy.deepcopy(promoted); bad["schema_version"] = version
            with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(bad)
            with self.assertRaises(state_io.RuntimeStateError): state_io._upgrade_melee_input_release(bad)
        for field, value in (("require_release", 1), ("input_held", False), ("held_seconds", .1), ("queued", 1)):
            bad = copy.deepcopy(promoted); bad["native_melee_states"][0]["input"][field] = value
            with self.subTest(field=field), self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(bad)

    def test_melee_v76_use_release_gate_allows_independently_triggered_counter(self):
        state = self.first_person_strike_state()
        state_io._upgrade_passive_melee(state)
        state["schema_version"] = 60
        actor = state["player"]["reference"]
        melee = state["native_melee_states"][0]
        for view in (melee, melee["first_person"]):
            view["strike"].update(kind=7, animation_group="handtohandblockattack", playback_speed=1,
                                 contact_committed=False, ordinary_phase=0, power_phase=0,
                                 retirement=None, inactive=False)
        next(v for v in state["native_actor_values"] if v["actor"] == actor)["process_action"] = 2
        state["physical_actions"]["pending"].append(3)
        state["physical_actions"]["pending"].sort()
        state["physical_action_owners"].append({"id": 3, "actor": actor})
        state["physical_action_owners"].sort(key=lambda v: v["id"])
        payload = state_io.encode_payload(state)
        body = struct.pack("<4sII", b"VERS", 4, 60) + struct.pack("<4sI", b"DATA", len(payload)) + payload
        with tempfile.TemporaryDirectory() as directory:
            source, target = Path(directory) / "old.omwsave", Path(directory) / "new.omwsave"
            source.write_bytes(struct.pack("<4sIII", b"T4ST", len(body), 0, 0) + body)
            state_io.write_save(source, target, state)
            promoted = state_io.load_save(target)
        promoted["native_melee_states"][0]["input"].update(
            held_seconds=0, input_held=True, queued=0, require_release=True)
        self.assertEqual(state_io.decode_payload(state_io.encode_payload(promoted)), promoted)

    def test_melee_v21_exact_wire_and_all_kinds_queues_commit_continuation(self):
        state = self.melee_state()
        entry = state["native_melee_states"][0]
        actor = entry["actor"]
        legacy = copy.deepcopy(state); legacy["schema_version"] = 20; legacy["native_melee_states"] = []
        prefix = bytearray(state_io.encode_payload(legacy))
        struct.pack_into("<I", prefix, len(state_io.MAGIC), 21)
        gear = entry["strike"]["weapon_base"]
        group = entry["strike"]["animation_group"]
        tail = (struct.pack("<II", 1, len(actor.encode())) + actor.encode() + struct.pack("<fBBBBQB", .25, 1, 0, 2, 1, 2, 3)
            + struct.pack("<I", len(gear.encode())) + gear.encode()
            + struct.pack("<I", len(group.encode())) + group.encode() + struct.pack("<ffB", 1.25, .5, 0))
        payload = state_io.encode_payload(state)
        self.assertEqual(payload, prefix + tail)
        for kind in range(7):
            for queued in range(3):
                for committed in (False, True):
                    with self.subTest(kind=kind, queued=queued, committed=committed):
                        candidate = copy.deepcopy(state)
                        melee = candidate["native_melee_states"][0]
                        melee["input"].update(queued=queued, input_held=False)
                        melee["strike"].update(kind=kind, contact_committed=committed, weapon_base="null")
                        if committed:
                            candidate["physical_actions"]["pending"].remove(2)
                            candidate["physical_action_owners"] = [x for x in candidate["physical_action_owners"] if x["id"] != 2]
                        encoded = state_io.encode_payload(candidate)
                        decoded = state_io.decode_payload(encoded)
                        self.assertEqual(decoded["native_melee_states"], candidate["native_melee_states"])
                        self.assertEqual(state_io.encode_payload(decoded), encoded)
        entry["strike"] = None
        self.assertIsNone(state_io.decode_payload(state_io.encode_payload(state))["native_melee_states"][0]["strike"])
        self.assertNotIn("native_melee_states", state_io.decode_payload(state_io.encode_payload(legacy)))
        promoted = copy.deepcopy(legacy); promoted["schema_version"] = 21
        self.assertEqual(state_io.encode_payload(promoted), prefix + bytes(4))

    def test_melee_v22_phase_wire_old_save_promotion_and_corruption(self):
        old = self.melee_state()
        old_payload = state_io.encode_payload(old)
        state = copy.deepcopy(old)
        state_io._upgrade_melee_phases(state)
        state["schema_version"] = 22
        expected = bytearray(old_payload)
        struct.pack_into("<I", expected, len(state_io.MAGIC), 22)
        expected.append(0)
        self.assertEqual(state_io.encode_payload(state), bytes(expected))
        for phase in range(4):
            for committed in (False, True):
                candidate = copy.deepcopy(state)
                candidate["native_melee_states"][0]["strike"].update(ordinary_phase=phase, contact_committed=committed)
                if committed:
                    candidate["physical_actions"]["pending"].remove(2)
                    candidate["physical_action_owners"] = [x for x in candidate["physical_action_owners"] if x["id"] != 2]
                payload = state_io.encode_payload(candidate)
                self.assertEqual(payload[-1], phase)
                self.assertEqual(state_io.decode_payload(payload)["native_melee_states"], candidate["native_melee_states"])
        for value in (-1, 4, 255, True, 1., None):
            bad = copy.deepcopy(state)
            bad["native_melee_states"][0]["strike"]["ordinary_phase"] = value
            with self.subTest(value=value), self.assertRaises(state_io.RuntimeStateError):
                state_io.encode_payload(bad)
        bad = copy.deepcopy(state); del bad["native_melee_states"][0]["strike"]["ordinary_phase"]
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(bad)
        state_io._upgrade_melee_phases(bad) # Current malformed fields must not be repaired.
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(bad)
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.decode_payload(bytes(expected[:-1]))
        expected[-1] = 255
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.decode_payload(bytes(expected))
        self.assertEqual(state_io.encode_payload(old), old_payload)
        body = (struct.pack("<4sII", b"VERS", 4, 21)
                + struct.pack("<4sI", b"DATA", len(old_payload)) + old_payload)
        with tempfile.TemporaryDirectory() as directory:
            source = Path(directory) / "old.omwsave"
            target = Path(directory) / "new.omwsave"
            untouched = struct.pack("<4sIII", b"TEST", 12, 0, 0) + struct.pack("<4sI", b"DATA", 4) + b"keep"
            source.write_bytes(untouched + struct.pack("<4sIII", b"T4ST", len(body), 0, 0) + body)
            state_io.write_save(source, target, state_io.load_save(source))
            saved = state_io.load_save(target)
            self.assertEqual(saved["schema_version"], state_io.CURRENT_VERSION)
            self.assertEqual(saved["native_melee_states"][0]["strike"]["ordinary_phase"], 0)
            self.assertEqual(saved["physical_actions"]["pending"], [1, 2, 5])
            self.assertEqual(target.read_bytes()[:len(untouched)], untouched)
        promoted = copy.deepcopy(old); state_io._upgrade_melee_phases(promoted)
        self.assertEqual(promoted["native_melee_states"][0]["strike"]["ordinary_phase"], 0)
        self.assertEqual(promoted["physical_actions"], old["physical_actions"])
        self.assertEqual(promoted["physical_action_owners"], old["physical_action_owners"])

    def test_melee_v21_rejects_malformed_duplicate_replay_and_corrupt_tail(self):
        state = self.melee_state()
        changes = [lambda x: x.update(schema_version=20),
            lambda x: x["native_melee_states"].append(copy.deepcopy(x["native_melee_states"][0])),
            lambda x: x["native_melee_states"][0].update(actor="null"),
            lambda x: x["native_melee_states"][0].update(actor="content:missing.esm:000001"),
            lambda x: x["native_actor_life"][0].update(phase=2),
            lambda x: x["physical_action_owners"].clear(),
            lambda x: x["native_melee_states"][0]["strike"].update(contact_committed=True)]
        for key, values in (("held_seconds", (-1, math.nan, math.inf, True, 1e100)),
                            ("input_held", (0, 2, None)), ("prefer_left", (1, None)), ("queued", (-1, 3, True, .5))):
            for value in values:
                changes.append(lambda x, key=key, value=value: x["native_melee_states"][0]["input"].update({key: value}))
        for key, values in (("id", (0, 1, 6, 7, True)), ("kind", (-1, 7, True, .5)),
                            ("animation_time", (-1, math.nan, math.inf, True, 1e100)),
                            ("contact_committed", (0, 2, None)), ("weapon_base", (None, "Content:oblivion.esm:000400")),
                            ("animation_group", ("", "bad\0name", None)),
                            ("playback_speed", (0, -1, math.nan, math.inf, True, 1e100))):
            for value in values:
                changes.append(lambda x, key=key, value=value: x["native_melee_states"][0]["strike"].update({key: value}))
        for index, change in enumerate(changes):
            with self.subTest(change=index):
                broken = copy.deepcopy(state); change(broken)
                with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(broken)
        payload = state_io.encode_payload(state)
        legacy = copy.deepcopy(state); legacy["schema_version"] = 20; legacy["native_melee_states"] = []
        start = len(state_io.encode_payload(legacy))
        for end in range(start, len(payload)):
            with self.subTest(cut=end), self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(payload[:end])
        offset = start + 8 + len(state["native_melee_states"][0]["actor"].encode())
        for index in (offset+4, offset+5, offset+7, len(payload)-1):
            broken = bytearray(payload); broken[index] = 2
            with self.subTest(boolean=index), self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(broken)
        duplicate = bytearray(payload); struct.pack_into("<I", duplicate, start, 2); duplicate += payload[start+4:]
        with self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(duplicate)

    def test_knockback_v30_wire_migration_and_rejection(self):
        state = self.melee_state()
        state_io._upgrade_melee_phases(state)
        state_io._upgrade_melee_timing(state)
        state_io._upgrade_melee_ai(state)
        state_io._upgrade_actor_draw(state)
        state["schema_version"] = 29
        old = state_io.encode_payload(state)
        state["schema_version"] = 30
        expected = bytearray(old)
        struct.pack_into("<I", expected, len(state_io.MAGIC), 30)
        expected += bytes(4)
        self.assertEqual(state_io.encode_payload(state), expected)
        self.assertNotIn("native_actor_knockback", state_io.decode_payload(old))
        actor = state["native_actor_values"][0]["actor"]
        pulse = {"actor": actor, "acceleration": [-0., -2., 3.], "remaining": .125}
        state["native_actor_knockback"] = [pulse]
        payload = state_io.encode_payload(state)
        expected = expected[:-4] + struct.pack("<II", 1, len(actor.encode())) + actor.encode() + struct.pack("<ffff", -0., -2., 3., .125)
        self.assertEqual(payload, expected)
        restored = state_io.decode_payload(payload)
        self.assertEqual(restored["native_actor_knockback"], [pulse])
        self.assertEqual(math.copysign(1., restored["native_actor_knockback"][0]["acceleration"][0]), -1.)
        mutations = [lambda x: x.update(schema_version=29),
            lambda x: x["native_actor_knockback"].append(copy.deepcopy(pulse)),
            lambda x: x["native_actor_knockback"][0].update(actor="null"),
            lambda x: x["native_actor_knockback"][0].update(acceleration=[1, 2]),
            lambda x: x["native_actor_knockback"][0].update(acceleration=[1, float("inf"), 3])]
        for value in (-1., float("nan"), float("inf"), True, None):
            mutations.append(lambda x, v=value: x["native_actor_knockback"][0].update(remaining=v))
        for index, mutate in enumerate(mutations):
            bad = copy.deepcopy(state); mutate(bad)
            with self.subTest(index=index), self.assertRaises(state_io.RuntimeStateError):
                state_io.encode_payload(bad)
        with self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(payload[:-1])

    def ragdoll_state(self):
        state = self.melee_state()
        state_io._upgrade_melee_phases(state)
        state_io._upgrade_melee_timing(state)
        state_io._upgrade_melee_ai(state)
        state_io._upgrade_actor_draw(state)
        state["schema_version"] = 31
        owner = state["native_actor_values"][0]
        body = {"record": 12, "node_record": 8, "rotation": [1., 0., 0., 0., 1., 0., 0., 0., 1.],
                "position": [-0., -2., 3.], "linear_velocity": [1., 2., 3.], "angular_velocity": [4., 5., 6.]}
        state["native_actor_ragdolls"] = [{"actor": owner["actor"], "base": owner["base"],
            "model": "meshes/characters/_male/skeleton.nif", "asset_hash": "00112233445566778899aabbccddeeff",
            "bodies": [body]}]
        return state

    def test_ragdoll_v31_independent_wire_and_migration(self):
        state = self.ragdoll_state()
        old = copy.deepcopy(state)
        old["schema_version"] = 30
        del old["native_actor_ragdolls"]
        legacy = state_io.encode_payload(old)
        self.assertNotIn("native_actor_ragdolls", state_io.decode_payload(legacy))
        expected = bytearray(legacy)
        struct.pack_into("<I", expected, len(state_io.MAGIC), 31)
        expected += struct.pack("<I", 1)
        entry = state["native_actor_ragdolls"][0]
        for field in ("actor", "base", "model", "asset_hash"):
            text = entry[field].encode()
            expected += struct.pack("<I", len(text)) + text
        expected += struct.pack("<III18f", 1, 12, 8, 1, 0, 0, 0, 1, 0, 0, 0, 1, -0., -2, 3, 1, 2, 3, 4, 5, 6)
        payload = state_io.encode_payload(state)
        self.assertEqual(payload, expected)
        restored = state_io.decode_payload(payload)
        self.assertEqual(restored["native_actor_ragdolls"], state["native_actor_ragdolls"])
        self.assertEqual(math.copysign(1., restored["native_actor_ragdolls"][0]["bodies"][0]["position"][0]), -1.)
        for size in range(len(legacy), len(payload)):
            with self.subTest(size=size), self.assertRaises(state_io.RuntimeStateError):
                state_io.decode_payload(payload[:size])
        state_io._upgrade_actor_knockback(old)
        self.assertEqual(old["native_actor_ragdolls"], [])

    def test_ragdoll_v31_rejects_invalid_owner_asset_and_geometry(self):
        state = self.ragdoll_state()
        def pose(s): return s["native_actor_ragdolls"][0]
        def body(s): return pose(s)["bodies"][0]
        mutations = [lambda s: s.update(schema_version=30),
            lambda s: s["native_actor_ragdolls"].append(copy.deepcopy(pose(s))),
            lambda s: pose(s).update(actor="null"), lambda s: pose(s).update(base="null"),
            lambda s: pose(s).update(bodies=[]),
            lambda s: pose(s)["bodies"].append(copy.deepcopy(body(s))),
            lambda s: body(s).update(record=-1), lambda s: body(s).update(node_record=True),
            lambda s: body(s).update(rotation=[-1., 0., 0., 0., 1., 0., 0., 0., 1.]),
            lambda s: body(s).update(rotation=[1., .5, 0., 0., 1., 0., 0., 0., 1.]),
            lambda s: body(s).update(position=[0., 1.])]
        for model in ("", "../skeleton.nif", "/skeleton.nif", "Meshes/skeleton.nif", "meshes\\skeleton.nif", "meshes//skeleton.nif"):
            mutations.append(lambda s, m=model: pose(s).update(model=m))
        for digest in ("", "invalid", "00112233445566778899AABBCCDDEEFF"):
            mutations.append(lambda s, h=digest: pose(s).update(asset_hash=h))
        for field, size in [("rotation", 9), ("position", 3), ("linear_velocity", 3), ("angular_velocity", 3)]:
            for value in (float("inf"), float("nan"), True, None):
                mutations.append(lambda s, f=field, n=size, v=value: body(s).update({f: [v] + [0.] * (n-1)}))
        for index, mutate in enumerate(mutations):
            bad = copy.deepcopy(state)
            mutate(bad)
            with self.subTest(index=index), self.assertRaises(state_io.RuntimeStateError):
                state_io.encode_payload(bad)
        bad = copy.deepcopy(state)
        bad["schema_version"] = 30
        with self.assertRaises(state_io.RuntimeStateError):
            state_io._upgrade_actor_knockback(bad)

    def test_power_v49_phase_wire_legacy_promotion_and_rejection(self):
        old = self.melee_state()
        state_io._upgrade_melee_phases(old)
        state_io._upgrade_melee_timing(old)
        state_io._upgrade_melee_ai(old)
        state_io._upgrade_actor_draw(old)
        old["schema_version"] = 48
        strike = old["native_melee_states"][0]["strike"]
        strike["kind"] = 2
        old_payload = state_io.encode_payload(old)
        promoted = copy.deepcopy(old)
        state_io._upgrade_power_melee_phases(promoted)
        promoted["schema_version"] = 49
        entry = promoted["native_melee_states"][0]["strike"]
        self.assertIsNone(entry["power_phase"])
        self.assertEqual(promoted["physical_actions"], old["physical_actions"])
        self.assertEqual(promoted["physical_action_owners"], old["physical_action_owners"])
        null_payload = state_io.encode_payload(promoted)
        self.assertEqual(len(null_payload), len(old_payload) + 1)
        self.assertEqual(state_io.decode_payload(null_payload)["native_melee_states"], promoted["native_melee_states"])
        wires = []
        for phase in range(3):
            entry["power_phase"] = phase
            payload = state_io.encode_payload(promoted)
            self.assertEqual(state_io.decode_payload(payload)["native_melee_states"], promoted["native_melee_states"])
            wires.append(payload)
        differences = [i for i, (a, b) in enumerate(zip(wires[0], wires[1])) if a != b]
        self.assertEqual(len(differences), 1)
        phase_offset = differences[0]
        self.assertEqual(wires[0][phase_offset - 1:phase_offset + 1], b"\x01\x00")
        expected = bytearray(old_payload)
        struct.pack_into("<I", expected, len(state_io.MAGIC), 49)
        expected[phase_offset - 1:phase_offset - 1] = b"\x00"
        self.assertEqual(null_payload, expected)
        for offset, value in ((phase_offset - 1, 2), (phase_offset, 3), (phase_offset, 255)):
            bad = bytearray(wires[0]); bad[offset] = value
            with self.subTest(offset=offset, value=value), self.assertRaises(state_io.RuntimeStateError):
                state_io.decode_payload(bytes(bad))
        for value in (-1, 3, True, 1., "1"):
            bad = copy.deepcopy(promoted); bad["native_melee_states"][0]["strike"]["power_phase"] = value
            with self.subTest(value=value), self.assertRaises(state_io.RuntimeStateError):
                state_io.encode_payload(bad)
        for changes in ({"kind": 0}, {"ordinary_phase": 1}):
            bad = copy.deepcopy(promoted); bad["native_melee_states"][0]["strike"].update(changes)
            with self.subTest(changes=changes), self.assertRaises(state_io.RuntimeStateError):
                state_io.encode_payload(bad)
        bad = copy.deepcopy(promoted); bad["schema_version"] = 48
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(bad)
        with self.assertRaises(state_io.RuntimeStateError): state_io._upgrade_power_melee_phases(bad)
        del promoted["native_melee_states"][0]["strike"]["power_phase"]
        state_io._upgrade_power_melee_phases(promoted)
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(promoted)
        self.assertEqual(state_io.encode_payload(old), old_payload)

    def test_animation_v23_exact_wire_and_independent_clock_lifetime(self):
        state = self.melee_state()
        state_io._upgrade_melee_phases(state)
        state["schema_version"] = 22
        old = state_io.encode_payload(state)
        actor = state["native_actor_values"][0]["actor"]
        state_io._upgrade_melee_timing(state)
        state["schema_version"] = 23
        state["native_animation_clocks"] = [{"actor": actor, "clock": 1000.25}]
        timing = {"easing": True, "offset": None, "ease_start": None, "last_input": None,
                  "ease_end": .125, "weighted_time": 0., "output_time": 0.}
        state["native_melee_states"][0]["strike"]["sequence_timing"] = timing
        expected = bytearray(old)
        struct.pack_into("<I", expected, len(state_io.MAGIC), 23)
        expected += bytes([1, 1, 0, 0, 0]) + struct.pack("<fff", .125, 0, 0)
        expected += struct.pack("<II", 1, len(actor.encode())) + actor.encode() + struct.pack("<f", 1000.25)
        payload = state_io.encode_payload(state)
        self.assertEqual(payload, expected)
        decoded = state_io.decode_payload(payload)
        self.assertEqual(decoded["native_animation_clocks"], state["native_animation_clocks"])
        self.assertEqual(decoded["native_melee_states"], state["native_melee_states"])
        timing.update(offset=-1000.25, ease_start=1000.25, last_input=.25, weighted_time=.25, output_time=.25)
        self.assertEqual(state_io.decode_payload(state_io.encode_payload(state))["native_melee_states"], state["native_melee_states"])
        state["native_melee_states"] = []
        state["physical_actions"]["pending"] = []
        state["physical_action_owners"] = []
        state["native_actor_life"][0]["phase"] = 1
        state["native_combat_engagements"] = []
        self.assertEqual(state_io.decode_payload(state_io.encode_payload(state))["native_animation_clocks"], state["native_animation_clocks"])
        migrated = state_io.decode_payload(old)
        state_io._upgrade_melee_timing(migrated)
        state_io._upgrade_melee_ai(migrated)
        state_io._upgrade_power_melee_phases(migrated)
        state_io._upgrade_melee_reactions(migrated)
        state_io._upgrade_melee_retirement(migrated)
        state_io._upgrade_melee_pose_snapshots(migrated)
        state_io._upgrade_first_person_melee(migrated)
        state_io._upgrade_passive_melee(migrated)
        state_io._upgrade_held_blocks(migrated)
        state_io._upgrade_melee_input_release(migrated)
        migrated["schema_version"] = state_io.CURRENT_VERSION
        migrated = state_io.decode_payload(state_io.encode_payload(migrated))
        self.assertEqual(migrated["schema_version"], state_io.CURRENT_VERSION)
        self.assertEqual(migrated["native_animation_clocks"], [])
        self.assertIsNone(migrated["native_melee_states"][0]["strike"]["sequence_timing"])

    def test_animation_v23_rejects_bad_clocks_timing_and_bounded_wire_mutations(self):
        state = self.melee_state()
        state_io._upgrade_melee_phases(state)
        state_io._upgrade_melee_timing(state)
        state["schema_version"] = 23
        actor = state["native_actor_values"][0]["actor"]
        state["native_animation_clocks"] = [{"actor": actor, "clock": 0.}]
        state["native_melee_states"][0]["strike"]["sequence_timing"] = {
            "easing": True, "offset": None, "ease_start": None, "last_input": None,
            "ease_end": .125, "weighted_time": 0., "output_time": 0.}
        mutations = [lambda x: x["native_animation_clocks"].clear(),
            lambda x: x["native_animation_clocks"].append(copy.deepcopy(x["native_animation_clocks"][0])),
            lambda x: x["native_animation_clocks"][0].update(actor="null"),
            lambda x: x["native_animation_clocks"][0].update(actor="dynamic:missing:0000000000000001"),
            lambda x: x["native_melee_states"][0]["strike"]["sequence_timing"].update(offset=0),
            lambda x: x["native_melee_states"][0]["strike"]["sequence_timing"].update(easing=1)]
        for value in [-1., float("nan"), float("inf"), float("-inf"), True, 1e40]:
            mutations.append(lambda x, v=value: x["native_animation_clocks"][0].update(clock=v))
        for key in ["offset", "ease_start", "last_input", "ease_end", "weighted_time", "output_time"]:
            for value in [float("nan"), float("inf"), True, 1e40]:
                mutations.append(lambda x, k=key, v=value: x["native_melee_states"][0]["strike"]["sequence_timing"].update({k:v}))
        for i, mutate in enumerate(mutations):
            bad = copy.deepcopy(state); mutate(bad)
            with self.subTest(mutation=i), self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(bad)
        payload = state_io.encode_payload(state)
        for cut in range(1, 40):
            with self.subTest(cut=cut), self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(payload[:-cut])
        tail = 4 + 4 + len(actor.encode()) + 4
        start = len(payload)-tail
        duplicate = bytearray(payload); struct.pack_into("<I", duplicate, start, 2)
        duplicate += payload[start+4:]
        with self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(duplicate)
        overflow = bytearray(payload); struct.pack_into("<I", overflow, start, 0xffffffff)
        with self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(overflow)

    def test_condition24_native_bits_legacy_limits_and_invalid_metadata(self):
        for bits in [0, 0x80000000, 1, 0x33800000, 0x3eaaaaab, 0x42c7ffff, 0x43000000, 0x7f7fffff]:
            value = struct.unpack("<f", struct.pack("<I", bits))[0]
            state = make_state()
            state["ai_rng_state"] = 1
            state["schema_version"] = 24
            state["player"]["inventory"][0]["condition"] = value
            payload = state_io.encode_payload(state)
            restored = state_io.decode_payload(payload)
            result = restored["player"]["inventory"][0]["condition"]
            self.assertEqual(struct.unpack("<I", struct.pack("<f", result))[0], bits)
            self.assertEqual(state_io.encode_payload(restored), payload)
            if bits not in [0, 0x43000000]:
                state["schema_version"] = 23
                with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        state = make_state()
        state["ai_rng_state"] = 1
        state["schema_version"] = 23
        state["player"]["inventory"][0]["condition"] = 2147483647
        payload = state_io.encode_payload(state)
        self.assertEqual(state_io.encode_payload(state_io.decode_payload(payload)), payload)
        state["schema_version"] = 24
        self.assertEqual(state_io.decode_payload(state_io.encode_payload(state))["player"]["inventory"][0]["condition"], 2147483648.)
        for bad in [-.5, -2., float("nan"), float("inf"), True, 1e40]:
            state["player"]["inventory"][0]["condition"] = bad
            with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)

    def test_native_process_knocked25_signed_wire_and_legacy_unknown(self):
        state = make_state()
        state["schema_version"] = 24
        state["ai_rng_state"] = 1
        actor = {"actor": state["player"]["reference"], "base": "content:oblivion.esm:000007",
                 "owner": 0, "process": 1, "values": [[0.0, None, None, None] for _ in range(72)]}
        state["native_actor_values"] = [actor]
        legacy = state_io.encode_payload(state)
        restored = state_io.decode_payload(legacy)
        self.assertNotIn("process_knocked_state", restored["native_actor_values"][0])
        self.assertEqual(state_io.encode_payload(restored), legacy)
        state["schema_version"] = 25
        unknown = state_io.encode_payload(state)
        self.assertIsNone(state_io.decode_payload(unknown)["native_actor_values"][0]["process_knocked_state"])
        for raw in range(-128, 128):
            actor["process_knocked_state"] = raw
            payload = state_io.encode_payload(state)
            decoded = state_io.decode_payload(payload)
            self.assertEqual(decoded["native_actor_values"][0]["process_knocked_state"], raw)
            self.assertEqual(state_io.encode_payload(decoded), payload)
            marker = next(i for i, (a, b) in enumerate(zip(unknown, payload)) if a != b)
            self.assertEqual(payload, unknown[:marker] + b"\x01" + struct.pack("<b", raw) + unknown[marker+1:])
            corrupt = bytearray(payload)
            corrupt[marker] = 2
            with self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(corrupt)
        for bad in [-129, 128, 0.0, True, False, "1"]:
            actor["process_knocked_state"] = bad
            with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        actor["process_knocked_state"] = 0
        actor["process"] = 0
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        actor["process"] = 1
        state["schema_version"] = 24
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)

    def test_native_process_action26_signed_wire_and_legacy_unknown(self):
        state = make_state()
        state["schema_version"] = 25
        state["ai_rng_state"] = 1
        actor = {"actor": state["player"]["reference"], "base": "content:oblivion.esm:000007",
                 "owner": 0, "process": 1, "values": [[0.0, None, None, None] for _ in range(72)]}
        state["native_actor_values"] = [actor]
        legacy = state_io.encode_payload(state)
        restored = state_io.decode_payload(legacy)
        self.assertNotIn("process_action", restored["native_actor_values"][0])
        self.assertEqual(state_io.encode_payload(restored), legacy)
        state["schema_version"] = 26
        unknown = state_io.encode_payload(state)
        self.assertIsNone(state_io.decode_payload(unknown)["native_actor_values"][0]["process_action"])
        for raw in range(-32768, 32768):
            actor["process_action"] = raw
            payload = state_io.encode_payload(state)
            decoded = state_io.decode_payload(payload)
            self.assertEqual(decoded["native_actor_values"][0]["process_action"], raw)
            self.assertEqual(state_io.encode_payload(decoded), payload)
            marker = next(i for i, (a, b) in enumerate(zip(unknown, payload)) if a != b)
            self.assertEqual(payload, unknown[:marker] + b"\x01" + struct.pack("<h", raw) + unknown[marker+1:])
        corrupt = bytearray(payload)
        corrupt[marker] = 2
        with self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(corrupt)
        for bad in [-32769, 32768, 6.0, True, False, "6"]:
            actor["process_action"] = bad
            with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        actor["process_action"] = -1
        actor["process"] = 0
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        actor["process"] = 1
        state["schema_version"] = 25
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)

    def test_combat_random27_unsigned_seed_wire_and_legacy_migration(self):
        for seed in (0, 1, 0x7fffffff, 0x80000000, 0xffffffff):
            state = make_m14_state()
            state["schema_version"] = 27
            state["combat_rng_state"] = seed
            payload = state_io.encode_payload(state)
            self.assertEqual(payload[-4:], struct.pack("<I", seed))
            loaded = state_io.decode_payload(payload)
            self.assertEqual(loaded["combat_rng_state"], seed)
            self.assertEqual(loaded["ai_rng_state"], state["ai_rng_state"])
            self.assertEqual(state_io.encode_payload(loaded), payload)
            with self.assertRaises(state_io.RuntimeStateError):
                state_io.decode_payload(payload[:-1])
            state["schema_version"] = 26
            if seed == 1:
                old = state_io.decode_payload(state_io.encode_payload(state))
                self.assertNotIn("combat_rng_state", old)
            else:
                with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        for bad in (-1, 1 << 32, 1.0, True, "1", None):
            state = make_state()
            state["schema_version"] = 27
            state["combat_rng_state"] = bad
            with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)

    def test_melee_ai28_exact_wire_validation_and_legacy_migration(self):
        state = self.melee_state()
        state_io._upgrade_melee_phases(state)
        state_io._upgrade_melee_timing(state)
        state_io._upgrade_melee_ai(state)
        state["schema_version"] = 28
        entry = state["native_melee_states"][0]
        entry["strike"] = None
        target = state["player"]["reference"]
        style = "content:oblivion.esm:000600"
        entry["ai_intent"] = {"target": target, "style": style}
        payload = state_io.encode_payload(state)
        decoded = state_io.decode_payload(payload)
        self.assertEqual(decoded["native_melee_states"], state["native_melee_states"])
        self.assertEqual(state_io.encode_payload(decoded), payload)
        old = copy.deepcopy(state)
        old["schema_version"] = 27
        del old["native_melee_states"][0]["ai_intent"]
        prefix = bytearray(state_io.encode_payload(old))
        struct.pack_into("<I", prefix, len(state_io.MAGIC), 28)
        tail = b"\x01" + struct.pack("<I", len(target)) + target.encode() + struct.pack("<I", len(style)) + style.encode()
        self.assertEqual(payload, bytes(prefix[:-8]) + tail + bytes(prefix[-8:]))
        offset = len(prefix) - 8
        bad = bytearray(payload); bad[offset] = 2
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.decode_payload(bytes(bad))
        for cut in range(1, len(tail) + 9):
            with self.assertRaises(state_io.RuntimeStateError):
                state_io.decode_payload(payload[:-cut])
        for changes in [
                lambda x: x["native_melee_states"][0]["ai_intent"].update(target=entry["actor"]),
                lambda x: x["native_melee_states"][0]["ai_intent"].update(target="content:missing.esm:000001"),
                lambda x: x["native_melee_states"][0]["ai_intent"].update(style="missing"),
                lambda x: x["native_melee_states"][0]["ai_intent"].update(extra=1),
                lambda x: x["native_melee_states"][0].update(ai_intent=False),
                lambda x: x.update(native_combat_engagements=[]),
                lambda x: x.update(schema_version=27),
                lambda x: x["native_melee_states"][0].update(actor=target)]:
            invalid = copy.deepcopy(state); changes(invalid)
            with self.assertRaises(state_io.RuntimeStateError):
                state_io.encode_payload(invalid)
        downgrade = copy.deepcopy(state); downgrade["schema_version"] = 27
        default_style = copy.deepcopy(state)
        default_style["native_melee_states"][0]["ai_intent"]["style"] = "null"
        default_decoded = state_io.decode_payload(state_io.encode_payload(default_style))
        self.assertEqual(default_decoded["native_melee_states"], default_style["native_melee_states"])
        with self.assertRaises(state_io.RuntimeStateError):
            state_io._upgrade_melee_ai(downgrade)
        for version in range(21, 28):
            legacy = copy.deepcopy(old); legacy["schema_version"] = version
            restored = state_io.decode_payload(state_io.encode_payload(legacy))
            self.assertNotIn("ai_intent", restored["native_melee_states"][0])
            state_io._upgrade_melee_ai(restored)
            self.assertIsNone(restored["native_melee_states"][0]["ai_intent"])

    def draw_state(self):
        state = self.engagement_state()
        state["schema_version"] = 28
        state["native_combat_engagements"] = []
        state["references"][0]["custom_state"] = {"boundary": "native-draw-wire-boundary"}
        return state_io.decode_payload(state_io.encode_payload(state))

    def test_actor_draw29_exact_nullable_wire_and_corrupt_presence_enum(self):
        legacy = self.draw_state()
        old = state_io.encode_payload(legacy)
        marker = b"native-draw-wire-boundary"
        boundary = old.index(marker) + len(marker)
        for draw in (None, 0, 1, 2):
            with self.subTest(draw=draw):
                state = copy.deepcopy(legacy)
                state["schema_version"] = 29
                state["references"][0]["actor_draw_state"] = draw
                expected = bytearray(old)
                struct.pack_into("<I", expected, len(state_io.MAGIC), 29)
                expected[boundary:boundary] = bytes([0]) if draw is None else bytes([1, draw])
                payload = state_io.encode_payload(state)
                self.assertEqual(payload, bytes(expected))
                restored = state_io.decode_payload(payload)
                self.assertEqual(restored, state)
                invalid = bytearray(payload); invalid[boundary] = 2
                with self.assertRaises(state_io.RuntimeStateError):state_io.decode_payload(bytes(invalid))
                if draw is not None:
                    invalid = bytearray(payload); invalid[boundary + 1] = 255
                    with self.assertRaises(state_io.RuntimeStateError):state_io.decode_payload(bytes(invalid))
                    with self.assertRaises(state_io.RuntimeStateError):state_io.decode_payload(payload[:boundary + 1])

    def test_actor_draw29_strict_types_native_ownership_and_legacy_label_rejection(self):
        state = self.draw_state(); state["schema_version"] = 29
        state["references"][0]["actor_draw_state"] = 1
        state_io.encode_payload(state)
        for draw in (-1, 3, 255, 0.0, 1.0, False, True, "1", [], {}):
            bad = copy.deepcopy(state); bad["references"][0]["actor_draw_state"] = draw
            with self.subTest(draw=draw), self.assertRaises(state_io.RuntimeStateError):state_io.encode_payload(bad)
        for mutate in (lambda x:x.update(schema_version=28), lambda x:x.update(native_actor_values=[]),
                       lambda x:x.update(native_actor_life=[]),
                       lambda x:x["native_actor_life"][0].update(base="content:actors.esm:000003"),
                       lambda x:x["references"].append(dict(x["references"][0],key="content:actors.esm:000003")),
                       lambda x:x["references"][0].update(key=x["player"]["reference"])):
            bad = copy.deepcopy(state); mutate(bad)
            with self.assertRaises(state_io.RuntimeStateError):state_io.encode_payload(bad)
        mislabeled = copy.deepcopy(state); mislabeled["schema_version"] = 28
        with self.assertRaises(state_io.RuntimeStateError):state_io._upgrade_actor_draw(mislabeled)

    def test_actor_draw_legacy_versions_have_no_fabricated_draw_intent(self):
        for version in range(1, 29):
            state = make_state(); state["schema_version"] = version; state["ai_rng_state"] = 1
            state["player"]["inventory"] = []
            if version < 3:
                for key in ("name", "race", "class", "birthsign", "female", "character_generation_flags"):
                    state["player"].pop(key)
            if version < 2:
                state.pop("script_event_sequence"); state.pop("script_instances"); state.pop("quests")
            state["references"] = [{"key":"content:oblivion.esm:000100", "base":"content:oblivion.esm:000200",
                "cell":state["player"]["cell"], "position":[0.0]*6, "enabled":True,"deleted":False,
                "inventory":[],"custom_state":{},"owner":None,"lock_level":0}]
            loaded = state_io.decode_payload(state_io.encode_payload(state))
            self.assertNotIn("actor_draw_state", loaded["references"][0])
            state_io._upgrade_actor_draw(loaded)
            self.assertIsNone(loaded["references"][0]["actor_draw_state"])
            state["references"][0]["actor_draw_state"] = 0
            with self.assertRaises(state_io.RuntimeStateError):state_io.encode_payload(state)


    def test_ragdoll_v32_packed_wire_and_legacy_absence(self):
        old = self.ragdoll_state()
        legacy = state_io.encode_payload(old)
        state = copy.deepcopy(old); state["schema_version"] = 32
        native = {"linear": [66.83216857910156, -133.66433715820312, 200.41783142089844, -0.],
                  "angular": [26.377605438232422, -52.755210876464844, 79.13282012939453, .2110208421945572]}
        state["native_actor_ragdolls"][0]["bodies"][0]["native_packed_velocity"] = native
        expected = bytearray(legacy); struct.pack_into("<I", expected, len(state_io.MAGIC), 32)
        expected += struct.pack("<B8f", 1, *native["linear"], *native["angular"])
        self.assertEqual(state_io.encode_payload(state), expected)
        decoded = state_io.decode_payload(expected)
        self.assertEqual(decoded["native_actor_ragdolls"], state["native_actor_ragdolls"])
        self.assertEqual(math.copysign(1., decoded["native_actor_ragdolls"][0]["bodies"][0]["native_packed_velocity"]["linear"][3]), -1.)
        self.assertNotIn("native_packed_velocity", state_io.decode_payload(legacy)["native_actor_ragdolls"][0]["bodies"][0])
        old["schema_version"] = 32; expected = bytearray(legacy)
        struct.pack_into("<I", expected, len(state_io.MAGIC), 32); expected += b"\x00"
        self.assertEqual(state_io.encode_payload(old), expected)
        self.assertNotIn("native_packed_velocity", state_io.decode_payload(expected)["native_actor_ragdolls"][0]["bodies"][0])

    def test_ragdoll_v32_packed_rejects_version_presence_and_payload(self):
        state = self.ragdoll_state(); state["schema_version"] = 32
        body = state["native_actor_ragdolls"][0]["bodies"][0]
        body["native_packed_velocity"] = {"linear": [1., 2., 3., -0.], "angular": [4., 5., 6., 8.]}
        payload = state_io.encode_payload(state)
        for cut in range(len(payload) - 33, len(payload)):
            with self.subTest(cut=cut), self.assertRaises(state_io.RuntimeStateError):
                state_io.decode_payload(payload[:cut])
        malformed = bytearray(payload); malformed[-33] = 2
        with self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(malformed)
        invalid = copy.deepcopy(state); invalid["schema_version"] = 31
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(invalid)
        invalid = copy.deepcopy(state); invalid["native_actor_ragdolls"][0]["bodies"][0]["native_packed_velocity"]["angular"][3] = float("nan")
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(invalid)
        extra = copy.deepcopy(body); extra["record"] = 13; extra["node_record"] = 9
        del extra["native_packed_velocity"]; state["native_actor_ragdolls"][0]["bodies"].append(extra)
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)

    def motion_ragdoll_state(self):
        state = self.ragdoll_state(); state["schema_version"] = 33
        body = state["native_actor_ragdolls"][0]["bodies"][0]
        body["native_packed_velocity"] = {"linear": [1., 2., 3., -0.], "angular": [4., 5., 6., 8.]}
        body["native_motion"] = 6
        return state

    def test_ragdoll_v33_motion_wire_and_legacy_absence(self):
        state = self.motion_ragdoll_state()
        old = copy.deepcopy(state); old["schema_version"] = 32
        del old["native_actor_ragdolls"][0]["bodies"][0]["native_motion"]
        legacy = state_io.encode_payload(old)
        expected = bytearray(legacy); struct.pack_into("<I", expected, len(state_io.MAGIC), 33)
        expected += b"\x01\x06"
        self.assertEqual(state_io.encode_payload(state), expected)
        self.assertEqual(state_io.decode_payload(expected)["native_actor_ragdolls"], state["native_actor_ragdolls"])
        self.assertNotIn("native_motion", state_io.decode_payload(legacy)["native_actor_ragdolls"][0]["bodies"][0])
        old["schema_version"] = 33; expected.pop(); expected[-1] = 0
        self.assertEqual(state_io.encode_payload(old), expected)
        self.assertNotIn("native_motion", state_io.decode_payload(expected)["native_actor_ragdolls"][0]["bodies"][0])
        state["native_actor_ragdolls"][0]["bodies"][0]["native_motion"] = 1
        expected[-1] = 1; expected += b"\x01"
        self.assertEqual(state_io.encode_payload(state), expected)

    def test_ragdoll_v33_motion_rejects_version_presence_and_payload(self):
        state = self.motion_ragdoll_state(); payload = state_io.encode_payload(state)
        for cut in range(len(payload) - 2, len(payload)):
            with self.subTest(cut=cut), self.assertRaises(state_io.RuntimeStateError):
                state_io.decode_payload(payload[:cut])
        malformed = bytearray(payload); malformed[-2] = 2
        with self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(malformed)
        malformed = bytearray(payload); malformed[-1] = 2
        with self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(malformed)
        for value in (0, 2, 255, True, "6"):
            invalid = copy.deepcopy(state); invalid["native_actor_ragdolls"][0]["bodies"][0]["native_motion"] = value
            with self.subTest(value=value), self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(invalid)
        invalid = copy.deepcopy(state); invalid["schema_version"] = 32
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(invalid)
        invalid = copy.deepcopy(state); del invalid["native_actor_ragdolls"][0]["bodies"][0]["native_packed_velocity"]
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(invalid)
        body = copy.deepcopy(state["native_actor_ragdolls"][0]["bodies"][0]); body["record"] = 13; body["node_record"] = 9
        del body["native_motion"]; state["native_actor_ragdolls"][0]["bodies"].append(body)
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)

    def blend_ragdoll_state(self):
        state = self.motion_ragdoll_state(); state["schema_version"] = 34
        state["native_actor_ragdolls"][0]["native_blends"] = [{"body_record": 12,
            "collision_flags": 0xf123, "requested_motion": 0xffffffff, "hierarchy_gain": -0., "velocity_gain": -2.}]
        return state

    def test_ragdoll_v34_blend_wire_and_legacy_absence(self):
        state = self.blend_ragdoll_state(); old = copy.deepcopy(state); old["schema_version"] = 33
        del old["native_actor_ragdolls"][0]["native_blends"]
        legacy = state_io.encode_payload(old); prefix = bytearray(legacy)
        struct.pack_into("<I", prefix, len(state_io.MAGIC), 34)
        suffix = bytes([1,1,0,0,0,12,0,0,0,0x23,0xf1,0xff,0xff,0xff,0xff,0,0,0,0x80,0,0,0,0xc0])
        payload = state_io.encode_payload(state); self.assertEqual(payload, prefix + suffix)
        decoded = state_io.decode_payload(payload)
        self.assertEqual(decoded["native_actor_ragdolls"], state["native_actor_ragdolls"])
        self.assertEqual(struct.pack("<f", decoded["native_actor_ragdolls"][0]["native_blends"][0]["hierarchy_gain"]), b"\x00\x00\x00\x80")
        self.assertEqual(state_io.encode_payload(decoded), payload)
        self.assertNotIn("native_blends", state_io.decode_payload(legacy)["native_actor_ragdolls"][0])
        old["schema_version"] = 34; self.assertEqual(state_io.encode_payload(old), prefix + b"\x00")
        old["native_actor_ragdolls"][0]["native_blends"] = []
        self.assertEqual(state_io.encode_payload(old), prefix + b"\x01\x00\x00\x00\x00")
        self.assertEqual(state_io.decode_payload(state_io.encode_payload(old))["native_actor_ragdolls"][0]["native_blends"], [])
        extra = copy.deepcopy(state["native_actor_ragdolls"][0]["bodies"][0]); extra["record"] = 24; extra["node_record"] = 16
        state["native_actor_ragdolls"][0]["bodies"].append(extra)
        state_io.encode_payload(state)  # complete targets need not cover every body

    def test_ragdoll_v34_blend_rejects_version_presence_and_payload(self):
        state = self.blend_ragdoll_state(); payload = state_io.encode_payload(state)
        for cut in range(len(payload) - 23, len(payload)):
            with self.subTest(cut=cut), self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(payload[:cut])
        for offset in (-23, -22):
            bad = bytearray(payload); bad[offset] = 2
            with self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(bad)
        invalid = copy.deepcopy(state); invalid["schema_version"] = 33
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(invalid)
        for field in ("native_motion", "native_packed_velocity"):
            invalid = copy.deepcopy(state); del invalid["native_actor_ragdolls"][0]["bodies"][0][field]
            with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(invalid)
        for field, values in (("body_record", (13, -1, True, "12")),
                              ("collision_flags", (-1, 65536, True, "8")),
                              ("requested_motion", (-1, 0x100000000, True, "1")),
                              ("hierarchy_gain", (math.nan, math.inf, True, "0")),
                              ("velocity_gain", (math.nan, -math.inf, True, "0"))):
            for value in values:
                invalid = copy.deepcopy(state); invalid["native_actor_ragdolls"][0]["native_blends"][0][field] = value
                with self.subTest(field=field,value=value), self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(invalid)
        for value in (None, {}, [None], [{"body_record":12}], state["native_actor_ragdolls"][0]["native_blends"] * 2):
            invalid = copy.deepcopy(state); invalid["native_actor_ragdolls"][0]["native_blends"] = value
            with self.subTest(value=value), self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(invalid)
        pose = state["native_actor_ragdolls"][0]; extra = copy.deepcopy(pose["bodies"][0]); extra["record"] = 24; extra["node_record"] = 16
        pose["bodies"].append(extra); extra = copy.deepcopy(pose["native_blends"][0]); extra["body_record"] = 24
        pose["native_blends"].append(extra); state_io.encode_payload(state)
        pose["native_blends"].reverse()
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)

    def controller_ragdoll_state(self):
        state = self.blend_ragdoll_state(); state["schema_version"] = 35
        pose = state["native_actor_ragdolls"][0]; pose["native_blends"] = []
        sentinel = -struct.unpack("<f", bytes.fromhex("ffff7f7f"))[0]
        pose["native_controllers"] = {"blends": [{"record": 78, "attached_node": 8, "target_node": None,
            "state": {"timing": {"flags": 0xffff, "frequency": -1., "phase": -0., "start_key": 1., "stop_key": -1.},
                "clock": {"start_time": sentinel, "previous_time": sentinel, "elapsed": -0.},
                "keys": [{"time": 0., "hierarchy_gain": 1., "velocity_gain": -0.}], "cursor": 0xffffffff,
                "cached_gains": {"hierarchy": -0., "velocity": -2.}, "setup_state": 0xffffffff}}],
            "velocities": [{"attached_node": 8, "target_node": 8, "precedes_blend": False,
                "state": {"timing": {"flags": 0xd, "frequency": 1., "phase": -0., "start_key": 0., "stop_key": 4.},
                    "clock": {"start_time": 10., "previous_time": 11., "elapsed": 1.},
                    "force_vector": [1., 2., 3., -0.], "frame_delta": struct.unpack("<f", struct.pack("<f", .016))[0]}}]}
        return state

    def test_ragdoll_v35_controller_wire_and_legacy_absence(self):
        state = self.controller_ragdoll_state(); old = copy.deepcopy(state); old["schema_version"] = 34
        del old["native_actor_ragdolls"][0]["native_controllers"]
        legacy = state_io.encode_payload(old); prefix = bytearray(legacy)
        struct.pack_into("<I", prefix, len(state_io.MAGIC), 35)
        sentinel = -struct.unpack("<f", bytes.fromhex("ffff7f7f"))[0]
        suffix = struct.pack("<BI", 1, 1) + struct.pack("<IIBH", 78, 8, 0, 0xffff)
        suffix += struct.pack("<7f", -1., -0., 1., -1., sentinel, sentinel, -0.)
        suffix += struct.pack("<I2fII3f", 0xffffffff, -0., -2., 0xffffffff, 1, 0., 1., -0.)
        suffix += struct.pack("<IIBIBH12f", 1, 8, 1, 8, 0, 0xd, 1., -0., 0., 4., 10., 11., 1., 1., 2., 3., -0., .016)
        self.assertEqual(len(suffix), 140)
        payload = state_io.encode_payload(state); self.assertEqual(payload, prefix + suffix)
        decoded = state_io.decode_payload(payload); self.assertEqual(decoded["native_actor_ragdolls"], state["native_actor_ragdolls"])
        self.assertEqual(state_io.encode_payload(decoded), payload)
        controls = decoded["native_actor_ragdolls"][0]["native_controllers"]
        for value in (controls["blends"][0]["state"]["cached_gains"]["hierarchy"], controls["velocities"][0]["state"]["force_vector"][3]):
            self.assertEqual(struct.pack("<f", value), bytes.fromhex("00000080"))
        self.assertNotIn("native_controllers", state_io.decode_payload(legacy)["native_actor_ragdolls"][0])
        old["schema_version"] = 35; self.assertEqual(state_io.encode_payload(old), prefix + bytes([0]))
        old["native_actor_ragdolls"][0]["native_controllers"] = {"blends": [], "velocities": []}
        self.assertEqual(state_io.encode_payload(old), prefix + bytes([1,0,0,0,0,0,0,0,0]))
        self.assertEqual(state_io.decode_payload(state_io.encode_payload(old))["native_actor_ragdolls"][0]["native_controllers"], {"blends": [], "velocities": []})

    def test_ragdoll_v35_controller_rejects_version_identity_timing_and_payload(self):
        state = self.controller_ragdoll_state(); payload = state_io.encode_payload(state); offset = len(payload) - 140
        for cut in range(offset, len(payload)):
            with self.subTest(cut=cut), self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(payload[:cut])
        for marker in (offset, offset+13, offset+84, offset+89):
            bad = bytearray(payload); bad[marker] = 2
            with self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(bad)
        bad = bytearray(payload); bad[offset+1] = 2
        with self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(bad)
        invalid = copy.deepcopy(state); invalid["schema_version"] = 34
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(invalid)
        for field in ("native_blends",):
            invalid = copy.deepcopy(state); del invalid["native_actor_ragdolls"][0][field]
            with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(invalid)
        for field, value in (("record", True), ("record", 0x80000000), ("attached_node", 99), ("target_node", 99)):
            invalid = copy.deepcopy(state); invalid["native_actor_ragdolls"][0]["native_controllers"]["blends"][0][field] = value
            with self.subTest(field=field), self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(invalid)
        for field, value in (("cursor", True), ("cursor", -1), ("setup_state", 0x100000000), ("keys", None)):
            invalid = copy.deepcopy(state); invalid["native_actor_ragdolls"][0]["native_controllers"]["blends"][0]["state"][field] = value
            with self.subTest(field=field), self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(invalid)
        for group, values in (("timing", (("flags", True), ("flags", 65536), ("phase", math.nan))),
                              ("clock", (("elapsed", math.inf),)), ("cached_gains", (("velocity", math.nan),))):
            for field, value in values:
                invalid = copy.deepcopy(state); invalid["native_actor_ragdolls"][0]["native_controllers"]["blends"][0]["state"][group][field] = value
                with self.subTest(field=field), self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(invalid)
        for field, value in (("precedes_blend", 1), ("target_node", 99), ("attached_node", True)):
            invalid = copy.deepcopy(state); invalid["native_actor_ragdolls"][0]["native_controllers"]["velocities"][0][field] = value
            with self.subTest(field=field), self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(invalid)
        for field, value in (("frame_delta", -1.), ("force_vector", [1,2,3]), ("force_vector", [1,2,3,math.nan])):
            invalid = copy.deepcopy(state); invalid["native_actor_ragdolls"][0]["native_controllers"]["velocities"][0]["state"][field] = value
            with self.subTest(field=field), self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(invalid)
        for value in (None, [], {}, {"blends": [], "velocities": [], "unknown": 0}):
            invalid = copy.deepcopy(state); invalid["native_actor_ragdolls"][0]["native_controllers"] = value
            with self.subTest(value=value), self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(invalid)

    def test_getup_terminal_cursor_and_reversed_bounds_roundtrip(self):
        state = self.controller_ragdoll_state()
        blend = state["native_actor_ragdolls"][0]["native_controllers"]["blends"][0]["state"]
        blend["timing"] = {"flags": 0xcd, "frequency": 1., "phase": 0., "start_key": 1., "stop_key": .25}
        blend["keys"] = [{"time": 0., "hierarchy_gain": 0., "velocity_gain": 0.},
                         {"time": .25, "hierarchy_gain": .25, "velocity_gain": .75}]
        blend["cursor"] = 1
        payload = state_io.encode_payload(state)
        restored = state_io.decode_payload(payload)
        self.assertEqual(restored["native_actor_ragdolls"], state["native_actor_ragdolls"])
        self.assertEqual(state_io.encode_payload(restored), payload)
        blend["cursor"] = 2
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)

    def test_native_physical_cache_v36_golden_and_legacy_absence(self):
        old = self.controller_ragdoll_state(); legacy = state_io.encode_payload(old)
        prefix = bytearray(legacy); struct.pack_into("<I", prefix, len(b"OMW4STATE"), 36)
        state = copy.deepcopy(old); state["schema_version"] = 36
        state["native_physical_blend_time_cache"] = {"cycle":0xffffffff,"stop_key":1.,"start_key":-1.,"key_time":-0.,"result":-.25}
        expected = bytes(prefix) + bytes.fromhex("01ffffffff0000803f000080bf00000080000080be")
        self.assertEqual(state_io.encode_payload(state), expected)
        decoded = state_io.decode_payload(expected)
        self.assertEqual(state_io.encode_payload(decoded), expected)
        self.assertEqual(struct.pack("<f", decoded["native_physical_blend_time_cache"]["key_time"]), bytes.fromhex("00000080"))
        self.assertNotIn("native_physical_blend_time_cache", state_io.decode_payload(legacy))
        del state["native_physical_blend_time_cache"]
        self.assertEqual(state_io.encode_payload(state), bytes(prefix) + bytes([0]))
        self.assertNotIn("native_physical_blend_time_cache", state_io.decode_payload(bytes(prefix) + bytes([0])))
        for cycle in (0,1,2,3,0x80000000,0xffffffff):
            state["native_physical_blend_time_cache"] = {"cycle":cycle,"stop_key":-0.,"start_key":0.,"key_time":1.,"result":-2.}
            self.assertEqual(state_io.encode_payload(state_io.decode_payload(state_io.encode_payload(state))), state_io.encode_payload(state))

    def test_native_physical_cache_v36_rejects_version_fields_and_wire(self):
        state = self.controller_ragdoll_state(); state["schema_version"] = 36
        cache = {"cycle":0xffffffff,"stop_key":0.,"start_key":0.,"key_time":0.,"result":0.}
        state["native_physical_blend_time_cache"] = cache
        payload = state_io.encode_payload(state); offset = len(payload)-21
        for cut in range(offset,len(payload)):
            with self.subTest(cut=cut), self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(payload[:cut])
        bad = bytearray(payload); bad[offset] = 2
        with self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(bad)
        for field in ("stop_key","start_key","key_time","result"):
            for value in (math.nan, math.inf, -math.inf, True, "0"):
                bad = copy.deepcopy(state); bad["native_physical_blend_time_cache"][field] = value
                with self.subTest(field=field,value=value), self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(bad)
        for value in (-1, 0x100000000, True, 1., "0"):
            bad = copy.deepcopy(state); bad["native_physical_blend_time_cache"]["cycle"] = value
            with self.subTest(value=value), self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(bad)
        for value in (None, [], {}, {**cache,"unknown":0}, {k:v for k,v in cache.items() if k!="result"}):
            bad = copy.deepcopy(state); bad["native_physical_blend_time_cache"] = value
            with self.subTest(value=value), self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(bad)
        state["schema_version"] = 35
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        del state["native_physical_blend_time_cache"]
        state_io.encode_payload(state)


    def test_world_registration_v50_literal_wire_and_legacy_absence(self):
        state = self.controller_ragdoll_state()
        suffix = state_io.encode_payload(state)[-140:]
        state_io._upgrade_power_melee_phases(state)
        state["schema_version"] = 49
        pose = state["native_actor_ragdolls"][0]
        second = copy.deepcopy(pose["bodies"][0]); second.update(record=24, node_record=20)
        pose["bodies"].append(second)
        legacy = state_io.encode_payload(state)
        offset = legacy.index(suffix) + len(suffix)
        expected = bytearray(legacy)
        struct.pack_into("<I", expected, len(state_io.MAGIC), 50)
        expected[offset:offset] = b"\x00"
        state["schema_version"] = 50
        self.assertEqual(state_io.encode_payload(state), expected)
        self.assertNotIn("world_registration", state_io.decode_payload(expected)["native_actor_ragdolls"][0])
        pose["world_registration"] = {"bodies": [12, 24], "constraints": [25]}
        registration = bytes.fromhex("01 02000000 0c000000 18000000 01000000 19000000")
        expected[offset:offset + 1] = registration
        self.assertEqual(state_io.encode_payload(state), expected)
        self.assertEqual(state_io.decode_payload(expected)["native_actor_ragdolls"], state["native_actor_ragdolls"])
        for end in range(offset, offset + len(registration)):
            with self.subTest(end=end), self.assertRaises(state_io.RuntimeStateError):
                state_io.decode_payload(expected[:end])
        for relative, replacement in ((0, b"\x02"), (1, b"\xff\xff\xff\xff")):
            bad = bytearray(expected); bad[offset + relative:offset + relative + len(replacement)] = replacement
            with self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(bad)
        pose["world_registration"] = {"bodies": [], "constraints": []}
        decoded = state_io.decode_payload(state_io.encode_payload(state))
        self.assertEqual(decoded["native_actor_ragdolls"][0]["world_registration"], pose["world_registration"])
        state["schema_version"] = 49
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        del pose["world_registration"]
        self.assertEqual(state_io.encode_payload(state), legacy)

    def test_world_registration_v50_rejects_malformed_record_sets(self):
        state = self.controller_ragdoll_state()
        state_io._upgrade_power_melee_phases(state)
        state["schema_version"] = 50
        pose = state["native_actor_ragdolls"][0]
        second = copy.deepcopy(pose["bodies"][0]); second.update(record=24, node_record=20)
        pose["bodies"].append(second)
        state_io.encode_payload(state)
        for value in (None, {}, {"bodies": [], "constraints": [], "extra": []},
                {"bodies": [999], "constraints": []}, {"bodies": [24, 12], "constraints": []},
                {"bodies": [12, 12], "constraints": []}, {"bodies": [12], "constraints": [25]},
                {"bodies": [12, 24], "constraints": [25, 25]}, {"bodies": [12, 24], "constraints": [12]},
                {"bodies": [12, 24], "constraints": [0xffffffff]}, {"bodies": [True], "constraints": []},
                {"bodies": [12, 24], "constraints": "25"}):
            pose["world_registration"] = value
            with self.subTest(value=value), self.assertRaises(state_io.RuntimeStateError):
                state_io.encode_payload(state)


    def test_blend_registration_v51_wire_and_legacy_absence(self):
        state = self.blend_ragdoll_state(); state_io._upgrade_power_melee_phases(state); state["schema_version"] = 50
        legacy = state_io.encode_payload(state)
        fields = struct.pack("<IHIff", 12, 0xf123, 0xffffffff, -0., -2.)
        self.assertEqual(legacy.count(fields), 1)
        offset = legacy.index(fields) + len(fields)
        expected = bytearray(legacy); struct.pack_into("<I", expected, len(state_io.MAGIC), 51)
        expected[offset:offset] = b"\x00"; state["schema_version"] = 51
        self.assertEqual(state_io.encode_payload(state), expected)
        self.assertNotIn("registration", state_io.decode_payload(expected)["native_actor_ragdolls"][0]["native_blends"][0])
        state["native_actor_ragdolls"][0]["native_blends"][0]["registration"] = {
            "counter": -0x80000000, "remembered_world_owner": True}
        expected[offset:offset+1] = bytes([1,0,0,0,0x80,1])
        self.assertEqual(state_io.encode_payload(state), expected)
        self.assertEqual(state_io.decode_payload(expected)["native_actor_ragdolls"], state["native_actor_ragdolls"])
        for index in (offset, offset+5):
            corrupt = bytearray(expected); corrupt[index] = 2
            with self.subTest(index=index), self.assertRaises(state_io.RuntimeStateError):
                state_io.decode_payload(corrupt)
        for cut in range(offset, offset+6):
            with self.subTest(cut=cut), self.assertRaises(state_io.RuntimeStateError):
                state_io.decode_payload(expected[:cut])
        state["schema_version"] = 50
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        del state["native_actor_ragdolls"][0]["native_blends"][0]["registration"]
        self.assertEqual(state_io.encode_payload(state), legacy)

    def test_blend_registration_signed_bounds_and_presence(self):
        state = self.blend_ragdoll_state(); state_io._upgrade_power_melee_phases(state); state["schema_version"] = 51
        blend = state["native_actor_ragdolls"][0]["native_blends"][0]
        for counter in (-0x80000000, -1, 0, 1, 0x7fffffff):
            for owner in (False, True):
                blend["registration"] = {"counter": counter, "remembered_world_owner": owner}
                self.assertEqual(state_io.decode_payload(state_io.encode_payload(state))["native_actor_ragdolls"], state["native_actor_ragdolls"])
        for registration in (None, {}, {"counter": 1}, {"counter": True, "remembered_world_owner": False},
                {"counter": 0x80000000, "remembered_world_owner": False},
                {"counter": -0x80000001, "remembered_world_owner": False},
                {"counter": 0, "remembered_world_owner": 1}):
            blend["registration"] = registration
            with self.subTest(registration=registration), self.assertRaises(state_io.RuntimeStateError):
                state_io.encode_payload(state)

    def test_blend_registration_rejects_incomplete_owned_set(self):
        state = self.blend_ragdoll_state(); state_io._upgrade_power_melee_phases(state); state["schema_version"] = 51
        pose = state["native_actor_ragdolls"][0]
        body = copy.deepcopy(pose["bodies"][0]); body["record"] = 24; body["node_record"] = 20
        pose["bodies"].append(body)
        second = copy.deepcopy(pose["native_blends"][0]); second["body_record"] = 24
        pose["native_blends"].append(second)
        pose["native_blends"][0]["registration"] = {"counter": 1, "remembered_world_owner": True}
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        second["registration"] = {"counter": 2, "remembered_world_owner": False}
        self.assertEqual(state_io.decode_payload(state_io.encode_payload(state))["native_actor_ragdolls"], state["native_actor_ragdolls"])



    def internal_filter_state(self):
        state = self.blend_ragdoll_state(); state_io._upgrade_power_melee_phases(state)
        state["schema_version"] = 51
        pose = state["native_actor_ragdolls"][0]
        body = copy.deepcopy(pose["bodies"][0]); body.update(record=24,node_record=20)
        pose["bodies"].append(body)
        pose["world_registration"] = {"bodies":[12,24],"constraints":[25]}
        return state

    def test_internal_filters_v52_literal_wire_and_legacy_absence(self):
        state = self.internal_filter_state(); legacy = state_io.encode_payload(state)
        registration = bytes.fromhex("01 02000000 0c000000 18000000 01000000 19000000")
        self.assertEqual(legacy.count(registration),1)
        offset = legacy.index(registration)+len(registration)
        expected = bytearray(legacy); struct.pack_into("<I",expected,len(state_io.MAGIC),52)
        expected[offset:offset] = b"\x00"; state["schema_version"] = 52
        self.assertEqual(state_io.encode_payload(state),expected)
        self.assertNotIn("internal_filters",state_io.decode_payload(expected)["native_actor_ragdolls"][0])
        pose = state["native_actor_ragdolls"][0]
        pose["internal_filters"] = [{"body_record":12,"packed_filter":0x12340108},
            {"body_record":24,"packed_filter":0x98760208}]
        words = bytes.fromhex("01 02000000 0c000000 08013412 18000000 08027698")
        expected[offset:offset+1] = words
        self.assertEqual(state_io.encode_payload(state),expected)
        decoded = state_io.decode_payload(expected)
        self.assertEqual(decoded["native_actor_ragdolls"],state["native_actor_ragdolls"])
        self.assertEqual(state_io.encode_payload(decoded),expected)
        state["schema_version"] = 51
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        del pose["internal_filters"]; self.assertEqual(state_io.encode_payload(state),legacy)

    def test_internal_filters_reject_incomplete_reordered_and_unverified_words(self):
        state = self.internal_filter_state(); state["schema_version"] = 52
        pose = state["native_actor_ragdolls"][0]
        valid = [{"body_record":12,"packed_filter":0x12340108},{"body_record":24,"packed_filter":0x98760208}]
        bad = [None,{},[],valid[:1],list(reversed(valid)),[valid[0],valid[0]],
            [valid[0],{"body_record":99,"packed_filter":8}]]
        for word in (-1,0x100000000,True,"8",32,63):
            bad.append([{"body_record":12,"packed_filter":word},valid[1]])
        for value in bad:
            pose["internal_filters"] = value
            with self.subTest(value=value), self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        pose["internal_filters"] = valid
        self.assertEqual(state_io.decode_payload(state_io.encode_payload(state))["native_actor_ragdolls"],state["native_actor_ragdolls"])

    def test_internal_filter_wire_presence_count_and_truncation_reject(self):
        state = self.internal_filter_state(); state["schema_version"] = 52
        pose = state["native_actor_ragdolls"][0]
        pose["internal_filters"] = [{"body_record":12,"packed_filter":0x12340108},
            {"body_record":24,"packed_filter":0x98760208}]
        payload = state_io.encode_payload(state)
        words = bytes.fromhex("01 02000000 0c000000 08013412 18000000 08027698")
        self.assertEqual(payload.count(words),1); offset = payload.index(words)
        for index,value in ((offset,2),(offset+1,0),(offset+1,3),(offset+9,32)):
            corrupt = bytearray(payload); corrupt[index] = value
            with self.subTest(index=index,value=value), self.assertRaises(state_io.RuntimeStateError):
                state_io.decode_payload(corrupt)
        for cut in range(offset,offset+len(words)):
            with self.subTest(cut=cut), self.assertRaises(state_io.RuntimeStateError):
                state_io.decode_payload(payload[:cut])


    def reaction_state(self):
        state = self.melee_state()
        for upgrade in (state_io._upgrade_melee_phases, state_io._upgrade_power_melee_phases,
                        state_io._upgrade_melee_timing, state_io._upgrade_melee_ai, state_io._upgrade_melee_reactions):
            upgrade(state)
        state["schema_version"] = 54
        state["physical_actions"]["pending"].sort()
        actor = state["native_actor_values"][0]
        actor.update(process=1, process_action=6)
        state["native_animation_clocks"] = [{"actor": actor["actor"], "clock": 0.}]
        melee = state["native_melee_states"][0]
        melee["strike"] = None
        melee["reaction"] = {"contact_id": 3, "kind": 0, "animation_group": "blockhit",
            "animation_time": 0., "started": False, "sequence_timing": {
                "easing": False, "offset": None, "ease_start": None, "last_input": None,
                "ease_end": 0., "weighted_time": 0., "output_time": 0.}, "retirement": None}
        return state

    def test_reaction54_roundtrips_initial_active_and_retirement_without_allocating_actions(self):
        for kind in range(3):
            for phase in range(5):
                with self.subTest(kind=kind, phase=phase):
                    state = self.reaction_state()
                    state["native_actor_values"][0]["process_action"] = (6, 7, 8)[kind]
                    reaction = state["native_melee_states"][0]["reaction"]
                    reaction["kind"] = kind
                    timing = reaction["sequence_timing"]
                    if phase == 1:
                        timing.update(easing=True, ease_end=.125)
                    if phase >= 2:
                        timing.update(offset=-0., ease_start=-0., last_input=.25, weighted_time=.25, output_time=.25)
                        reaction.update(started=True, animation_time=.25)
                    if phase >= 3:
                        reaction["retirement"] = {"duration": .125, "start_clock": None}
                    if phase == 4:
                        reaction["retirement"]["start_clock"] = 1000.25
                    payload = state_io.encode_payload(state)
                    loaded = state_io.decode_payload(payload)
                    self.assertEqual(state_io.encode_payload(loaded), payload)
                    self.assertEqual(loaded["native_melee_states"], state["native_melee_states"])
                    self.assertEqual(loaded["physical_actions"], state["physical_actions"])
                    if phase >= 2:
                        value = loaded["native_melee_states"][0]["reaction"]["sequence_timing"]["offset"]
                        self.assertEqual(struct.pack("<f", value), b"\0\0\0\x80")

    def test_reaction54_rejects_replay_owner_conflicts_and_malformed_wire(self):
        state = self.reaction_state()
        def reaction(s): return s["native_melee_states"][0]["reaction"]
        mutations = [lambda s: s.update(schema_version=53), lambda s: s["native_animation_clocks"].clear(),
            lambda s: s["native_actor_values"][0].update(process_action=7),
            lambda s: reaction(s).update(kind=3), lambda s: reaction(s).update(animation_group=""),
            lambda s: reaction(s)["sequence_timing"].update(offset=0),
            lambda s: reaction(s).update(started=1),
            lambda s: reaction(s).update(retirement={"duration": .125, "start_clock": None}),
            lambda s: s["native_melee_states"][0].update(strike=self.melee_state()["native_melee_states"][0]["strike"])]
        for identity in (0, 1, 2, 5, 7, True):
            mutations.append(lambda s, value=identity: reaction(s).update(contact_id=value))
        for value in (-1., float("inf"), float("nan")):
            mutations.append(lambda s, v=value: reaction(s).update(animation_time=v))
        for change in mutations:
            bad = copy.deepcopy(state); change(bad)
            with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(bad)
        payload = state_io.encode_payload(state)
        changed = copy.deepcopy(state); reaction(changed)["started"] = True
        changed_payload = state_io.encode_payload(changed)
        offsets = [i for i, (a, b) in enumerate(zip(payload, changed_payload)) if a != b]
        self.assertEqual(len(offsets), 1)
        invalid = bytearray(payload); invalid[offsets[0]] = 2
        with self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(invalid)
        for cut in range(len(payload)):
            with self.subTest(cut=cut), self.assertRaises(state_io.RuntimeStateError):
                state_io.decode_payload(payload[:cut])

    def test_reaction55_preserves_inactive_action_and_ordered_outgoing_sequences(self):
        for anchored in (False, True):
            state = self.reaction_state()
            state_io._upgrade_melee_retirement(state)
            state["schema_version"] = 55
            reaction = state["native_melee_states"][0]["reaction"]
            reaction["sequence_timing"].update(offset=-0., ease_start=.25, last_input=.5,
                                               weighted_time=.5, output_time=.5)
            reaction.update(inactive=True, started=True, animation_time=.5)
            reaction["retirement"] = {"duration": .125, "start_clock": .5}
            state["native_animation_clocks"][0]["clock"] = .625
            outgoing = {"contact_id": 3, "animation_group": "handtohandattackleft", "animation_time": .25,
                        "sequence_timing": copy.deepcopy(reaction["sequence_timing"]),
                        "retirement": {"duration": .25, "start_clock": .5 if anchored else None}}
            melee = state["native_melee_states"][0]
            melee["retiring_sequences"] = [outgoing, copy.deepcopy(outgoing)]
            melee["retiring_sequences"][1]["animation_group"] = "handtohandrecoil"
            payload = state_io.encode_payload(state)
            loaded = state_io.decode_payload(payload)
            self.assertEqual(state_io.encode_payload(loaded), payload)
            self.assertEqual(loaded["native_melee_states"], state["native_melee_states"])
            self.assertEqual(loaded["physical_actions"], state["physical_actions"])
            self.assertEqual(struct.pack("<f", loaded["native_melee_states"][0]["reaction"]["sequence_timing"]["offset"]),
                             bytes.fromhex("00000080"))
            mutations = [lambda s: s.update(schema_version=54),
                         lambda s: s["native_animation_clocks"][0].update(clock=.5),
                         lambda s: s["native_melee_states"][0]["reaction"].update(inactive=1),
                         lambda s: s["native_melee_states"][0]["retiring_sequences"][0].update(contact_id=1),
                         lambda s: s["native_melee_states"][0]["retiring_sequences"][0]["retirement"].update(duration=0),
                         lambda s: s["native_melee_states"][0]["retiring_sequences"][0]["sequence_timing"].update(easing=True)]
            for mutate in mutations:
                bad = copy.deepcopy(state); mutate(bad)
                with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(bad)
            uninitialized = copy.deepcopy(state)
            sequence = uninitialized["native_melee_states"][0]["retiring_sequences"][0]
            sequence["sequence_timing"].update(offset=None, ease_start=None, last_input=None)
            if anchored:
                with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(uninitialized)
            sequence["retirement"]["start_clock"] = None
            self.assertEqual(state_io.decode_payload(state_io.encode_payload(uninitialized))["native_melee_states"],
                             uninitialized["native_melee_states"])

    def test_reaction55_legacy_upgrade_adds_no_timer_or_pose(self):
        state = self.reaction_state()
        state_io._upgrade_melee_retirement(state)
        state["schema_version"] = 55
        loaded = state_io.decode_payload(state_io.encode_payload(state))
        self.assertFalse(loaded["native_melee_states"][0]["reaction"]["inactive"])
        self.assertEqual(loaded["native_melee_states"][0]["retiring_sequences"], [])
        self.assertEqual(loaded["native_animation_clocks"], state["native_animation_clocks"])

    def test_reaction54_legacy_promotion_preserves_unowned_raw_actions(self):
        for action in (6, 7, 8):
            state = self.reaction_state()
            state["schema_version"] = 53
            del state["native_melee_states"][0]["reaction"]
            state["native_animation_clocks"] = []
            state["native_actor_values"][0]["process_action"] = action
            payload = state_io.encode_payload(state)
            loaded = state_io.decode_payload(payload)
            self.assertNotIn("reaction", loaded["native_melee_states"][0])
            state_io._upgrade_melee_reactions(loaded)
            loaded["schema_version"] = 54
            promoted = state_io.decode_payload(state_io.encode_payload(loaded))
            self.assertIsNone(promoted["native_melee_states"][0]["reaction"])
            self.assertEqual(promoted["native_animation_clocks"], [])
            self.assertEqual(promoted["native_actor_values"][0]["process_action"], action)


    def test_reaction56_roundtrip_pose_snapshot_and_validation(self):
        state = self.reaction_state()
        state_io._upgrade_melee_retirement(state)
        state_io._upgrade_melee_pose_snapshots(state)
        state["schema_version"] = 56
        reaction = state["native_melee_states"][0]["reaction"]
        reaction["sequence_timing"].update(easing=True, ease_end=.1)
        reaction["pose_snapshot"] = {"destination_frame": 0., "tracks": [
            {"bone": "Bip01 Pelvis", "translation": [11., 22., 33.], "rotation": [1., 0., 0., 0.],
             "scale": 2., "priority": 9},
            {"bone": "Bip01 Head", "translation": [-0., 0., 0.], "rotation": [0., 0., 0., 1.],
             "scale": -0., "priority": 255}]}
        payload = state_io.encode_payload(state)
        loaded = state_io.decode_payload(payload)
        self.assertEqual(state_io.encode_payload(loaded), payload)
        pose = loaded["native_melee_states"][0]["reaction"]["pose_snapshot"]
        self.assertEqual(pose, reaction["pose_snapshot"])
        self.assertEqual(struct.pack("<f", pose["tracks"][1]["scale"]), b"\0\0\0\x80")
        mutations = [lambda r: r["sequence_timing"].update(easing=False),
                     lambda r: r["sequence_timing"].update(ease_end=0),
                     lambda r: r["pose_snapshot"]["tracks"][0].update(priority=True),
                     lambda r: r["pose_snapshot"]["tracks"][0].update(priority=256),
                     lambda r: r["pose_snapshot"]["tracks"][0].update(rotation=[0., 0., 0., 0.]),
                     lambda r: r["pose_snapshot"]["tracks"][0].update(translation=[float("inf"), 0., 0.]),
                     lambda r: r["pose_snapshot"]["tracks"][1].update(bone="bip01 pelvis")]
        for mutation in mutations:
            bad = copy.deepcopy(state)
            mutation(bad["native_melee_states"][0]["reaction"])
            with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(bad)
        bad = copy.deepcopy(state); bad["schema_version"] = 55
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(bad)
        for cut in range(len(payload)):
            with self.subTest(cut=cut), self.assertRaises(state_io.RuntimeStateError):
                state_io.decode_payload(payload[:cut])


    def first_person_melee_state(self):
        state = self.reaction_state()
        state["physical_action_owners"].sort(key=lambda item: item["id"])
        for upgrade in (state_io._upgrade_melee_retirement, state_io._upgrade_melee_pose_snapshots,
                        state_io._upgrade_first_person_melee):
            upgrade(state)
        state["schema_version"] = 57
        player = state["player"]["reference"]
        next(value for value in state["native_actor_values"] if value["actor"] == player)["process_action"] = 6
        state["native_animation_clocks"] = [{"actor": player, "clock": .5}]
        melee = state["native_melee_states"][0]
        melee["actor"] = player
        # Original Player activation + first update: body fades, FP is direct.
        # Equal resource aliases must still retain independent view timings.
        body = melee["reaction"]
        body["sequence_timing"].update(easing=True, offset=-.5, ease_start=.5, last_input=0.,
                                       ease_end=struct.unpack("<f", struct.pack("<f", .6))[0])
        mirror = copy.deepcopy(body)
        mirror["sequence_timing"].update(easing=False, offset=-.25, ease_start=0., ease_end=.25)
        melee["first_person"] = {"clock": .25, "reaction": mirror}
        return state

    def test_captured_reaction_retains_requested_offset_before_view_anchors(self):
        for mask in (1, 2, 3):
            with self.subTest(mask=mask):
                state = self.first_person_melee_state()
                state_io._upgrade_first_person_melee(state)
                state["schema_version"] = 58
                melee = state["native_melee_states"][0]
                for view, reaction in enumerate((melee["reaction"], melee["first_person"]["reaction"])):
                    if mask & (1 << view):
                        reaction.update(animation_time=0., started=False,
                            pose_snapshot={"destination_frame": 0., "tracks": []})
                        reaction["sequence_timing"].update(easing=True, offset=0., ease_start=None,
                            last_input=None, ease_end=.125, weighted_time=0., output_time=0.)
                payload = state_io.encode_payload(state)
                self.assertEqual(state_io.encode_payload(state_io.decode_payload(payload)), payload)
                for view in (0, 1):
                    if not mask & (1 << view):
                        continue
                    for bad_field in ("pose_snapshot", "last_input"):
                        bad = copy.deepcopy(state)
                        reaction = bad["native_melee_states"][0]
                        if view:
                            reaction = reaction["first_person"]
                        reaction = reaction["reaction"]
                        if bad_field == "pose_snapshot":
                            reaction["pose_snapshot"] = None
                        else:
                            reaction["sequence_timing"]["last_input"] = 0.
                        with self.assertRaises(state_io.RuntimeStateError):
                            state_io.encode_payload(bad)

    def test_first_person57_preserves_independent_timing_and_retirement_after_body_recovery(self):
        for phase in ("active", "retiring", "body-recovered", "inactive", "clock-only", "signed-zero"):
            with self.subTest(phase=phase):
                state = self.first_person_melee_state()
                melee = state["native_melee_states"][0]
                first = melee["first_person"]
                if phase in ("retiring", "inactive"):
                    first["reaction"].update(started=True, animation_time=.125,
                        retirement={"duration": .125, "start_clock": .25})
                    first["reaction"]["sequence_timing"].update(last_input=.125, weighted_time=.125, output_time=.125)
                if phase == "inactive":
                    first["clock"] = .375
                    first["reaction"]["inactive"] = True
                if phase == "body-recovered":
                    melee["reaction"] = None
                    next(value for value in state["native_actor_values"]
                         if value["actor"] == melee["actor"])["process_action"] = -1
                if phase in ("clock-only", "signed-zero"):
                    first["reaction"] = None
                if phase == "signed-zero":
                    first["clock"] = -0.
                payload = state_io.encode_payload(state)
                loaded = state_io.decode_payload(payload)
                self.assertEqual(state_io.encode_payload(loaded), payload)
                self.assertEqual(loaded["native_melee_states"], state["native_melee_states"])
                self.assertEqual(loaded["physical_actions"], state["physical_actions"])
                self.assertEqual(loaded["physical_action_owners"], state["physical_action_owners"])
                if phase == "signed-zero":
                    self.assertEqual(struct.pack("<f", loaded["native_melee_states"][0]["first_person"]["clock"]),
                                     b"\0\0\0\x80")

    def test_first_person57_rejects_replay_mismatched_cause_owner_and_premature_deactivation(self):
        def first(s): return s["native_melee_states"][0]["first_person"]
        def values(s):
            return next(value for value in s["native_actor_values"]
                        if value["actor"] == s["player"]["reference"])
        mutations = [lambda s: first(s).update(clock=-1.),
                     lambda s: first(s).update(clock=float("nan")),
                     lambda s: first(s).update(clock=float("inf")),
                     lambda s: first(s)["reaction"].update(contact_id=2),
                     lambda s: first(s)["reaction"].update(contact_id=7),
                     lambda s: first(s)["reaction"].update(kind=1),
                     lambda s: first(s)["reaction"].update(started=1),
                     lambda s: s["native_animation_clocks"].clear(),
                     lambda s: s["native_melee_states"][0].update(actor=s["native_actor_values"][0]["actor"]),
                     lambda s: values(s).update(process=0, process_action=None),
                     lambda s: first(s)["reaction"].update(inactive=True,
                         retirement={"duration": .125, "start_clock": .25}),
                     lambda s: s["native_melee_states"][0].pop("first_person")]
        for index, mutation in enumerate(mutations):
            with self.subTest(index=index):
                state = self.first_person_melee_state()
                mutation(state)
                with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        state = self.first_person_melee_state()
        payload = state_io.encode_payload(state)
        for cut in range(len(payload)):
            with self.subTest(cut=cut), self.assertRaises(state_io.RuntimeStateError):
                state_io.decode_payload(payload[:cut])

    def test_first_person57_legacy_promotion_adds_no_clock_or_mirror(self):
        state = self.reaction_state()
        state_io._upgrade_melee_retirement(state)
        state_io._upgrade_melee_pose_snapshots(state)
        state["schema_version"] = 56
        payload = state_io.encode_payload(state)
        loaded = state_io.decode_payload(payload)
        self.assertNotIn("first_person", loaded["native_melee_states"][0])
        state_io._upgrade_first_person_melee(loaded)
        loaded["schema_version"] = 57
        promoted = state_io.decode_payload(state_io.encode_payload(loaded))
        self.assertIsNone(promoted["native_melee_states"][0]["first_person"])
        self.assertEqual(promoted["native_melee_states"][0]["reaction"], state["native_melee_states"][0]["reaction"])
        self.assertEqual(promoted["native_animation_clocks"], state["native_animation_clocks"])
        corrupt = self.first_person_melee_state()
        corrupt["schema_version"] = 56
        with self.assertRaises(state_io.RuntimeStateError): state_io._upgrade_first_person_melee(corrupt)


    def passive_sequence_state(self, protocol=0):
        state = self.first_person_strike_state()
        state_io._upgrade_passive_melee(state)
        state["schema_version"] = 59
        melee = state["native_melee_states"][0]
        for view in (melee, melee["first_person"]):
            source = view["strike"]
            source["playback_speed"] = struct.unpack("<f", struct.pack("<f", source["playback_speed"]))[0]
            view["strike"] = None
            view["reaction"] = {"contact_id": 4, "kind": 2, "animation_group": "stagger",
                "animation_time": 0., "started": False, "inactive": False, "pose_snapshot": None,
                "sequence_timing": {"easing": False, "offset": None, "ease_start": None,
                    "last_input": None, "ease_end": 0., "weighted_time": 0., "output_time": 0.},
                "retirement": None}
            if protocol in (0, 3):
                source["contact_committed"] = False
                if protocol == 3:
                    source.update(animation_time=0., ordinary_phase=0,
                        sequence_timing={"easing": True, "offset": 0., "ease_start": None, "last_input": None,
                            "ease_end": .125, "weighted_time": 0., "output_time": 0.},
                        pose_snapshot={"destination_frame": 0., "tracks": [{"bone": "Bip01",
                            "translation": [1., 2., 3.], "rotation": [1., 0., 0., 0.], "scale": 1., "priority": 9}]})
                view["passive_sequence"] = {"strike": source}
            else:
                reaction = copy.deepcopy(view["reaction"])
                reaction.update(contact_id=3, kind=0 if protocol in (1, 4) else 1,
                    animation_group="blockhit" if protocol in (1, 4) else "recoil", started=True,
                    animation_time=source["animation_time"], sequence_timing=source["sequence_timing"])
                if protocol == 4:
                    reaction.update(started=False, animation_time=0.,
                        sequence_timing={"easing": True, "offset": 0., "ease_start": None, "last_input": None,
                            "ease_end": .125, "weighted_time": 0., "output_time": 0.},
                        pose_snapshot={"destination_frame": 0., "tracks": [{"bone": "Bip01",
                            "translation": [1., 2., 3.], "rotation": [1., 0., 0., 0.], "scale": 1., "priority": 9}]})
                view["passive_sequence"] = {"reaction": reaction}
        next(x for x in state["native_actor_values"] if x["actor"] == state["player"]["reference"])["process_action"] = 8
        return state

    def test_passive59_roundtrip_retains_slot3_protocols_and_independent_views(self):
        for protocol in range(5):
            for mask in range(1, 4):
                for recovered in (False, True):
                    with self.subTest(protocol=protocol, mask=mask, recovered=recovered):
                        state = self.passive_sequence_state(protocol)
                        melee = state["native_melee_states"][0]
                        if not mask & 1: melee["passive_sequence"] = None
                        if not mask & 2: melee["first_person"]["passive_sequence"] = None
                        if recovered:
                            melee["reaction"] = melee["first_person"]["reaction"] = None
                            next(x for x in state["native_actor_values"] if x["actor"] == state["player"]["reference"])["process_action"] = -1
                        loaded = state_io.decode_payload(state_io.encode_payload(state))
                        self.assertEqual(loaded["native_melee_states"], state["native_melee_states"])
                        self.assertEqual(loaded["physical_actions"], state["physical_actions"])
                        self.assertEqual(loaded["physical_action_owners"], state["physical_action_owners"])

    def test_passive59_rejects_replay_bad_union_slot_conflict_and_wire_tags(self):
        changes = [
            lambda s, m: m["passive_sequence"]["strike"].update(id=2),
            lambda s, m: m["first_person"]["passive_sequence"]["strike"].update(id=5),
            lambda s, m: m["passive_sequence"]["strike"].update(sequence_timing=None),
            lambda s, m: m.update(passive_sequence={"reaction": copy.deepcopy(m["reaction"])}),
            lambda s, m: m["first_person"].update(passive_sequence={"reaction": copy.deepcopy(m["first_person"]["reaction"])}),
            lambda s, m: m.update(strike=copy.deepcopy(m["passive_sequence"]["strike"])),
            lambda s, m: m["first_person"].update(strike=copy.deepcopy(m["first_person"]["passive_sequence"]["strike"])),
            lambda s, m: m["passive_sequence"].update(reaction=copy.deepcopy(m["reaction"])),
            lambda s, m: m.update(passive_sequence={}),
            lambda s, m: m.update(passive_sequence={"strike": None}),
            lambda s, m: s.update(native_animation_clocks=[]),
            lambda s, m: s.update(schema_version=58),
        ]
        for change in changes:
            state = self.passive_sequence_state()
            change(state, state["native_melee_states"][0])
            with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        state = self.passive_sequence_state()
        payload = state_io.encode_payload(state)
        # Two distinct passive records begin with tag1 / cause3 / kind0.
        marker = struct.pack("<BQB", 1, 3, 0) + struct.pack("<I", 4) + b"null"
        positions = [i for i in range(len(payload)) if payload.startswith(marker, i)]
        self.assertEqual(len(positions), 2)
        for offset in positions:
            bad = bytearray(payload); bad[offset] = 3
            with self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(bad)
        legacy = self.first_person_strike_state()
        self.assertNotIn("passive_sequence", state_io.decode_payload(state_io.encode_payload(legacy))["native_melee_states"][0])
        state_io._upgrade_passive_melee(legacy)
        self.assertIsNone(legacy["native_melee_states"][0]["passive_sequence"])
        self.assertIsNone(legacy["native_melee_states"][0]["first_person"]["passive_sequence"])

    def test_counter60_preserves_independent_three_key_views_and_action_binding(self):
        for committed in (False, True):
            for body_phase in range(3):
                for first_phase in range(3):
                    state = self.first_person_strike_state()
                    state_io._upgrade_passive_melee(state)
                    state["schema_version"] = 60
                    actor = state["player"]["reference"]
                    melee = state["native_melee_states"][0]
                    for view, phase in [(melee, body_phase), (melee["first_person"], first_phase)]:
                        view["strike"].update(kind=7, animation_group="handtohandblockattack", playback_speed=1,
                                              contact_committed=committed, ordinary_phase=0, power_phase=phase,
                                              retirement={"duration": .1, "start_clock": view.get("clock", .75)} if phase == 2 else None,
                                              inactive=False)
                    values = next(x for x in state["native_actor_values"] if x["actor"] == actor)
                    values["process_action"] = 6 if committed else 2
                    if not committed:
                        state["physical_actions"]["pending"].append(3)
                        state["physical_actions"]["pending"].sort()
                        state["physical_action_owners"].append({"id": 3, "actor": actor})
                        state["physical_action_owners"].sort(key=lambda x: x["id"])
                    payload = state_io.encode_payload(state)
                    self.assertEqual(state_io.encode_payload(state_io.decode_payload(payload)), payload)
                    legacy = copy.deepcopy(state); legacy["schema_version"] = 59
                    with self.assertRaises(state_io.RuntimeStateError): state_io._upgrade_counter_melee(legacy)
                    for view in (legacy["native_melee_states"][0], legacy["native_melee_states"][0]["first_person"]):
                        view["strike"]["kind"] = 2
                        view["strike"].pop("retirement"); view["strike"].pop("inactive")
                    next(x for x in legacy["native_actor_values"] if x["actor"] == actor)["process_action"] = 3 if committed else 2
                    old_payload = state_io.encode_payload(legacy)
                    self.assertEqual(len(payload), len(old_payload) + 4 + 9 * ((body_phase == 2) + (first_phase == 2)))
                    for field, value in [("playback_speed", .7), ("power_phase", None),
                                         ("sequence_timing", None), ("kind", 8)]:
                        bad = copy.deepcopy(state); bad["native_melee_states"][0]["strike"][field] = value
                        with self.subTest(field=field), self.assertRaises(state_io.RuntimeStateError):
                            state_io.encode_payload(bad)
                    bad = copy.deepcopy(state); bad["schema_version"] = 59
                    with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(bad)
                    bad = copy.deepcopy(state)
                    next(x for x in bad["native_actor_values"] if x["actor"] == actor)["process_action"] = 3
                    with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(bad)
                    if committed:
                        melee["strike"] = None; values["process_action"] = -1
                        state_io.encode_payload(state)
                        state["schema_version"] = 59
                        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)

    def test_counter60_inactive_intervals_and_both_view_wire_flags_are_strict(self):
        state = self.first_person_strike_state(); state_io._upgrade_passive_melee(state)
        state["schema_version"] = 60; actor = state["player"]["reference"]
        m = state["native_melee_states"][0]
        clock = next(x["clock"] for x in state["native_animation_clocks"] if x["actor"] == actor)
        for view, current in [(m, clock), (m["first_person"], m["first_person"]["clock"])]:
            view["strike"].update(kind=7, animation_group="handtohandblockattack", playback_speed=1,
                                  ordinary_phase=0, power_phase=2, inactive=True,
                                  retirement={"duration": .1, "start_clock": current - .25})
        next(x for x in state["native_actor_values"] if x["actor"] == actor)["process_action"] = 6
        payload = state_io.encode_payload(state)
        self.assertEqual(state_io.encode_payload(state_io.decode_payload(payload)), payload)
        for first in (False, True):
            bad = copy.deepcopy(state); view = bad["native_melee_states"][0]
            if first: view = view["first_person"]
            view["strike"]["retirement"]["start_clock"] = view["clock"] if first else clock
            with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(bad)
        marker = b"handtohandblockattack"
        positions = [i + len(marker) for i in range(len(payload)) if payload.startswith(marker, i)]
        self.assertEqual(len(positions), 2)
        for offset in positions:
            for flag in (42, 47, 52):
                self.assertEqual(payload[offset + flag], 1)
                bad = bytearray(payload); bad[offset + flag] = 2
                with self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(bytes(bad))

    def first_person_strike_state(self):
        state = self.first_person_melee_state()
        state_io._upgrade_first_person_melee(state)
        state["schema_version"] = 58
        melee = state["native_melee_states"][0]
        melee["reaction"] = None
        melee["first_person"]["reaction"] = None
        body = {"id": 3, "kind": 0, "weapon_base": "null", "animation_group": "handtohandattackleft",
                "playback_speed": .7, "animation_time": .25, "contact_committed": True, "ordinary_phase": 1,
                "power_phase": None, "pose_snapshot": None,
                "sequence_timing": {"easing": False, "offset": -.5, "ease_start": .25, "last_input": .25,
                                    "ease_end": .5, "weighted_time": .25, "output_time": .25}}
        melee["strike"] = body
        first = copy.deepcopy(body)
        first.update(animation_time=.125, ordinary_phase=0)
        first["sequence_timing"].update(offset=-.25, ease_start=.125, last_input=.125,
                                        ease_end=.25, weighted_time=.125, output_time=.125)
        melee["first_person"]["strike"] = first
        next(x for x in state["native_actor_values"] if x["actor"] == state["player"]["reference"])["process_action"] = 3
        return state

    def movement_state(self):
        state = self.held_block_state(0)
        state["schema_version"] = 63
        actor = state["native_actor_values"][0]
        entry = {"actor": actor["actor"], "base": actor["base"], "standing_on": "null",
            "position": [1. + 2**-40, -0., 3.25], "previous_position": [-.125, -0., 2.5],
            "simulation_position": [1., -0., 3.], "velocity": [4., 5., -6.],
            "position_offset": [.125, -.5, 1.], "inertia": [-.25, .5, -0.],
            "last_stuck_position": [-1., -2., -3.], "stuck_frames": 0xffffffff,
            "on_ground": True, "on_slope": False, "walking_on_water": False, "skip_simulation": False,
            "active": True, "collision_mode": True, "collision_body": False, "can_water_walk": True,
            "position_adjusted": True}
        state["native_movement"] = {"discard_movements": True, "actors": [entry]}
        return state

    def test_movement63_exact_wire_history_precision_and_legacy_absence(self):
        state = self.movement_state()
        entry = state["native_movement"]["actors"][0]
        legacy = copy.deepcopy(state); legacy["schema_version"] = 61; legacy.pop("native_movement")
        old = state_io.encode_payload(legacy)
        self.assertNotIn("native_movement", state_io.decode_payload(old))
        prefix = bytearray(old); struct.pack_into("<I", prefix, len(state_io.MAGIC), 63)
        tail = bytearray(b"\x01\x01\x01\x00\x00\x00")
        for field in ("actor", "base", "standing_on"):
            raw = entry[field].encode(); tail += struct.pack("<I", len(raw)) + raw
        tail += struct.pack("<6d", 1. + 2**-40, -0., 3.25, -.125, -0., 2.5)
        tail += struct.pack("<15f", 1., -0., 3., 4., 5., -6., .125, -.5, 1., -.25, .5, -0., -1., -2., -3.)
        tail += b"\xff\xff\xff\xff\x01\x00\x00\x00\x01\x01\x00\x01"
        tail += b"\x01\x01"
        payload = state_io.encode_payload(state)
        self.assertEqual(payload, prefix + tail)
        loaded = state_io.decode_payload(payload)
        self.assertEqual(loaded, state)
        self.assertEqual(state_io.encode_payload(loaded), payload)
        older = copy.deepcopy(state); older["schema_version"] = 62
        older["native_movement"]["actors"][0].pop("position_adjusted")
        old_motion = state_io.encode_payload(older)
        self.assertEqual(state_io.decode_payload(old_motion), older)
        state_io._upgrade_movement(older)
        self.assertIsNone(older["native_movement"]["actors"][0]["position_adjusted"])
        self.assertLess(math.copysign(1, loaded["native_movement"]["actors"][0]["position"][1]), 0)
        for broken in [payload[:-1], payload[:-1] + b"\x02"]:
            with self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(broken)
        legacy["native_movement"] = state["native_movement"]
        with self.assertRaises(state_io.RuntimeStateError): state_io._upgrade_movement(legacy)
        legacy.pop("native_movement"); state_io._upgrade_movement(legacy)
        self.assertIsNone(legacy["native_movement"])

    def test_movement63_rejects_foreign_or_partial_state_and_invalid_vectors(self):
        for fault in range(14):
            with self.subTest(fault=fault):
                state = self.movement_state(); entry = state["native_movement"]["actors"][0]
                if fault == 0: entry["base"] = "null"
                if fault == 1: entry["actor"] = "dynamic:foreign:0000000000000001"
                if fault == 2: entry["standing_on"] = entry["actor"]
                if fault == 3: entry["standing_on"] = "content:oblivion.esm:abcdef"
                if fault == 4: entry["inertia"][1] = float("nan")
                if fault == 5: entry["position"][0] = 1e100
                if fault == 6: entry.pop("velocity")
                if fault == 7: entry["stuck_frames"] = -1
                if fault == 8: entry["active"] = 1
                if fault == 9: entry["velocity"] = [0., 0.]
                if fault == 10: state["native_movement"]["actors"].append(copy.deepcopy(entry))
                if fault == 11: state["native_movement"]["discard_movements"] = 2
                if fault == 12: entry["position_adjusted"] = 1
                if fault == 13: entry.pop("position_adjusted")
                with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)

    def held_block_state(self, phase=1):
        state = self.first_person_strike_state()
        state_io._upgrade_passive_melee(state)
        state_io._upgrade_held_blocks(state)
        state["schema_version"] = 61
        # Preserve the existing fixture's native binary32 inputs exactly.
        state = state_io.decode_payload(state_io.encode_payload(state))
        melee = state["native_melee_states"][0]
        state["native_animation_clocks"][0]["clock"] = 10.125
        melee["first_person"]["clock"] = 20.125
        for first, view in enumerate((melee, melee["first_person"])):
            clock = 20.125 if first else 10.125
            held = {"animation_group": "handtohandblockidle", "animation_time": .125,
                "sequence_timing": {"easing": False, "offset": -(clock - 2.125), "ease_start": 2.,
                    "last_input": 2.125, "ease_end": 1., "weighted_time": 2.125, "output_time": .125},
                "retirement": None, "inactive": False, "pose_snapshot": None}
            if phase == 0:
                held["animation_time"] = -0.
                held["sequence_timing"] = {"easing": False, "offset": None, "ease_start": None,
                    "last_input": None, "ease_end": 0., "weighted_time": 0., "output_time": 0.}
            if phase in (2, 3, 9, 19, 20, 21):
                held.update(animation_time=-0.,
                    sequence_timing={"easing": True, "offset": -0., "ease_start": None, "last_input": None,
                        "ease_end": 1., "weighted_time": 0., "output_time": 0.},
                    pose_snapshot={"destination_frame": -0., "tracks": [{"bone": "Bip01 Pelvis",
                        "translation": [-0., 2., 3.], "rotation": [1., -0., 0., 0.], "scale": -0., "priority": 8}]})
                if phase == 3:
                    held["sequence_timing"].update(ease_start=clock, last_input=-0., ease_end=clock + 1.)
            if 4 <= phase <= 6:
                held["retirement"] = {"duration": .5,
                    "start_clock": None if phase == 4 else clock - (.5 if phase == 6 else .25)}
            held["inactive"] = phase in (6, 7)
            if phase in (8, 10):
                held["sequence_timing"]["offset"] = None
                if phase == 10: held["sequence_timing"]["ease_start"] = None
            if phase == 9:
                held["sequence_timing"].update(last_input=2.125, weighted_time=2.125, output_time=.125)
            if phase == 11:
                held["sequence_timing"] = {"easing": False, "offset": None, "ease_start": None,
                    "last_input": None, "ease_end": 0., "weighted_time": 0., "output_time": 0.}
                held["retirement"] = {"duration": .5, "start_clock": None}
            if phase in (12, 13, 15, 16):
                held["sequence_timing"]["offset"] = None
                if phase in (12, 13): held["sequence_timing"]["ease_start"] = None
                if phase in (12, 15): held["retirement"] = {"duration": .5, "start_clock": None}
                if phase in (13, 16): held["inactive"] = True
            if phase == 14:
                held["sequence_timing"] = {"easing": False, "offset": -clock, "ease_start": clock,
                    "last_input": None, "ease_end": clock, "weighted_time": 0., "output_time": 0.}
                held["retirement"] = {"duration": struct.unpack("<f", struct.pack("<I", 1))[0], "start_clock": clock}
                held["inactive"] = True
            if phase in (17, 18):
                held["sequence_timing"] = {"easing": False, "offset": None, "ease_start": clock,
                    "last_input": None, "ease_end": clock, "weighted_time": 0., "output_time": 0.}
                held["inactive"] = phase == 18
            if phase in (19, 20, 21):
                held["sequence_timing"].update(easing=False, ease_end=.5)
                if phase != 21: held["sequence_timing"]["last_input"] = -0.
                held["retirement"] = {"duration": .5, "start_clock": None}
                if phase == 20:
                    held["retirement"]["start_clock"] = clock - .25
                    held["sequence_timing"].update(ease_start=clock - .25, ease_end=clock + .25)
            if phase == 22:
                held["sequence_timing"] = {"easing": False, "offset": -0., "ease_start": clock,
                    "last_input": None, "ease_end": clock, "weighted_time": 0., "output_time": 0.}
                held["retirement"] = {"duration": struct.unpack("<f", struct.pack("<I", 1))[0], "start_clock": clock}
                held["inactive"] = True
            if phase in (23, 24):
                held["sequence_timing"].update(offset=0., ease_start=None, ease_end=1.)
                if phase == 23:
                    held["animation_time"] = 0.
                    held["sequence_timing"].update(last_input=None, weighted_time=0., output_time=0.)
                held["inactive"] = True
            view["held_blocks"] = [held]
        return state

    def test_held_block61_preserves_independent_lifetimes_and_signed_zero(self):
        for phase in range(25):
            with self.subTest(phase=phase):
                state = self.held_block_state(phase)
                payload = state_io.encode_payload(state)
                loaded = state_io.decode_payload(payload)
                self.assertEqual(state_io.encode_payload(loaded), payload)
                self.assertEqual(loaded, state)
                held = loaded["native_melee_states"][0]["held_blocks"][0]
                if phase in (0, 2, 3, 9): self.assertLess(math.copysign(1, held["animation_time"]), 0)
                if held["pose_snapshot"]:
                    self.assertLess(math.copysign(1, held["pose_snapshot"]["destination_frame"]), 0)
                legacy = copy.deepcopy(state); legacy["schema_version"] = 60
                with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(legacy)
                for view in (legacy["native_melee_states"][0], legacy["native_melee_states"][0]["first_person"]):
                    view.pop("held_blocks")
                raw = state_io.encode_payload(legacy)
                promoted = state_io.decode_payload(raw)
                state_io._upgrade_held_blocks(promoted)
                promoted["schema_version"] = 61
                self.assertEqual(len(state_io.encode_payload(promoted)), len(raw) + 8)
                self.assertEqual(promoted["native_melee_states"][0]["held_blocks"], [])
                self.assertEqual(promoted["native_melee_states"][0]["first_person"]["held_blocks"], [])

    def test_held_block61_rejects_ambiguous_partial_or_premature_cache_history(self):
        for first in (False, True):
            def faults(state, cache):
                return [lambda: cache[0].update(animation_group=""),
                    lambda: cache[0].update(animation_time=-1),
                    lambda: cache[0]["sequence_timing"].update(last_input=None),
                    lambda: cache[0]["sequence_timing"].update(ease_start=None),
                    lambda: cache[0]["sequence_timing"].update(output_time=float("inf")),
                    lambda: cache.append(copy.deepcopy(cache[0]) | {"animation_group": "HANDTOHANDBLOCKIDLE"}),
                    lambda: cache.append(copy.deepcopy(cache[0]) | {"animation_group": "onehandblockidle"}),
                    lambda: state.update(native_animation_clocks=[]),
                    lambda: cache[0].update(retirement={"duration": 0, "start_clock": None}),
                    lambda: cache[0].update(retirement={"duration": .5, "start_clock": None}, inactive=True),
                    lambda: cache[0].update(retirement={"duration": .5, "start_clock": 100}),
                    lambda: cache[0].update(retirement={"duration": .5, "start_clock": 20.125 if first else 10.125}, inactive=True),
                    lambda: cache[0].update(inactive=2),
                    lambda: cache[0].update(pose_snapshot={"destination_frame": 0., "tracks": []})]
            for fault in range(14):
                with self.subTest(first=first, fault=fault):
                    state = self.held_block_state()
                    m = state["native_melee_states"][0]
                    view = m["first_person"] if first else m
                    faults(state, view["held_blocks"])[fault]()
                    with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
            state = self.held_block_state(); m = state["native_melee_states"][0]
            view = m["first_person"] if first else m
            held = view["held_blocks"][0]
            view["retiring_sequences"].append({"contact_id": 3, "animation_group": held["animation_group"],
                "animation_time": .125, "sequence_timing": copy.deepcopy(held["sequence_timing"]),
                "retirement": {"duration": .5, "start_clock": None}})
            with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
            state["schema_version"] = 60
            with self.assertRaises(state_io.RuntimeStateError): state_io._upgrade_held_blocks(state)
        payload = state_io.encode_payload(self.held_block_state(0))
        marker = b"handtohandblockidle"
        start = 0; views = 0
        while (at := payload.find(marker, start)) != -1:
            views += 1; tail = at + len(marker)
            for flag in (4, 5, 6, 7, 20, 21, 22):
                bad = bytearray(payload); bad[tail + flag] = 2
                with self.subTest(view=views, flag=flag), self.assertRaises(state_io.RuntimeStateError):
                    state_io.decode_payload(bytes(bad))
            start = tail
        self.assertEqual(views, 2)

    def test_strike58_roundtrip_preserves_independent_pose_and_history_after_body_finishes(self):
        for phase in range(6):
            with self.subTest(phase=phase):
                state = self.first_person_strike_state()
                melee = state["native_melee_states"][0]
                first = melee["first_person"]["strike"]
                if phase == 1:
                    first["sequence_timing"].update(easing=True, ease_start=.25, ease_end=.375)
                    first["pose_snapshot"] = {"destination_frame": 0., "tracks": [{"bone": "Bip01",
                        "translation": [1., 2., 3.], "rotation": [1., 0., 0., 0.], "scale": 1., "priority": 9}]}
                if phase in (2, 3):
                    melee["strike"] = None
                    next(x for x in state["native_actor_values"] if x["actor"] == melee["actor"])["process_action"] = -1
                if phase == 3: first["ordinary_phase"] = 3
                if phase >= 4:
                    identity = state["physical_actions"]["next"]
                    state["physical_actions"]["next"] += 1
                    state["physical_actions"]["pending"].append(identity)
                    state["physical_actions"]["pending"].sort()
                    state["physical_action_owners"].append({"id": identity, "actor": melee["actor"]})
                    state["physical_action_owners"].sort(key=lambda x: x["id"])
                    next(x for x in state["native_actor_values"] if x["actor"] == melee["actor"])["process_action"] = 2
                    for strike in (melee["strike"], first):
                        strike.update(id=identity, contact_committed=False, animation_time=0., ordinary_phase=0,
                            sequence_timing={"easing": True, "offset": 0., "ease_start": None, "last_input": None,
                                             "ease_end": .1, "weighted_time": 0., "output_time": 0.},
                            pose_snapshot={"destination_frame": 0., "tracks": [{"bone": "Bip01", "translation": [1., 2., 3.],
                                "rotation": [1., 0., 0., 0.], "scale": 1., "priority": 9}]})
                    if phase == 5:
                        old = self.first_person_strike_state()["native_melee_states"][0]
                        for owner, old_strike, clock in ((melee, old["strike"], .5),
                                (melee["first_person"], old["first_person"]["strike"], .25)):
                            owner["retiring_sequences"].append({"contact_id": 3, "animation_group": "handtohandattackright",
                                "animation_time": old_strike["animation_time"], "sequence_timing": old_strike["sequence_timing"],
                                "retirement": {"duration": .125, "start_clock": clock}})
                encoded = state_io.encode_payload(state)
                loaded = state_io.decode_payload(encoded)
                self.assertEqual(state_io.encode_payload(loaded), encoded)
                self.assertEqual(loaded["native_melee_states"][0]["first_person"]["strike"]["ordinary_phase"], first["ordinary_phase"])
                self.assertEqual(loaded["native_melee_states"][0]["first_person"]["strike"]["pose_snapshot"], first["pose_snapshot"])

    def test_strike58_rejects_split_identity_replay_bad_pose_and_legacy_history(self):
        def first(s): return s["native_melee_states"][0]["first_person"]["strike"]
        mutations = [lambda s: first(s).update(id=2), lambda s: first(s).update(playback_speed=1.),
                     lambda s: first(s).update(sequence_timing=None), lambda s: first(s).update(contact_committed=False),
                     lambda s: first(s).update(pose_snapshot={"destination_frame": 0., "tracks": []}),
                     lambda s: s.update(schema_version=57)]
        for mutate in mutations:
            state = self.first_person_strike_state()
            mutate(state)
            with self.subTest(mutate=mutate):
                with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        legacy = self.first_person_melee_state()
        before = copy.deepcopy(legacy["native_melee_states"][0]["first_person"])
        state_io._upgrade_first_person_melee(legacy)
        legacy["schema_version"] = 58
        loaded = state_io.decode_payload(state_io.encode_payload(legacy))
        self.assertIsNone(loaded["native_melee_states"][0]["first_person"]["strike"])
        self.assertEqual(loaded["native_melee_states"][0]["first_person"]["clock"], before["clock"])


class SaveEnvelopeAdmissionTests(unittest.TestCase):
    @staticmethod
    def record(name, body):
        return struct.pack("<4sIII", name, len(body), 0, 0) + body

    @staticmethod
    def subrecord(name, value):
        return struct.pack("<4sI", name, len(value)) + value

    def envelope(self, version=4, with_profile=True):
        state = make_state()
        state["schema_version"] = version
        payload = state_io.encode_payload(state)
        native = self.record(b"T4ST", self.subrecord(b"VERS", struct.pack("<I", version))
                             + self.subrecord(b"DATA", payload))
        profile = self.record(b"SAVE", self.subrecord(b"GPRO", b"Oblivion\0")
                              + self.subrecord(b"T4VR", struct.pack("<I", version)))
        opaque = self.record(b"TEST", self.subrecord(b"DATA", b"keep"))
        return (profile if with_profile else b"") + native + opaque

    def test_complete_scan_rejects_duplicate_records_and_corrupt_opaque_tail(self):
        valid = self.envelope()
        records = list(state_io._save_records(valid))
        profile = valid[records[0][0]:records[0][1]]
        native = valid[records[1][0]:records[1][1]]
        corrupt = bytearray(valid)
        struct.pack_into("<I", corrupt, records[2][0] + 20, 5)
        for bad in (valid + native, valid + profile, valid + b"x", valid[:-1], bytes(corrupt),
                    valid + self.record(b"JUNK", b"short")):
            with self.subTest(bad=bad[-32:]), self.assertRaises(state_io.RuntimeStateError):
                state_io._find_runtime_record(bad)
        self.assertEqual(state_io._find_runtime_record(valid)[3], state_io.encode_payload(make_state()))

    def test_versions_profiles_and_subrecord_order_must_match(self):
        valid = self.envelope()
        faults = []
        for tag in (b"T4VR", b"VERS"):
            bad = bytearray(valid)
            struct.pack_into("<I", bad, valid.index(tag) + 8, 3)
            faults.append(bytes(bad))
        faults.append(valid.replace(b"Oblivion\0", b"Morrowind", 1))
        payload = state_io.encode_payload(make_state())
        for body in (
            self.subrecord(b"DATA", payload) + self.subrecord(b"VERS", struct.pack("<I", 4)),
            self.subrecord(b"VERS", struct.pack("<I", 4)) * 2 + self.subrecord(b"DATA", payload),
            self.subrecord(b"VERS", struct.pack("<I", 4)) + self.subrecord(b"DATA", payload)
                + self.subrecord(b"EXTR", b"x")):
            faults.append(self.record(b"T4ST", body))
        for bad in faults:
            with self.subTest(bad=bad[:32]), self.assertRaises(state_io.RuntimeStateError):
                state_io._find_runtime_record(bad)

    def test_promotion_updates_native_profile_tag_and_preserves_unrelated_bytes(self):
        for with_profile in (False, True):
            with tempfile.TemporaryDirectory() as directory:
                source = Path(directory) / "source.omwsave"
                target = Path(directory) / "target.omwsave"
                source.write_bytes(self.envelope(with_profile=with_profile))
                state = state_io.load_save(source)
                state_io.write_save(source, target, state)
                self.assertEqual(state_io.load_save(target)["schema_version"], state_io.CURRENT_VERSION)
                records = list(state_io._save_records(target.read_bytes()))
                opaque = records[-1]
                self.assertEqual(target.read_bytes()[opaque[0]:opaque[1]],
                                 self.record(b"TEST", self.subrecord(b"DATA", b"keep")))
                if with_profile:
                    tag = target.read_bytes().index(b"T4VR")
                    self.assertEqual(struct.unpack_from("<I", target.read_bytes(), tag + 8)[0], state_io.CURRENT_VERSION)
                self.assertEqual(source.read_bytes(), self.envelope(with_profile=with_profile))

    def test_profile_name_uses_same_first_nul_termination_as_cpp(self):
        profile = self.record(b"SAVE", self.subrecord(b"GPRO", b"oblivion\0padding")
                              + self.subrecord(b"T4VR", struct.pack("<I", 4)))
        native = self.envelope(with_profile=False)
        self.assertEqual(state_io._find_runtime_record(profile + native)[3],
                         state_io.encode_payload(make_state()))






class FactionReaction81Tests(unittest.TestCase):
    def state(self):
        state = make_state()
        state["schema_version"] = 81
        state["ai_rng_state"] = 1
        return state

    def test_directed_zero_and_signed_values_round_trip(self):
        state = self.state()
        for value in (0, -100, 30, -(1 << 31), (1 << 31) - 1):
            state["faction_reactions"] = [
                {"from": "content:oblivion.esm:000600", "to": "content:oblivion.esm:000601", "value": value},
                {"from": "content:oblivion.esm:000601", "to": "content:oblivion.esm:000600", "value": 17}]
            wire = state_io.encode_payload(state)
            restored = state_io.decode_payload(wire)
            self.assertEqual(restored["faction_reactions"], state["faction_reactions"])
            self.assertEqual(state_io.encode_payload(restored), wire)
            with self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(wire[:-1])
        state["schema_version"] = 80
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        state.pop("faction_reactions")
        self.assertNotIn("faction_reactions",state_io.decode_payload(state_io.encode_payload(state)))

    def test_invalid_faction_pair_or_duplicate_rejects(self):
        state = self.state()
        good = {"from": "content:oblivion.esm:000600", "to": "content:oblivion.esm:000601", "value": 30}
        for rows in ([good, good], [dict(good, to="dynamic:faction:0000000000000001")],
                     [dict(good, value=True)], [dict(good, value=1 << 31)]):
            state["faction_reactions"] = rows
            with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)




class ProcessAlert82Tests(unittest.TestCase):
    def state(self):
        state = make_state(); state["schema_version"] = 82; state["ai_rng_state"] = 1
        state["native_actor_values"] = [{"actor": state["player"]["reference"],
            "base": "content:oblivion.esm:000007", "owner": 0, "process": 0,
            "values": [[0., None, None, None] for _ in range(72)]}]
        return state

    def test_alert_round_trip_and_legacy_absence(self):
        for process in (0,1):
            for alerted in (None,False,True):
                state = self.state(); owner=state["native_actor_values"][0]
                owner.update(process=process,process_alerted=alerted)
                wire=state_io.encode_payload(state); restored=state_io.decode_payload(wire)
                self.assertEqual(restored["native_actor_values"][0]["process_alerted"],alerted)
                self.assertEqual(state_io.encode_payload(restored),wire)
                state["schema_version"]=81
                if alerted is not None:
                    with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
                else:
                    self.assertNotIn("process_alerted",state_io.decode_payload(state_io.encode_payload(state))["native_actor_values"][0])

    def test_invalid_alert_value_or_presence_rejects(self):
        state=self.state();owner=state["native_actor_values"][0]
        for invalid in (0,1,-1,"true"):
            owner["process_alerted"]=invalid
            with self.assertRaises(state_io.RuntimeStateError):state_io.encode_payload(state)
        owner["process_alerted"]=None; absent=state_io.encode_payload(state)
        owner["process_alerted"]=False; present=state_io.encode_payload(state)
        offset=next(i for i,(a,b) in enumerate(zip(absent,present)) if a!=b)
        for at in (offset,offset+1):
            bad=bytearray(present);bad[at]=2
            with self.assertRaises(state_io.RuntimeStateError):state_io.decode_payload(bad)


class BoundEquipment83Tests(unittest.TestCase):
    def state(self):
        state = make_state(); state["schema_version"] = 83; state["ai_rng_state"] = 1
        actor = "content:oblivion.esm:000a00"
        spell = "content:oblivion.esm:03e91b"
        item = dict(state["player"]["inventory"][0], base="content:oblivion.esm:026274",
                    condition=4190.5, hotkey=-1, equipped_slots=1 << 16,
                    bound_source={"spell": spell, "effect_index": 2})
        displaced = dict(state["player"]["inventory"][0], hotkey=-1, ownership_rank=None,
                         ownership_global="null", extra_scale=None)
        state["references"] = [{"key": actor, "base": "content:oblivion.esm:000800",
            "cell": state["player"]["cell"], "position": [0.] * 6, "enabled": True,
            "deleted": False, "lock_level": 0, "owner": None, "inventory": [item], "custom_state": {}}]
        state["native_bound_abilities"] = [{"actor": actor, "abilities": [
            {"spell": spell, "displaced_inventory": [displaced]}]}]
        return state

    def test_player_bound_inventory_with_auxiliary_reference(self):
        state = self.state()
        player = state["player"]
        reference = state["references"][0]
        reference["key"] = state["native_bound_abilities"][0]["actor"] = player["reference"]
        reference["base"] = "dynamic:player-base:0000000000000001"
        item = reference["inventory"].pop()
        player["inventory"].append(item)

        wire = state_io.encode_payload(state)
        restored = state_io.decode_payload(wire)
        self.assertEqual(restored["player"]["inventory"][-1]["bound_source"], item["bound_source"])
        self.assertEqual(restored["references"][0]["inventory"], [])
        self.assertEqual(state_io.encode_payload(restored), wire)

        reference["inventory"].append(item)
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)
        player["inventory"].pop()
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)

    def test_owned_bound_instance_and_displaced_metadata_round_trip(self):
        state = self.state(); wire = state_io.encode_payload(state)
        restored = state_io.decode_payload(wire)
        self.assertEqual(restored["references"][0]["inventory"][0]["bound_source"],
                         state["references"][0]["inventory"][0]["bound_source"])
        self.assertEqual(restored["references"][0]["inventory"][0]["condition"], 4190.5)
        self.assertEqual(restored["native_bound_abilities"], state["native_bound_abilities"])
        self.assertEqual(state_io.encode_payload(restored), wire)
        state["schema_version"] = 82
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        state["references"][0]["inventory"][0].pop("bound_source")
        state.pop("native_bound_abilities")
        restored = state_io.decode_payload(state_io.encode_payload(state))
        self.assertNotIn("native_bound_abilities", restored)
        self.assertNotIn("bound_source", restored["references"][0]["inventory"][0])

    def test_cpp_bound_owner_fixture_has_independent_wire_tail(self):
        state=self.state(); actor="content:oblivion.esm:000100"
        state["references"][0]["key"]=actor
        state["native_bound_abilities"][0]["actor"]=actor
        displaced={"base":"content:oblivion.esm:026274","count":1,"condition":4190.5,
            "charge":-1.,"equipped_slots":1<<16,"hotkey":-1,"owner":"content:oblivion.esm:000600",
            "remaining_usage_time":-1.,"ownership_rank":None,"ownership_global":"null","extra_scale":None}
        state["native_bound_abilities"][0]["abilities"][0]["displaced_inventory"]=[displaced]
        wire=state_io.encode_payload(state)
        self.assertTrue(wire.endswith(bytes.fromhex("010000001b000000636f6e74656e743a6f626c6976696f6e2e65736d3a303030313030010000001b000000636f6e74656e743a6f626c6976696f6e2e65736d3a303365393162010000001b000000636f6e74656e743a6f626c6976696f6e2e65736d3a3032363237340100000000f48245000080bf00000100ff1b000000636f6e74656e743a6f626c6976696f6e2e65736d3a303030363030000080bf00040000006e756c6c00")))
        self.assertIn(bytes.fromhex("011b000000636f6e74656e743a6f626c6976696f6e2e65736d3a30336539316202000000"),wire)

    def test_bound_source_corruption_or_orphan_ownership_rejected(self):
        for case in range(8):
            with self.subTest(case=case):
                state = self.state(); item=state["references"][0]["inventory"][0]
                owners=state["native_bound_abilities"]
                if case==0: item["count"]=2
                if case==1: item["bound_source"]["effect_index"]=-1
                if case==2: item["bound_source"]["spell"]="dynamic:spell:0000000000000001"
                if case==3: owners.clear()
                if case==4: state["references"][0]["inventory"].append(dict(item, equipped_slots=0))
                if case==5: owners[0]["abilities"].append(copy.deepcopy(owners[0]["abilities"][0]))
                if case==6: owners[0]["abilities"][0]["displaced_inventory"]=[item]
                if case==7: owners[0]["actor"]="content:oblivion.esm:00dead"
                with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        wire=state_io.encode_payload(self.state())
        for n in [1,4,10]:
            with self.assertRaises(state_io.RuntimeStateError):state_io.decode_payload(wire[:-n])


if __name__ == "__main__":
    unittest.main()


class EssentialBase84Tests(unittest.TestCase):
    def test_flag_only_and_combined_base_state_round_trip_and_reject_downgrade(self):
        for kind in (0, 1):
            for essential in (False, True):
                for values in ([], [[8, 0, 100]]):
                    state = make_state()
                    state.update(schema_version=84, ai_rng_state=1)
                    base = dict(base="content:oblivion.esm:000800", kind=kind,
                                values=values, essential=essential)
                    state["native_actor_bases"] = [base]
                    wire = state_io.encode_payload(state)
                    restored = state_io.decode_payload(wire)
                    self.assertEqual(restored["native_actor_bases"], [base])
                    self.assertEqual(state_io.encode_payload(restored), wire)
                    state["schema_version"] = 83
                    with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
                    base.pop("essential")
                    if values:
                        legacy = state_io.decode_payload(state_io.encode_payload(state))
                        self.assertNotIn("essential", legacy["native_actor_bases"][0])
                    else:
                        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)

    def test_invalid_flag_and_corrupt_wire_reject_without_accepting_integer_bool(self):
        state = make_state(); state.update(schema_version=84, ai_rng_state=1)
        base = dict(base="content:oblivion.esm:000800", kind=0, values=[], essential=False)
        state["native_actor_bases"] = [base]
        for invalid in (0, 1, "true", -1):
            base["essential"] = invalid
            with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        base["essential"] = False
        wire = state_io.encode_payload(state)
        key = base["base"].encode()
        offset = wire.index(key) + len(key) + 5
        for invalid in (3, 255):
            corrupt = bytearray(wire); corrupt[offset] = invalid
            with self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(bytes(corrupt))


class TrapContact86Tests(unittest.TestCase):
    def make_state(self):
        state = AnimatedReference85Tests.make_state(self)
        state["schema_version"] = 86
        state["native_trap_contacts"] = [{
            "reference": state["native_animated_references"][0]["reference"],
            "body_record": 13, "actor": state["player"]["reference"]}]
        return state

    def test_roundtrip_and_legacy_absence(self):
        state = self.make_state()
        encoded = state_io.encode_payload(state)
        decoded = state_io.decode_payload(encoded)
        self.assertEqual(decoded["native_trap_contacts"], state["native_trap_contacts"])
        self.assertEqual(state_io.encode_payload(decoded), encoded)
        state["schema_version"] = 85
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        state["native_trap_contacts"] = []
        self.assertNotIn("native_trap_contacts", state_io.decode_payload(state_io.encode_payload(state)))

    def test_flora_phantom_owner_roundtrip_without_movable_graph(self):
        state = self.make_state()
        reference = state["native_trap_contacts"][0]["reference"]
        owner = next(r for r in state["references"] if r["key"] == reference)
        owner["enabled"] = True
        owner["custom_state"]["record_type"] = int.from_bytes(b"FLOR", "little") | 0x00800000
        state["native_animated_references"] = []
        wire = state_io.encode_payload(state)
        restored = state_io.decode_payload(wire)
        self.assertEqual(restored["native_trap_contacts"], state["native_trap_contacts"])
        self.assertEqual(state_io.encode_payload(restored), wire)
        for field, value in (("enabled", False), ("deleted", True)):
            invalid = copy.deepcopy(state)
            next(r for r in invalid["references"] if r["key"] == reference)[field] = value
            with self.subTest(field=field), self.assertRaises(state_io.RuntimeStateError):
                state_io.encode_payload(invalid)
        owner["custom_state"]["record_type"] = int.from_bytes(b"ACTI", "little") | 0x00800000
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)
        owner["custom_state"]["native.trap.phantom"] = True
        self.assertEqual(state_io.decode_payload(state_io.encode_payload(state))["native_trap_contacts"],
                         state["native_trap_contacts"])

    def test_flora_metadata_does_not_relax_existing_movable_body_checks(self):
        state = self.make_state()
        reference = state["native_trap_contacts"][0]["reference"]
        next(r for r in state["references"] if r["key"] == reference)["custom_state"]["record_type"] = (
            int.from_bytes(b"FLOR", "little") | 0x00800000)
        state["native_trap_contacts"][0]["body_record"] = 999
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)

    def test_rejects_dangling_duplicate_and_invalid_contact(self):
        edits = [lambda s: s["native_trap_contacts"][0].update(reference="content:oblivion.esm:000999"),
                 lambda s: s["native_trap_contacts"][0].update(actor="content:oblivion.esm:000999"),
                 lambda s: s["native_trap_contacts"][0].update(body_record=999),
                 lambda s: s["native_trap_contacts"][0].update(body_record=True),
                 lambda s: s["native_trap_contacts"].append(copy.deepcopy(s["native_trap_contacts"][0]))]
        for edit in edits:
            with self.subTest(edit=edit):
                state = self.make_state(); edit(state)
                with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        state = self.make_state()
        for body, mode in zip(state["native_animated_references"][0]["bodies"], (1, 7)):
            body["native_motion"] = mode
            body["linear_velocity"] = [0.] * 3
            body["native_packed_velocity"] = {"linear": [0.] * 4, "angular": [0.] * 4}
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)


class AnimatedReference85Tests(unittest.TestCase):
    def test_fixed_anchor_motion_roundtrip(self):
        state = self.make_state()
        bodies = state["native_animated_references"][0]["bodies"]
        for body, motion in zip(bodies, (7, 1)):
            body["linear_velocity"] = [0.] * 3
            body["native_packed_velocity"] = {"linear": [0.] * 4, "angular": [0.] * 4}
            body["native_motion"] = motion
        encoded = state_io.encode_payload(state)
        decoded = state_io.decode_payload(encoded)
        self.assertEqual(decoded["native_animated_references"], state["native_animated_references"])
        self.assertEqual(state_io.encode_payload(decoded), encoded)

    def make_state(self):
        state = make_state()
        state.update(schema_version=85, ai_rng_state=1)
        reference = {"key": "content:oblivion.esm:03e31c", "base": "content:oblivion.esm:026bf4",
                     "cell": state["player"]["cell"], "enabled": True, "deleted": False,
                     "position": [0.] * 6, "owner": None, "lock_level": 0, "inventory": [], "custom_state": {}}
        state["references"].append(reference)
        state["native_animated_references"] = [{"reference": reference["key"], "base": reference["base"],
            "model": "dungeons/chargen/wall.nif", "asset_hash": "00112233445566778899aabbccddeeff",
            "bodies": [{"record": 12+i, "node_record": 8+i,
                "rotation": [1., 0., 0., 0., 1., 0., 0., 0., 1.], "position": [float(i), -0., -800.],
                "linear_velocity": [1., 2., -3.], "angular_velocity": [0., 0., 0.]} for i in range(2)]}]
        return state

    def test_roundtrip_and_legacy_absence(self):
        state = self.make_state()
        encoded = state_io.encode_payload(state)
        decoded = state_io.decode_payload(encoded)
        self.assertEqual(decoded["native_animated_references"], state["native_animated_references"])
        self.assertEqual(decoded["native_actor_ragdolls"], [])
        self.assertEqual(math.copysign(1., decoded["native_animated_references"][0]["bodies"][0]["position"][1]), -1.)
        self.assertEqual(state_io.encode_payload(decoded), encoded)
        state["schema_version"] = 84
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        del state["native_animated_references"]
        self.assertNotIn("native_animated_references", state_io.decode_payload(state_io.encode_payload(state)))

    def test_rejects_missing_mismatched_duplicate_and_actor_owners(self):
        state = self.make_state()
        edits = [lambda s: s["references"].clear(),
                 lambda s: s["native_animated_references"][0].update(base="content:oblivion.esm:000999"),
                 lambda s: s["native_animated_references"].append(copy.deepcopy(s["native_animated_references"][0])),
                 lambda s: s["native_animated_references"][0].update(reference=s["player"]["reference"]),
                 lambda s: s["native_animated_references"][0]["bodies"][1].update(record=12)]
        for edit in edits:
            invalid = copy.deepcopy(state); edit(invalid)
            with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(invalid)

class SpellCast87Tests(unittest.TestCase):
    def make_state(self):
        state = make_state(); state['schema_version'] = 87; state['ai_rng_state'] = 1
        actor = state['player']['reference']; base = 'content:oblivion.esm:000007'
        state['native_actor_values'] = [{'actor': actor, 'base': base, 'owner': 0, 'process': 0,
            'values': [[0., None, None, None] for _ in range(72)]}]
        state['native_actor_life'] = [{'actor': actor, 'base': base, 'phase': 0,
            'recovery_remaining': 0., 'killer': 'null'}]
        state['native_spell_casts'] = [{'actor': actor, 'spell': 'content:oblivion.esm:000136',
            'animation_group': 'onehandcastself', 'cost': 19., 'elapsed': .25,
            'release_time': .375, 'duration': 1.25, 'released': False}]
        return state

    def test_pending_and_released_roundtrip_and_legacy_absence(self):
        for released in (False, True):
            state = self.make_state(); cast = state['native_spell_casts'][0]
            cast.update(released=released, elapsed=.5 if released else .25)
            wire = state_io.encode_payload(state); decoded = state_io.decode_payload(wire)
            self.assertEqual(decoded['native_spell_casts'], state['native_spell_casts'])
            self.assertEqual(state_io.encode_payload(decoded), wire)
            corrupt = wire[:-1] + bytes([2])
            with self.assertRaises(state_io.RuntimeStateError): state_io.decode_payload(corrupt)
        state['schema_version'] = 86
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        state['native_spell_casts'] = []
        self.assertNotIn('native_spell_casts', state_io.decode_payload(state_io.encode_payload(state)))

    def test_rejects_replaying_and_dangling_casts(self):
        for edit in [dict(released=True), dict(elapsed=.5), dict(release_time=0), dict(duration=.1),
                     dict(cost=float('inf')), dict(cost=-1), dict(animation_group=''),
                     dict(spell='null'), dict(actor='content:oblivion.esm:000999')]:
            with self.subTest(edit=edit):
                state = self.make_state(); state['native_spell_casts'][0].update(edit)
                with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        state = self.make_state(); state['native_actor_life'] = []
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)
        state = self.make_state(); state['native_spell_casts'] *= 2
        with self.assertRaises(state_io.RuntimeStateError): state_io.encode_payload(state)

class MagicProjectile88Tests(unittest.TestCase):
    def make_state(self):
        state = SpellCast87Tests().make_state()
        state['schema_version'] = 88
        state['native_spell_casts'] = []
        state['next_magic_projectile'] = 10
        state['native_magic_projectiles'] = [{'id': 9, 'caster': state['player']['reference'],
            'source': 'content:oblivion.esm:066c42', 'cell': state['player']['cell'],
            'effect_code': int.from_bytes(b'SHDG', 'little'), 'magnitude': 5.,
            'position': [3., 4., 5.], 'velocity': [0., 2000., 0.], 'distance': 250.,
            'maximum_distance': 10000., 'model': 'MagicEffects/shockbolt.nif'}]
        return state

    def test_captured_soul_staff_flight_keeps_duration_in_the_source(self):
        state = self.make_state()
        state["schema_version"] = 135
        flight = state["native_magic_projectiles"][0]
        flight.update(effect_code=int.from_bytes(b"STRP", "little"), magnitude=0.)
        decoded = state_io.decode_payload(state_io.encode_payload(state))
        self.assertEqual(decoded["native_magic_projectiles"], [flight])
        for field, value in (("magnitude", 1.), ("target", flight["source"]), ("caster", flight["source"])):
            state["native_magic_projectiles"] = [{**flight, field: value}]
            with self.assertRaises(state_io.RuntimeStateError):
                state_io.encode_payload(state)
        state["native_magic_projectiles"] = [flight]
        state["schema_version"] = 134
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)

    def test_crafted_cast_and_flight_require_an_owned_shared_spell(self):
        key = "dynamic:shared-item:0000000000000001"
        for flight in (True, False):
            state = self.make_state() if flight else SpellCast87Tests().make_state()
            state["schema_version"] = 134
            if flight:
                state["native_magic_projectiles"][0].update(source=key, effect_code=int.from_bytes(b"SPEL", "little"))
            else:
                state["native_spell_casts"][0]["spell"] = key
            for owners in ({}, {key: False}, {"dynamic:reference:0000000000000001": True}):
                state["player_spell_overrides"] = owners
                with self.assertRaises(state_io.RuntimeStateError):
                    state_io.encode_payload(state)
            state["player_spell_overrides"] = {key: True}
            wire = state_io.encode_payload(state)
            self.assertEqual(state_io.encode_payload(state_io.decode_payload(wire)), wire)
            state["schema_version"] = 133
            with self.assertRaises(state_io.RuntimeStateError):
                state_io.encode_payload(state)

    def test_marker_recipient_and_scroll_flight(self):
        state = self.make_state()
        state["schema_version"] = 132
        flight = state["native_magic_projectiles"][0]
        for code in (b"FOSP", b"FRDG"):
            flight["effect_code"] = int.from_bytes(code, "little")
            self.assertEqual(state_io.decode_payload(state_io.encode_payload(state))["native_magic_projectiles"], [flight])
        marker = "content:example.esp:000909"
        state["references"].append(dict(key=marker, base="content:example.esp:000910", cell=state["player"]["cell"],
            enabled=True, deleted=False, position=[0.] * 6, lock_level=0, owner=None, inventory=[], custom_state={}))
        flight.update(caster=marker, target=state["player"]["reference"], effect_code=int.from_bytes(b"SHDG", "little"))
        self.assertEqual(state_io.decode_payload(state_io.encode_payload(state))["native_magic_projectiles"], [flight])
        flight["target"] = marker
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)

    def test_charm_projectile_keeps_effect_identity_and_exact_wire_roundtrip(self):
        state = self.make_state()
        projectile = state['native_magic_projectiles'][0]
        projectile.update(source='content:oblivion.esm:047add',
            effect_code=int.from_bytes(b'CHRM', 'little'), magnitude=30.,
            model='MagicEffects/illusion.NIF')
        payload = state_io.encode_payload(state)
        decoded = state_io.decode_payload(payload)
        self.assertEqual(decoded['native_magic_projectiles'], state['native_magic_projectiles'])
        self.assertEqual(state_io.encode_payload(decoded), payload)

    def test_flight_roundtrip_and_old_version_absence(self):
        state = self.make_state()
        decoded = state_io.decode_payload(state_io.encode_payload(state))
        self.assertEqual(decoded['native_magic_projectiles'], state['native_magic_projectiles'])
        self.assertEqual(decoded['next_magic_projectile'], 10)
        state['schema_version'] = 87
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)
        state['next_magic_projectile'] = 1
        state['native_magic_projectiles'] = []
        self.assertNotIn('native_magic_projectiles', state_io.decode_payload(state_io.encode_payload(state)))

    def test_voice_of_sheogorath_flight_keeps_the_player_enchantment_binding(self):
        state = self.make_state()
        projectile = state['native_magic_projectiles'][0]
        projectile.update(source='content:oblivion.esm:04fd0b', effect_code=int.from_bytes(b'SEFF', 'little'),
                          magnitude=0., model='MagicEffects/soulTrap.NIF')
        decoded = state_io.decode_payload(state_io.encode_payload(state))
        self.assertEqual(decoded['native_magic_projectiles'], state['native_magic_projectiles'])
        projectile['source'] = 'content:oblivion.esm:070483'
        state_io.encode_payload(state)
        projectile["magnitude"] = 1.
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)

    def test_reused_identity_dangling_caster_and_invalid_flight_are_rejected(self):
        for edit in [{'id': 10}, {'caster': 'content:oblivion.esm:000999'},
                     {'velocity': [0., 0., 0.]}, {'position': [float('nan'), 0., 0.]},
                     {'magnitude': -1.}, {'distance': 10001.}, {'model': ''},
                     {'effect_code': int.from_bytes(b'REHE', 'little')}]:
            with self.subTest(edit=edit):
                state = self.make_state(); state['native_magic_projectiles'][0].update(edit)
                with self.assertRaises(state_io.RuntimeStateError):
                    state_io.encode_payload(state)
        state = self.make_state(); state['native_magic_projectiles'] *= 2
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)


class DailyPackage89Tests(unittest.TestCase):
    def make_state(self):
        state = make_m14_state()
        state['schema_version'] = 89
        state['daily_package_completions'] = [{'actor': state['actor_ai'][0]['actor'],
            'package': 'content:oblivion.esm:04f201', 'day': [433, 7, 28, 0]}]
        return state

    def test_roundtrip_and_legacy_absence(self):
        state = self.make_state()
        payload = state_io.encode_payload(state)
        decoded = state_io.decode_payload(payload)
        self.assertEqual(decoded['daily_package_completions'], state['daily_package_completions'])
        self.assertEqual(state_io.encode_payload(decoded), payload)
        state['schema_version'] = 88
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)
        state['daily_package_completions'] = []
        self.assertNotIn('daily_package_completions', state_io.decode_payload(state_io.encode_payload(state)))

    def test_invalid_owner_package_day_and_duplicate_are_rejected(self):
        for edit in [{'actor': 'content:oblivion.esm:000999'}, {'actor': []},
                     {'package': 'null'}, {'package': 'dynamic:pack:0000000000000001'},
                     {'day': [433, 1, 31, 0]}, {'day': [433, 7, 28, 1]}, {'day': None}]:
            with self.subTest(edit=edit):
                state = self.make_state(); state['daily_package_completions'][0].update(edit)
                with self.assertRaises(state_io.RuntimeStateError):
                    state_io.encode_payload(state)
        state = self.make_state(); state['daily_package_completions'] *= 2
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)

class FactionBase90Tests(unittest.TestCase):
    def make_state(self):
        state = make_state()
        state.update(schema_version=90, ai_rng_state=1)
        state['native_actor_bases'] = [{'base': 'content:oblivion.esm:000800',
            'kind': 0, 'values': [], 'essential': None,
            'factions': [['content:oblivion.esm:000803', -128],
                         ['content:oblivion.esm:000801', 127],
                         ['content:oblivion.esm:000802', -1]]}]
        return state

    def test_order_rank_empty_and_legacy_roundtrip(self):
        state = self.make_state()
        for factions in [state['native_actor_bases'][0]['factions'], []]:
            state['native_actor_bases'][0]['factions'] = factions
            payload = state_io.encode_payload(state)
            decoded = state_io.decode_payload(payload)
            self.assertEqual(decoded['native_actor_bases'], state['native_actor_bases'])
            self.assertEqual(state_io.encode_payload(decoded), payload)
            state['schema_version'] = 89
            with self.assertRaises(state_io.RuntimeStateError):
                state_io.encode_payload(state)
            state.update(schema_version=90, ai_rng_state=1)
        state['schema_version'] = 89
        state['native_actor_bases'][0].update(factions=None, essential=False)
        decoded = state_io.decode_payload(state_io.encode_payload(state))
        self.assertNotIn('factions', decoded['native_actor_bases'][0])
        decoded['schema_version'] = 90
        self.assertIsNone(state_io.decode_payload(state_io.encode_payload(decoded))['native_actor_bases'][0]['factions'])

    def test_invalid_and_duplicate_memberships_reject(self):
        for factions in [[['null', 1]], [['dynamic:faction:0000000000000001', 1]],
                         [['content:oblivion.esm:000801', 128]],
                         [['content:oblivion.esm:000801', True]],
                         [['content:oblivion.esm:000801', -129]],
                         [['content:oblivion.esm:000801', 1]] * 2]:
            state = self.make_state(); state['native_actor_bases'][0]['factions'] = factions
            with self.subTest(factions=factions), self.assertRaises(state_io.RuntimeStateError):
                state_io.encode_payload(state)

class PackageWaiting91Tests(unittest.TestCase):
    def make_state(self):
        state = make_state()
        state.update(schema_version=91, ai_rng_state=1,
            package_waiting=[{'package': 'content:oblivion.esm:0292f9', 'waiting': True},
                             {'package': 'content:oblivion.esm:0292fa', 'waiting': False}])
        return state

    def test_roundtrip_false_override_legacy_and_malformed_flags(self):
        state = self.make_state()
        payload = state_io.encode_payload(state)
        decoded = state_io.decode_payload(payload)
        self.assertEqual(decoded['package_waiting'], state['package_waiting'])
        self.assertEqual(state_io.encode_payload(decoded), payload)
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.decode_payload(payload[:-1] + b'\x02')
        state['schema_version'] = 90
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)
        state['package_waiting'] = []
        self.assertNotIn('package_waiting', state_io.decode_payload(state_io.encode_payload(state)))

    def test_rejects_invalid_and_duplicate_package_overrides(self):
        for entry in [{'package': 'null', 'waiting': True},
                      {'package': 'dynamic:package:0000000000000001', 'waiting': True},
                      {'package': 'content:oblivion.esm:0292f9', 'waiting': 1}]:
            state = self.make_state(); state['package_waiting'] = [entry]
            with self.assertRaises(state_io.RuntimeStateError):
                state_io.encode_payload(state)
        state = self.make_state(); state['package_waiting'] *= 2
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)


class QuestJournalStateTests(unittest.TestCase):
    def test_script_completion_is_independent_of_running_and_stage(self):
        state = make_state()
        state.update(schema_version=state_io.CURRENT_VERSION, ai_rng_state=1)
        quest = state["quests"][0]
        quest["completed"] = True
        for running in (False, True):
            quest["running"] = running
            with self.subTest(running=running):
                self.assertEqual(state_io.decode_payload(state_io.encode_payload(state))["quests"], [quest])
        state["schema_version"] = 121
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)
        del quest["completed"]
        self.assertEqual(state_io.decode_payload(state_io.encode_payload(state))["quests"], [quest])

    def test_earned_entry_identity_and_order_round_trip(self):
        state = make_state()
        state.update(schema_version=107, ai_rng_state=1)
        quest = {
            "quest": "content:oblivion.esm:027815",
            "stage": 100,
            "running": False,
            "completed_stages": [60, 100],
            "journal": [
                {"stage": 100, "entries": [2], "unresolved": False},
                {"stage": 60, "entries": [], "unresolved": True},
            ],
        }
        state["quests"] = [quest]
        self.assertEqual(state_io.decode_payload(state_io.encode_payload(state))["quests"], [quest])
        for bad in ({"stage": 90}, {"entries": [2, 2]}, {"entries": [2, 1]}, {"unresolved": 1}):
            invalid = copy.deepcopy(state)
            invalid["quests"][0]["journal"][0].update(bad)
            with self.subTest(bad=bad), self.assertRaises(state_io.RuntimeStateError):
                state_io.encode_payload(invalid)
        state["schema_version"] = 106
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)
        del quest["journal"]
        self.assertEqual(state_io.decode_payload(state_io.encode_payload(state))["quests"], [quest])


class ActorBaseNameAndLevelTests(unittest.TestCase):
    def test_independent_overrides_and_legacy_format(self):
        for fields in ({"full_name": "Martin"}, {"level": [1, True, 1, 0]},
                       {"full_name": "", "level": [-2, True, 3, 150]}):
            with self.subTest(fields=fields):
                state = make_state()
                state.update(schema_version=108, ai_rng_state=1)
                state["native_actor_bases"] = [{"base": "content:oblivion.esm:023f2a", "kind": 0,
                    "values": [], "essential": None, "factions": None, **fields}]
                payload = state_io.encode_payload(state)
                restored = state_io.decode_payload(payload)
                self.assertEqual(restored["native_actor_bases"], state["native_actor_bases"])
                self.assertEqual(state_io.encode_payload(restored), payload)
                state["schema_version"] = 107
                with self.assertRaises(state_io.RuntimeStateError):
                    state_io.encode_payload(state)


class PlayerScriptedAbilityTests(unittest.TestCase):
    def test_scripted_ability_ownership(self):
        state = make_state()
        spell = "content:oblivion.esm:0c5988"
        state.update(schema_version=114, ai_rng_state=1, player_scripted_abilities=[spell])
        payload = state_io.encode_payload(state)
        self.assertEqual(state_io.decode_payload(payload)["player_scripted_abilities"], [spell])
        for invalid in ([spell, spell], ["null"], ["dynamic:player:0000000000000001"]):
            with self.subTest(invalid=invalid), self.assertRaises(state_io.RuntimeStateError):
                state_io.encode_payload(dict(state, player_scripted_abilities=invalid))
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(dict(state, schema_version=113))

    def test_spellbook_additions_and_removals_round_trip(self):
        state = make_state()
        overrides = {"content:oblivion.esm:01ceed": True, "content:oblivion.esm:000a97": False}
        state.update(schema_version=118, ai_rng_state=1, player_spell_overrides=overrides)
        payload = state_io.encode_payload(state)
        self.assertEqual(state_io.decode_payload(payload)["player_spell_overrides"], overrides)
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.decode_payload(payload[:-1] + b"\x02")
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(dict(state, schema_version=117))


class PlayerFactionFlagTests(unittest.TestCase):
    def test_faction_flags_preserve_explicit_clear_and_reject_unowned_bits(self):
        state = make_state()
        flags = {"content:oblivion.esm:024164": 0x18, "content:oblivion.esm:03ab39": 0}
        state.update(schema_version=123, ai_rng_state=1, player_faction_flags=flags)
        payload = state_io.encode_payload(state)
        restored = state_io.decode_payload(payload)
        self.assertEqual(restored["player_faction_flags"], flags)
        self.assertEqual(state_io.encode_payload(restored), payload)
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.decode_payload(payload[:-1] + b"\x01")
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(dict(state, schema_version=122))


class ItemValueStateTests(unittest.TestCase):
    def test_item_values_require_content_bases_and_preserve_zero(self):
        state = make_state()
        key = "content:oblivion.esm:000456"
        values = {key: 0, "content:oblivion.esm:000234": 123}
        state.update(schema_version=137, ai_rng_state=1, item_values=values)
        data = state_io.encode_payload(state)
        self.assertEqual(state_io.decode_payload(data)["item_values"], values)
        for invalid in ({key: -1}, {key: False}, {key: 2**31}, {"dynamic:player:0000000000000001": 0}):
            with self.subTest(invalid=invalid), self.assertRaises(state_io.RuntimeStateError):
                state_io.encode_payload(dict(state, item_values=invalid))
        state["schema_version"] = 136
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)
        del state["item_values"]
        self.assertNotIn("item_values", state_io.decode_payload(state_io.encode_payload(state)))


class CellDisplayNameTests(unittest.TestCase):
    def test_display_names_round_trip_and_reject_legacy_or_invalid_names(self):
        state = make_state()
        cell = "content:oblivion.esm:000456"
        names = {cell: "The Bought Room", "content:oblivion.esm:000234": ""}
        state.update(schema_version=139, ai_rng_state=1, cell_display_names=names)
        payload = state_io.encode_payload(state)
        restored = state_io.decode_payload(payload)
        self.assertEqual(restored["cell_display_names"], names)
        self.assertEqual(state_io.encode_payload(restored), payload)
        for invalid in ({cell: None}, {cell: "Bad\0name"}, {"dynamic:player:0000000000000001": "Name"}):
            with self.subTest(invalid=invalid), self.assertRaises(state_io.RuntimeStateError):
                state_io.encode_payload(dict(state, cell_display_names=invalid))
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(dict(state, schema_version=138))


class QuestBookStateTests(unittest.TestCase):
    def test_base_flags_round_trip_and_legacy_admission(self):
        state = make_state()
        state.update(schema_version=110, ai_rng_state=1)
        flags = {"content:oblivion.esm:022b07": False, "content:oblivion.esm:022b06": True}
        state["quest_book_flags"] = flags
        payload = state_io.encode_payload(state)
        self.assertEqual(state_io.decode_payload(payload)["quest_book_flags"], flags)
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.decode_payload(payload[:-1] + b"\x02")
        state["schema_version"] = 109
        with self.assertRaises(state_io.RuntimeStateError):
            state_io.encode_payload(state)
        with self.assertRaises(state_io.RuntimeStateError):
            state_io._upgrade_quest_books(state)
        del state["quest_book_flags"]
        legacy = state_io.decode_payload(state_io.encode_payload(state))
        state_io._upgrade_quest_books(legacy)
        self.assertEqual(legacy["quest_book_flags"], {})


class PlayerFurnitureStateTests(unittest.TestCase):
    def make_seated(self):
        state = make_state(); state["schema_version"] = 106; state["ai_rng_state"] = 1
        ref = {"key": "content:oblivion.esm:06efc7", "base": "content:oblivion.esm:02c46d",
               "cell": state["player"]["cell"], "position": [0.] * 6,
               "enabled": True, "deleted": False, "owner": None, "lock_level": 0, "inventory": [], "custom_state": {}}
        state["references"] = [ref]
        state["native_player_furniture"] = {
            "reference": ref["key"], "base": ref["base"], "cell": ref["cell"],
            "placement": ref["position"].copy(), "scale": 1., "marker": 2, "phase": 3, "elapsed": .375, "look_yaw": .25,
            "actor_model": "characters/_male/skeleton.nif", "model_hash": "a" * 32, "clip_hashes": ["b" * 32] * 3}
        return state

    def test_owned_phases_and_absent_legacy_round_trip(self):
        state = self.make_seated()
        for phase in (2, 3, 4):
            state["native_player_furniture"]["phase"] = phase
            self.assertEqual(state_io.decode_payload(state_io.encode_payload(state))["native_player_furniture"],
                             state["native_player_furniture"])
        state.pop("native_player_furniture"); state["schema_version"] = 105
        self.assertNotIn("native_player_furniture", state_io.decode_payload(state_io.encode_payload(state)))

    def test_rejects_invalid_owner_clock_phase_and_asset(self):
        state = self.make_seated()
        for key, value in (("base", "content:oblivion.esm:000001"), ("phase", 1), ("marker", 30),
                           ("elapsed", math.nan), ("scale", 0), ("clip_hashes", ["b" * 32]),
                           ("placement", [1.] * 6)):
            bad = copy.deepcopy(state); bad["native_player_furniture"][key] = value
            with self.subTest(key=key), self.assertRaises(state_io.RuntimeStateError):
                state_io.encode_payload(bad)
        for key, value in (("enabled", False), ("deleted", True)):
            bad = copy.deepcopy(state); bad["references"][0][key] = value
            with self.subTest(key=key), self.assertRaises(state_io.RuntimeStateError):
                state_io.encode_payload(bad)
