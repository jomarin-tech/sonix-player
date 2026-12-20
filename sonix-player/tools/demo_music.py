"""Create a small original practice album locally. No downloads or mic input."""

import shutil
import subprocess
import tempfile
from pathlib import Path


def prepare_demo(card):
    folder = card / "Music/Sonix Demo"
    songs = [("Afterglow", "flac", 220), ("Low Tide", "mp3", 165), ("Daybreak", "wav", 196)]
    tracks = [folder / f"{i:02} {name}.{ext}" for i, (name, ext, _) in enumerate(songs, 1)]
    if folder.exists():
        # Never repair or overwrite a user's edits to the demo folder.
        return tracks if all(path.is_file() for path in tracks) else []
    if not shutil.which("ffmpeg"):
        raise SystemExit("Run brew install ffmpeg to generate the demo album, or use make run-macos.")

    artwork = Path(__file__).resolve().parents[1] / "web/img/favicon-web.png"
    with tempfile.TemporaryDirectory(dir=folder.parent) as tmp:
        for index, (name, ext, root) in enumerate(songs, 1):
            path = Path(tmp) / tracks[index - 1].name
            # Slow broken chords with a soft attack and a decaying bell overtone.
            beat = "mod(t,0.5)"
            notes = f"if(lt(mod(t,2),1),1,0.75)*if(lt(mod(t,1),0.5),1,1.5)*{root}"
            phase = f"(2*PI*{notes}*{beat})"
            signal = (f"0.18*(1-exp(-80*{beat}))*exp(-7*{beat})*"
                      f"(sin({phase})+0.35*sin(2*{phase})+0.25*sin(2.5*{phase}))")
            cmd = ["ffmpeg", "-v", "error", "-nostdin", "-f", "lavfi", "-i",
                   f"aevalsrc='{signal}':s=44100:d=24"]
            if ext != "wav":
                cmd += ["-i", str(artwork), "-map", "0:a", "-map", "1:v", "-c:v", "copy",
                        "-disposition:v", "attached_pic"]
            cmd += ["-ac", "2", "-af", "afade=t=out:st=23:d=1", "-metadata", f"title={name}",
                    "-metadata", "artist=Sonix Demo", "-metadata", "album=First Light",
                    "-metadata", f"track={index}", str(path)]
            subprocess.run(cmd, check=True)
            path.with_suffix(".lrc").write_text(
                f"[00:00.00]{name}\n[00:04.00]First variation\n[00:12.00]Reprise\n[00:20.00]Outro\n")
        shutil.copyfile(artwork, Path(tmp) / "cover.png")
        Path(tmp).rename(folder)
    return tracks
