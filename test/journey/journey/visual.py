"""Perceptual comparison of a screenshot with its baseline. Pillow only."""

from __future__ import annotations

import shutil
from dataclasses import dataclass
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw, ImageFilter

from .model import Reason, Rect, VisualPolicy


@dataclass(frozen=True)
class Verdict:
    passed: bool
    reason: Reason | None
    differing: int
    total: int
    fraction: float
    limit: float

    def describe(self) -> str:
        return f"{self.differing} of {self.total} pixels differ ({self.fraction:.4%}, limit {self.limit:.4%})"


def _prepare(image: Image.Image, blur: float) -> Image.Image:
    rgb = image.convert("RGB")
    return rgb.filter(ImageFilter.GaussianBlur(blur)) if blur > 0 else rgb


def compare(
    actual: Path,
    baseline: Path,
    diff_out: Path,
    policy: VisualPolicy,
    ignore: tuple[Rect, ...] = (),
    max_diff_fraction: float | None = None,
) -> Verdict:
    """A pixel counts as different when a blurred channel moves by more than the tolerance; ignored rectangles do not count."""
    limit = policy.max_diff_fraction if max_diff_fraction is None else max_diff_fraction
    with Image.open(actual) as a_raw, Image.open(baseline) as b_raw:
        if a_raw.size != b_raw.size:
            return Verdict(False, Reason.SIZE_MISMATCH, 0, 0, 1.0, limit)
        a, b = _prepare(a_raw, policy.blur), _prepare(b_raw, policy.blur)
        red, green, blue = ImageChops.difference(a, b).split()
        biggest = ImageChops.lighter(ImageChops.lighter(red, green), blue)
        mask = biggest.point(lambda v: 255 if v > policy.pixel_tolerance else 0)
        draw = ImageDraw.Draw(mask)
        for r in ignore:
            draw.rectangle((r.x, r.y, r.x + r.w - 1, r.y + r.h - 1), fill=0)
        differing = mask.histogram()[255]
        total = a.size[0] * a.size[1]
        fraction = differing / total
        passed = fraction <= limit
        if not passed:
            _write_diff(b_raw, mask, ignore, diff_out)
    return Verdict(passed, None if passed else Reason.VISUAL_DIFF, differing, total, fraction, limit)


def _write_diff(baseline: Image.Image, mask: Image.Image, ignore: tuple[Rect, ...], out: Path) -> None:
    """The baseline, dimmed, with the differing pixels in red and the ignored rectangles outlined in blue."""
    base = Image.blend(baseline.convert("RGB"), Image.new("RGB", baseline.size, (0, 0, 0)), 0.55)
    grown = mask.filter(ImageFilter.MaxFilter(5))
    base.paste(Image.new("RGB", base.size, (255, 32, 32)), mask=grown)
    draw = ImageDraw.Draw(base)
    for r in ignore:
        draw.rectangle((r.x, r.y, r.x + r.w - 1, r.y + r.h - 1), outline=(64, 128, 255))
    out.parent.mkdir(parents=True, exist_ok=True)
    base.save(out)


def adopt(actual: Path, baseline: Path) -> None:
    baseline.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(actual, baseline)
