"""Optional offline regeneration of local playtest assets. No runtime Python/ffmpeg."""
from pathlib import Path
import subprocess, sys
root=Path(__file__).resolve().parent
for script in ("prepare-owner-display.py","prepare-impact-audio.py","prepare-reference-animation.py"):
    subprocess.check_call([sys.executable,str(root/script)])
print("Baked resources ready. Build using build-native.ps1.")
