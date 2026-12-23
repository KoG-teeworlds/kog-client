import json
import sys
import tempfile
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(HERE))

from journey.model import ActionKind, Capability, ClientKind, JourneyError, Reason, ServerKind, Status, load
from journey.runner import capabilities


class JourneyFileTest(unittest.TestCase):
    def test_the_shipped_journey_loads(self) -> None:
        journey = load(HERE / "journey.json")
        ids = [step.id for step in journey.steps]
        self.assertEqual(len(ids), len(set(ids)))
        self.assertIn("login", ids)
        login = next(step for step in journey.steps if step.id == "login")
        self.assertEqual(login.requires, (Capability.DEV_ACCOUNT,))
        self.assertTrue(login.skip_note)

    def test_every_checkpoint_has_a_baseline_for_each_client(self) -> None:
        journey = load(HERE / "journey.json")
        for step in journey.steps:
            for action in step.actions:
                if action.kind is not ActionKind.CHECKPOINT:
                    continue
                for client in ClientKind:
                    if client is ClientKind.DDNET and Capability.JOURNEY_COMMANDS in step.requires:
                        continue
                    self.assertTrue((HERE / "baselines" / client.value / f"{action.name}.png").is_file(), f"{client.value}/{action.name}")

    def test_unknown_key_is_refused(self) -> None:
        raw = json.loads((HERE / "journey.json").read_text())
        raw["steps"][0]["tmieout"] = 3
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "j.json"
            path.write_text(json.dumps(raw))
            with self.assertRaises(JourneyError):
                load(path)

    def test_capabilities_follow_the_run(self) -> None:
        self.assertEqual(capabilities(ClientKind.DDNET, ServerKind.DDNET), frozenset())
        self.assertEqual(
            capabilities(ClientKind.KOG, ServerKind.KOG),
            {Capability.KOG_CLIENT, Capability.JOURNEY_COMMANDS, Capability.KOG_SERVER},
        )

    def test_results_have_closed_vocabularies(self) -> None:
        self.assertEqual({s.value for s in Status}, {"passed", "failed", "skipped"})
        self.assertIn(Reason.NEEDS_DEV_ACCOUNT, set(Reason))


if __name__ == "__main__":
    unittest.main()
