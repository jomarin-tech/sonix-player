"""Run Sonix with R1 assets and a local card, or a disposable smoke-test card."""

import argparse
import os
import shutil
import subprocess
import tempfile
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
RESOURCE = ROOT.parent / "sonix-packer/assets/R1/usr/resource"


def prepare(runtime, demo=False):
    (runtime / "usr").mkdir(parents=True, exist_ok=True)
    link = runtime / "usr/resource"
    if not link.exists():
        link.symlink_to(os.path.relpath(RESOURCE, link.parent), target_is_directory=True)
    if not (link / "sonix/components/system-info.json").is_file():
        raise SystemExit(f"Missing R1 resources at {link}")
    card = runtime / "sdcard"
    (card / ".local").mkdir(parents=True, exist_ok=True)
    (card / "Music").mkdir(exist_ok=True)
    config = runtime / "config"
    config.mkdir(exist_ok=True)
    settings = config / "device_config.ini"
    if not settings.exists():
        settings.write_text("[ui]\nlanguage=English\n")
    env = dict(os.environ, SONIX_CONFIG=str(settings), SONIX_EBOOK_CONFIG=str(config / "ebook_config.ini"),
                SONIX_SD_ROOT=str(card), SONIX_LANG_DIR=str(link / "sonix/language"), SONIX_PANEL="480x800")

    if demo:
        from demo_music import prepare_demo

        new_album = not (card / "Music/Sonix Demo").exists()
        tracks = prepare_demo(card)
        if new_album:
            env["SONIX_RESCAN"] = "1"
        env["SONIX_DEMO_QUEUE"] = "\n".join(map(str, tracks))
    return env


def add_playlist_folders(card):
    """Two folder playlists made of links to the demo album's files."""
    album = card / "Music/Sonix Demo"
    lists = {"Evening": ["03 Daybreak.wav", "01 Afterglow.flac"], "Road Trip": ["02 Low Tide.mp3"]}
    for name, files in lists.items():
        folder = card / "Playlists" / name
        folder.mkdir(parents=True, exist_ok=True)
        for index, file in enumerate(files, 1):
            target = folder / f"{index:02} {file[3:]}"
            if not target.exists():
                os.link(album / file, target)


LONG_TITLES = [
    "Afterglow Over the Harbour Lights (Extended Night Version, Remastered 2024)",
    "Low Tide and the Long Walk Home Through the Quiet Streets of the Old Town",
    "Daybreak",
]


def give_long_names(card):
    """Retag the demo album with names too long for any line, to check layouts."""
    album = card / "Music/Sonix Demo"
    for path, title in zip(sorted(album.glob("0*.*")), LONG_TITLES):
        if path.suffix == ".lrc":
            continue
        tagged = path.with_name("tagged" + path.suffix)
        subprocess.run(["ffmpeg", "-v", "error", "-nostdin", "-i", str(path), "-map", "0", "-c", "copy",
                        "-metadata", f"title={title}",
                        "-metadata", "artist=The Unusually Long Named Orchestra and Friends",
                        "-metadata", "album=First Light: Collected Recordings from the Lighthouse Sessions",
                        str(tagged)], check=True)
        tagged.replace(path)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("binary", type=Path)
    parser.add_argument("--smoke", action="store_true")
    parser.add_argument("--demo", action="store_true")
    parser.add_argument("--tour", type=Path, help="run a scripted tour and copy its screenshots to --out")
    parser.add_argument("--out", type=Path, default=Path("build_macos/tour"))
    parser.add_argument("--playlist-folders", action="store_true",
                        help="with --tour: add a Playlists folder of folder playlists to the demo card")
    parser.add_argument("--long-names", action="store_true",
                        help="with --tour: give the demo tracks very long titles, artist and album")
    parser.add_argument("--coreaudio", action="store_true", help="exercise Core Audio with muted samples in smoke mode")
    args = parser.parse_args()
    binary = args.binary.resolve()
    if args.tour:
        out = args.out.resolve()
        out.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=binary.parent) as temp:
            runtime = Path(temp)
            env = prepare(runtime, demo=True)
            if args.playlist_folders:
                add_playlist_folders(runtime / "sdcard")
            if args.long_names:
                give_long_names(runtime / "sdcard")
            env["SDL_AUDIODRIVER"] = "disk"
            env["SDL_DISKAUDIOFILE"] = str(runtime / "output.pcm")
            env.setdefault("SDL_VIDEODRIVER", "dummy")
            subprocess.run([binary, "--tour", str(args.tour.resolve())], cwd=runtime, env=env, check=True, timeout=120)
            for shot in runtime.glob("*.png"):
                shutil.copyfile(shot, out / shot.name)
        return
    if not args.smoke:
        runtime = ROOT / "runtime/R1"
        env = prepare(runtime, args.demo)
        os.chdir(runtime)
        os.execve(binary, [str(binary)], env)

    with tempfile.TemporaryDirectory(dir=binary.parent) as temp:
        runtime = Path(temp)
        env = prepare(runtime, demo=True)
        env["SDL_AUDIODRIVER"] = "coreaudio" if args.coreaudio else "disk"
        env["SDL_DISKAUDIOFILE"] = str(runtime / "output.pcm")
        subprocess.run([binary, "--smoke"], cwd=runtime, env=env, check=True, timeout=20)
        if not args.coreaudio and not any((runtime / "output.pcm").read_bytes()):
            raise SystemExit("SDL produced no audible PCM samples")
        if not list((runtime / "sdcard/Screenshots").glob("*.png")):
            raise SystemExit("Screenshot shortcut failed")
        if not (runtime / "sdcard/.local/library.db").is_file():
            raise SystemExit("Missing virtual card database")
        for screen in ("home.png", "music.png", "player.png"):
            shutil.copyfile(runtime / screen, binary.parent / screen)


if __name__ == "__main__":
    main()
