# The emission rumble: a seamless 32 s loop made from real CC0 thunder recordings (source/rumble_src,
# see LICENSES.md there). Every roll is low-passed (the crack and the rain hiss go, the roll stays),
# and the rolls are overlapped at random places around the loop (wrapping round its end, so the loop
# has no seam) over a quiet bed made from the same rolls, so the rumble never stops.
# Writes Emissions/data/sounds/em_rumble.ogg. Needs numpy and ffmpeg (libvorbis).
import numpy as np, subprocess, os, tempfile, wave
SR = 44100
HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, "rumble_src")
OUT = os.path.join(HERE, "..", "Emissions", "data", "sounds", "em_rumble.ogg")
LOOP = 32.0
rng = np.random.default_rng(12)


def load(name):
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", os.path.join(SRC, name), "-ac", "1", "-ar", str(SR),
                          "-f", "s16le", "-"], check=True, capture_output=True).stdout
    return np.frombuffer(raw, np.int16).astype(np.float64) / 32768


def band(x, lo, hi, soft=40.0):
    X = np.fft.rfft(x)
    f = np.fft.rfftfreq(len(x), 1 / SR)
    g = 1 / (1 + (f / hi) ** 4) * (1 - 1 / (1 + (f / lo) ** 4))
    return np.fft.irfft(X * g, len(x))


def fades(x, fin=0.6, fout=1.5):
    n = len(x)
    e = np.ones(n)
    a = min(n // 3, int(fin * SR)); b = min(n // 2, int(fout * SR))
    e[:a] = np.sin(np.linspace(0, np.pi / 2, a)) ** 2
    e[-b:] = np.cos(np.linspace(0, np.pi / 2, b)) ** 2
    return x * e


names = ["thunder_wuxiascrub_a.ogg", "thunder_wuxiascrub_b.ogg", "thunder_wuxiascrub_c.ogg",
         "thunder_kinoton.ogg", "thunder_rubberduck.ogg"]
rolls = []
for nm in names:
    x = band(load(nm), 22, 260)
    x = x / (np.sqrt(np.mean(x ** 2)) + 1e-9)       # same loudness for every roll
    rolls.append(fades(x))

n = int(LOOP * SR)
y = np.zeros(n)

# the bed: every roll stretched out quietly all round the loop, many times, so there is no gap
for k in range(24):
    r = rolls[k % len(rolls)]
    start = rng.integers(0, n)
    idx = (start + np.arange(len(r))) % n
    y[idx] += r * 0.35

# the rolls on top: one every few seconds, of varying strength
t = 0.0
while t < LOOP:
    r = rolls[rng.integers(0, len(rolls))]
    start = int(t * SR)
    idx = (start + np.arange(len(r))) % n
    y[idx] += r * rng.uniform(0.6, 1.0)
    t += rng.uniform(3.0, 6.0)

# keep the level steady (slow automatic gain over 2 s windows, circular), then soft-limit
w = int(2.0 * SR)
p = np.concatenate([y[-w:], y, y[:w]]) ** 2
c = np.cumsum(p)
rms = np.sqrt((c[2 * w:] - c[:-2 * w]) / (2 * w))[:n]
target = np.median(rms)
y = y * np.clip(target / (rms + 1e-9), 0.6, 2.5)
y = np.tanh(1.3 * y / (np.abs(y).max() + 1e-9))
y = y / np.abs(y).max() * 0.9

pcm = (y * 32767).astype(np.int16)
tmp = os.path.join(tempfile.gettempdir(), "em_rumble.wav")
with wave.open(tmp, "wb") as f:
    f.setnchannels(1); f.setsampwidth(2); f.setframerate(SR); f.writeframes(pcm.tobytes())
subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-i", tmp, "-c:a", "libvorbis", "-q:a", "5", OUT], check=True)
os.remove(tmp)
print("ok", OUT)
