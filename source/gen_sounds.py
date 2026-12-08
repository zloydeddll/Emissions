# Emission sounds, synthesised. Writes Emissions/data/sounds/*.ogg (numpy + ffmpeg with libvorbis).
#   em_hum      looped steady low drone through the whole emission (quiet)
#   em_roar     looped deep rolling rumble of the rise and the peak
#   em_wave     one blast wave: a crack and a long rolling rumble
#   em_start    a distant boom when the warning begins
#   em_crow1-3  crow caws (placeholders: real recordings sound better, see README)
# Every sound set name can be swapped in settings.json, so better samples can replace these without code.
import numpy as np, wave, subprocess, os, tempfile
SR = 44100
HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "Emissions", "data", "sounds")
rng = np.random.default_rng(7)


def t(sec):
    return np.arange(int(SR * sec)) / SR


def band(x, lo, hi):
    X = np.fft.rfft(x)
    f = np.fft.rfftfreq(len(x), 1 / SR)
    X[(f < lo) | (f > hi)] = 0
    return np.fft.irfft(X, len(x))


def lowpass_sweep(x, f_from, f_to, step=2048):
    y = np.zeros(len(x))
    n = len(x)
    for i in range(0, n, step):
        k = i / max(1, n - 1)
        c = f_from + (f_to - f_from) * k
        y[i:i + step] = band(x[i:i + step], 20, c)
    return y


def reverb(x, sec=2.0, mix=0.4, seed=1):
    r = np.random.default_rng(seed)
    n = int(sec * SR)
    ir = r.standard_normal(n) * np.exp(-np.linspace(0, 6, n))
    ir = band(ir, 30, 6000)
    y = np.convolve(x, ir)
    y = y / (np.abs(y).max() + 1e-9)
    out = np.zeros(len(y))
    out[:len(x)] += x / (np.abs(x).max() + 1e-9)
    return (1 - mix) * out + mix * y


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


def roar(sec=24.0):
    # Deep rolling rumble of the emission: brown-ish noise below 160 Hz that swells slowly and unevenly,
    # with a few soft thunder rolls far away. Seamless loop (circular filtering, wrapped rolls).
    n = int(SR * sec)
    base = band(rng.standard_normal(n), 18, 160)
    f = np.fft.rfftfreq(n, 1 / SR)
    X = np.fft.rfft(base)
    X[1:] /= np.sqrt(f[1:] / 18)          # tilt towards the lowest notes
    base = np.fft.irfft(X, n)
    base = base / (np.abs(base).max() + 1e-9)
    base *= periodic_env(n, sec, 0.35, 5, 8)
    mid = band(rng.standard_normal(n), 160, 420)
    mid = mid / (np.abs(mid).max() + 1e-9) * periodic_env(n, sec, 0.6, 9, 5) * 0.18
    y = base + mid
    for i in range(4):
        r = np.random.default_rng(40 + i)
        m = int(SR * r.uniform(3.0, 5.0))
        xx = np.arange(m) / SR
        roll = band(r.standard_normal(m), 25, 220)
        roll = roll / (np.abs(roll).max() + 1e-9)
        env = (1 - np.exp(-xx * 2.5)) * np.exp(-xx * 0.9)
        roll *= env * r.uniform(0.35, 0.6)
        start = r.integers(0, n)
        idx = (start + np.arange(m)) % n
        y[idx] += roll
    return np.tanh(1.2 * y / (np.abs(y).max() + 1e-9))


def boom(sec, crack_amp, seed):
    r = np.random.default_rng(seed)
    x = t(sec); n = len(x)
    crack = band(r.standard_normal(n), 300, 9000) * np.exp(-x * 25) * crack_amp
    # rolling rumble: low noise with several delayed swells
    rum = band(r.standard_normal(n), 20, 260)
    env = np.exp(-x * 0.9) * (1 - np.exp(-x * 30))
    for _ in range(5):
        at = r.uniform(0.2, sec * 0.6)
        env += 0.5 * np.exp(-((x - at) ** 2) / 0.15) * np.exp(-at * 0.5)
    rum *= env
    thump = np.sin(2 * np.pi * (55 * np.exp(-x * 3) + 28) * x) * np.exp(-x * 2.5)
    y = crack + rum * 2.2 + thump * 1.3
    return reverb(y, 2.5, 0.35, seed)


def distant(y):
    # far away: no highs, softer attack
    return lowpass_sweep(y, 900, 300)


def crow(seed):
    # 2-4 harsh "kraa" calls: a buzzy falling tone through nasal formants, noisy
    r = np.random.default_rng(seed)
    calls = r.integers(2, 5)
    out = []
    for c in range(calls):
        dur = r.uniform(0.28, 0.42)
        x = t(dur); n = len(x)
        f0 = r.uniform(420, 560) * (1 - 0.18 * x / dur) * (1 + 0.04 * np.sin(2 * np.pi * 35 * x))
        ph = 2 * np.pi * np.cumsum(f0) / SR
        # rich buzzy source (pulse train) + breath
        src = np.sign(np.sin(ph)) * 0.6 + np.sin(ph) * 0.4
        src = src * (1 + 0.6 * r.standard_normal(n) * 0.5)
        y = (band(src, 900, 1600) * 1.0 + band(src, 1900, 2800) * 0.8 + band(src, 3200, 4200) * 0.35
             + band(src, 400, 800) * 0.4)
        a = int(0.02 * SR)
        env = np.ones(n); env[:a] = np.linspace(0, 1, a)
        env *= np.exp(-np.linspace(0, 2.2, n)) ** 0.6
        env[-int(0.04 * SR):] *= np.linspace(1, 0, int(0.04 * SR))
        out.append(y * env)
        out.append(np.zeros(int(r.uniform(0.18, 0.35) * SR)))
    y = np.concatenate(out)
    return reverb(y, 1.2, 0.25, seed)


os.makedirs(OUT, exist_ok=True)
save("em_hum", hum(), 0.6)
save("em_roar", roar(), 0.85)
save("em_wave", boom(6.0, 1.0, 21), 0.95)
save("em_start", distant(boom(7.0, 0.4, 33)), 0.8)
for i, s in enumerate((101, 202, 303)):
    save("em_crow%d" % (i + 1), crow(s), 0.8)
print("ok")
