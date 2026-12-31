"""Render a local animated WebP from this project's working copy of flower_heart.py."""
from io import BytesIO
from pathlib import Path
import subprocess
import sys

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "tools" / "flower_heart_source.py"
OUTPUT = ROOT / "assets" / "flower-heart.webp"
TEMP_OUTPUT = ROOT / "assets" / "flower-heart-rendering.webp"
POSTER = ROOT / "assets" / "flower-heart-poster.webp"
WIDTH, HEIGHT = 480, 581
FRAME_COUNT = 240
SOURCE_FRAMES = 300
FRAME_DELAY_MS = round(1000 * 10 / FRAME_COUNT)


def read_exact(pipe, amount):
    pieces = []
    remaining = amount
    while remaining:
        part = pipe.read(remaining)
        if not part:
            raise EOFError(f"renderer ended with {remaining} bytes still expected")
        pieces.append(part)
        remaining -= len(part)
    return b"".join(pieces)


def main():
    command = [sys.executable, str(SOURCE), "--draw", str(WIDTH), str(HEIGHT)]
    process = subprocess.Popen(command, stdin=subprocess.PIPE, stdout=subprocess.PIPE, bufsize=0)
    frames = []
    try:
        if read_exact(process.stdout, 1) != b"!":
            raise RuntimeError("flower_heart.py did not start its frame renderer")
        for index in range(FRAME_COUNT):
            source_index = round(index * SOURCE_FRAMES / FRAME_COUNT) % SOURCE_FRAMES
            process.stdin.write(f"{source_index}\n".encode("ascii"))
            process.stdin.flush()
            size = int.from_bytes(read_exact(process.stdout, 4), "little")
            raw = read_exact(process.stdout, size)
            with Image.open(BytesIO(raw)) as frame:
                frames.append(frame.convert("RGB").resize((WIDTH, HEIGHT), Image.Resampling.LANCZOS))
            if (index + 1) % 24 == 0 or index + 1 == FRAME_COUNT:
                print(f"Rendered {index + 1}/{FRAME_COUNT} frames", flush=True)
        process.stdin.close()
        result = process.wait()
        if result:
            raise RuntimeError(f"original renderer exited with status {result}")
    except BaseException:
        process.kill()
        process.wait()
        raise

    OUTPUT.parent.mkdir(parents=True, exist_ok=True)
    print("Encoding the animation…", flush=True)
    frames[0].save(
        TEMP_OUTPUT,
        format="WEBP",
        save_all=True,
        append_images=frames[1:],
        duration=FRAME_DELAY_MS,
        loop=0,
        quality=84,
        method=1,
    )
    TEMP_OUTPUT.replace(OUTPUT)
    frames[-1].save(POSTER, format="WEBP", quality=92, method=6)
    print(f"Saved {OUTPUT} ({OUTPUT.stat().st_size:,} bytes)")
    print(f"Saved final frame poster {POSTER} ({POSTER.stat().st_size:,} bytes)")


if __name__ == "__main__":
    main()
