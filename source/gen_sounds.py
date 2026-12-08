# The emission hum, synthesised. Writes Emissions/data/sounds/em_hum.ogg (numpy + ffmpeg with libvorbis).
# It is the only sound of the mod (the rumble, blasts and crows were removed after testing); the KPK beep
# comes from the KPK mod. The sound set can be swapped in settings.json (HumSoundSet).
import numpy as np, wave, subprocess, os, tempfile
SR = 44100
HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "Emissions", "data", "sounds")
rng = np.random.default_rng(7)


def band(x, lo, hi):
    X = np.fft.rfft(x)
    f = np.fft.rfftfreq(len(x), 1 / SR)
    X[(f < lo) | (f > hi)] = 0
    return np.fft.irfft(X, len(x))


def save(name, x, gain=0.9):
    x = x / (np.abs(x).max() + 1e-9) * gain
    pcm = (np.clip(x, -1, 1) * 32767).astype(np.int16)
    tmp = os.path.join(tempfile.gettempdir(), "emission_%s.wav" % name)
    with wave.open(tmp, "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR); w.writeframes(pcm.tobytes())
    subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-i", tmp, "-c:a", "libvorbis", "-q:a", "5",
                    os.path.join(OUT, name + ".ogg")], check=True)
    os.remove(tmp)


def periodic_env(n, sec, depth, seed, max_cycles=6):
    # a slow, smooth, random-looking swell that repeats exactly over the loop (no seam)
    r = np.random.default_rng(seed)
    x = np.arange(n) / n
    e = np.zeros(n)
    for c in range(1, max_cycles + 1):
        e += r.uniform(0.3, 1.0) / c * np.sin(2 * np.pi * c * x + r.uniform(0, 2 * np.pi))
    e = (e - e.min()) / (e.max() - e.min() + 1e-9)
    return 1 - depth + depth * e


def hum(sec=20.0):
    # A steady low drone. Every tone has a whole number of cycles in the loop and the noise is filtered
    # circularly (FFT over the whole loop), so the game can loop it with no seam. No two close tones:
    # their beating was heard as a constant stutter in the first version.
    n = int(SR * sec)
    x = np.arange(n) / SR
    y = np.sin(2 * np.pi * 38 * x) + 0.35 * np.sin(2 * np.pi * 76 * x) + 0.12 * np.sin(2 * np.pi * 114 * x)
    noise = band(rng.standard_normal(n), 28, 110)
    noise = noise / (np.abs(noise).max() + 1e-9)
    y = y * 0.7 + noise * 0.6
    y *= periodic_env(n, sec, 0.15, 3, 3)
    return np.tanh(0.8 * y)


os.makedirs(OUT, exist_ok=True)
save("em_hum", hum(), 0.6)
print("ok")
