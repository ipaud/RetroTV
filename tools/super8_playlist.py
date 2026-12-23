#!/usr/bin/env python3
"""Puts a bumper (cortinilla) between every two films of a folder channel, picked at random and never
the same twice in a row. A folder channel airs its files in name order, so the shuffle is baked into the
names: `001_film`, `002_cortinilla_neon`, `003_film`... Run it again for a new shuffle.

    tools/super8_playlist.py /Volumes/RETROTV/retrotv/media/super8 /Volumes/RETROTV/retrotv/media/cortinillas
    tools/super8_playlist.py <channel_dir> <bumpers_dir> [--seed N] [--dry-run]
    tools/super8_playlist.py --self-test

Both folders hold converted files (tools/convert_video.sh: .mjpeg + .aac + .idx). A bumper also follows the
last film, so the loop back to the first one has one too. Every bumper airs once before any airs a second
time (a shuffled bag), and the same one never closes a bag and opens the next, nor ends and restarts the loop.
"""
import random, re, shutil, sys
from pathlib import Path

EXTS = (".mjpeg", ".aac", ".idx")
PREFIX = re.compile(r"^\d{3}_")
TAG = re.compile(r"^\d{3}_cortinilla_")


def natural(name):
    return [int(p) if p.isdigit() else p for p in re.split(r"(\d+)", name.lower())]


def plan(gaps, bumpers, rng):
    """`gaps` bumper names out of `bumpers`: shuffled bags, no neighbour repeated (loop end included)."""
    if not bumpers:
        return []
    out = []
    while len(out) < gaps:
        bag = list(bumpers)
        rng.shuffle(bag)
        if len(bumpers) > 1 and out and bag[0] == out[-1]:
            bag[0], bag[-1] = bag[-1], bag[0]
        out += bag
    out = out[:gaps]
    if len(bumpers) > 1 and gaps > 1 and out[-1] == out[0]:  # the loop closes on the bumper it opens with
        free = [b for b in bumpers if b != out[-2] and b != out[0]]
        if free:  # with only two bumpers and an odd count no choice avoids it
            out[-1] = free[0]
    return out


def stems(folder):
    return sorted({p.stem for p in folder.iterdir() if p.suffix == ".mjpeg" and not p.name.startswith("._")}, key=natural)


def restore(channel):
    """Back to the plain films: bumper copies out, the order prefixes off."""
    for p in list(channel.iterdir()):
        if p.name.startswith("._"):
            continue
        if TAG.match(p.name):
            p.unlink()
    for p in sorted(channel.iterdir()):
        if p.suffix in EXTS and PREFIX.match(p.name) and not p.name.startswith("._"):
            p.rename(p.with_name(PREFIX.sub("", p.name)))


def main(argv):
    if "--self-test" in argv:
        return self_test()
    args = [a for a in argv if not a.startswith("--")]
    seed = int(argv[argv.index("--seed") + 1]) if "--seed" in argv else None
    if seed is not None:
        args.remove(str(seed))
    if len(args) != 2:
        sys.exit(__doc__)
    channel, bumper_dir = Path(args[0]), Path(args[1])
    bumpers = stems(bumper_dir)
    if "--dry-run" not in argv:
        restore(channel)
    films = stems(channel)
    if not films or not bumpers:
        sys.exit("need at least one film in the channel folder and one bumper in the bumpers folder")
    picks = plan(len(films), bumpers, random.Random(seed))
    if len(films) * 2 > 999:
        sys.exit("too many films for a 3-digit order prefix")
    for i, (film, bumper) in enumerate(zip(films, picks)):
        a, b = 2 * i + 1, 2 * i + 2
        print(f"{a:03d} {film}\n{b:03d}   cortinilla {bumper}")
        if "--dry-run" in argv:
            continue
        for ext in EXTS:
            src = channel / (film + ext)
            if src.exists():
                src.rename(channel / f"{a:03d}_{film}{ext}")
            bsrc = bumper_dir / (bumper + ext)
            if bsrc.exists():
                shutil.copyfile(bsrc, channel / f"{b:03d}_cortinilla_{bumper}{ext}")


def self_test():
    for films in range(1, 40):
        for n in range(1, 10):
            names = [f"b{i}" for i in range(n)]
            for s in range(20):
                p = plan(films, names, random.Random(s))
                assert len(p) == films
                if n > 1:
                    assert all(p[i] != p[i + 1] for i in range(films - 1)), (films, n, s, p)
                    assert films < 2 or n == 2 or p[-1] != p[0], (films, n, s, p)
                if films >= n:  # the first bag uses every bumper once
                    assert set(p[:n]) == set(names), (films, n, s, p)
    print("self-test ok")


if __name__ == "__main__":
    main(sys.argv[1:])
