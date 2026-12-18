"""Pipe native Direct2D frames to FFmpeg without capturing the user's desktop."""
import shutil
import subprocess
import sys


def main(renderer, output):
    ffmpeg = shutil.which("ffmpeg")
    if not ffmpeg:
        from imageio_ffmpeg import get_ffmpeg_exe
        ffmpeg = get_ffmpeg_exe()
    with subprocess.Popen([renderer, "--record"], stdout=subprocess.PIPE) as source:
        try:
            subprocess.run([
                ffmpeg, "-v", "error", "-y", "-f", "rawvideo", "-pixel_format", "bgra",
                "-video_size", "1080x918", "-framerate", "60", "-i", "-",
                "-c:v", "libx264", "-pix_fmt", "yuv420p", "-preset", "veryfast",
                "-crf", "16", "-movflags", "+faststart", output,
            ], stdin=source.stdout, check=True)
        finally:
            source.stdout.close()
        if source.wait():
            raise SystemExit("Native recording failed")
    # Reject truncated or empty captures, even if the encoder accepted EOF.
    check = subprocess.run([
        ffmpeg, "-v", "error", "-i", output, "-progress", "pipe:1",
        "-f", "null", "-",
    ], capture_output=True, text=True, check=True)
    if "frame=1500" not in check.stdout.splitlines():
        raise SystemExit("Expected 1500 frames")


if __name__ == "__main__":
    main(*sys.argv[1:])
