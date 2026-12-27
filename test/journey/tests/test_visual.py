import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from PIL import Image, ImageDraw

from journey.model import Reason, Rect, VisualPolicy
from journey.visual import compare

POLICY = VisualPolicy(pixel_tolerance=24, max_diff_fraction=0.003, blur=1.0)


def picture(path: Path, size: tuple[int, int] = (320, 180), square: tuple[int, int, int, int] | None = None) -> Path:
    image = Image.new("RGB", size, (30, 30, 50))
    draw = ImageDraw.Draw(image)
    draw.rectangle((20, 20, 120, 60), fill=(240, 100, 30))
    if square is not None:
        draw.rectangle(square, fill=(20, 200, 60))
    image.save(path)
    return path


class CompareTest(unittest.TestCase):
    def setUp(self) -> None:
        self._dir = tempfile.TemporaryDirectory()
        self.dir = Path(self._dir.name)
        self.addCleanup(self._dir.cleanup)

    def test_same_picture_passes(self) -> None:
        a, b = picture(self.dir / "a.png"), picture(self.dir / "b.png")
        verdict = compare(a, b, self.dir / "diff.png", POLICY)
        self.assertTrue(verdict.passed)
        self.assertEqual(verdict.differing, 0)
        self.assertFalse((self.dir / "diff.png").exists())

    def test_deliberate_change_fails_and_writes_the_diff(self) -> None:
        base = picture(self.dir / "base.png")
        changed = picture(self.dir / "changed.png", square=(200, 100, 260, 150))
        verdict = compare(changed, base, self.dir / "diff.png", POLICY)
        self.assertFalse(verdict.passed)
        self.assertEqual(verdict.reason, Reason.VISUAL_DIFF)
        with Image.open(self.dir / "diff.png") as diff:
            self.assertEqual(diff.size, (320, 180))
            self.assertEqual(diff.getpixel((230, 125)), (255, 32, 32))

    def test_small_noise_below_tolerance_passes(self) -> None:
        base = picture(self.dir / "base.png")
        with Image.open(base) as image:
            noisy = image.copy()
        ImageDraw.Draw(noisy).rectangle((200, 100, 260, 150), fill=(40, 40, 60))
        noisy.save(self.dir / "noisy.png")
        self.assertTrue(compare(self.dir / "noisy.png", base, self.dir / "diff.png", POLICY).passed)

    def test_ignored_rectangle_does_not_count(self) -> None:
        base = picture(self.dir / "base.png")
        changed = picture(self.dir / "changed.png", square=(200, 100, 260, 150))
        verdict = compare(changed, base, self.dir / "diff.png", POLICY, ignore=(Rect(190, 90, 90, 80),))
        self.assertTrue(verdict.passed)

    def test_per_checkpoint_limit(self) -> None:
        base = picture(self.dir / "base.png")
        changed = picture(self.dir / "changed.png", square=(200, 100, 220, 110))
        self.assertFalse(compare(changed, base, self.dir / "diff.png", POLICY).passed)
        self.assertTrue(compare(changed, base, self.dir / "diff.png", POLICY, max_diff_fraction=0.05).passed)

    def test_size_mismatch_is_its_own_reason(self) -> None:
        a, b = picture(self.dir / "a.png"), picture(self.dir / "b.png", size=(640, 360))
        verdict = compare(a, b, self.dir / "diff.png", POLICY)
        self.assertEqual(verdict.reason, Reason.SIZE_MISMATCH)


if __name__ == "__main__":
    unittest.main()
