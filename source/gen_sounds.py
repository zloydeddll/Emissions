# Emission sounds, synthesised. Writes Emissions/data/sounds/*.ogg (numpy + ffmpeg with libvorbis).
#   em_hum      looped low drone that swells through the whole emission
#   em_roar     looped roaring wind / rumble of the rise and the peak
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


def loopify(x, fade_sec=1.5):
    # the end crossfades into the start: no click when the game loops it
    k = int(fade_sec * SR)
    head = x[:k].copy()
    body = x[k:].copy()
    ramp = np.linspace(0, 1, k)
    body[-k:] = body[-k:] * (1 - ramp) + head * ramp
    return body


def save(name, x, gain=0.9):
    x = x / (np.abs(x).max() + 1e-9) * gain
    pcm = (np.clip(x, -1, 1) * 32767).astype(np.int16)
    tmp = os.path.join(tempfile.gettempdir(), "emission_%s.wav" % name)
    with wave.open(tmp, "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR); w.writeframes(pcm.tobytes())
    subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-i", tmp, "-c:a", "libvorbis", "-q:a", "5",
                    os.path.join(OUT, name + ".ogg")], check=True)
    os.remove(tmp)


def hum(sec=12.0):
    x = t(sec + 1.5)
    # two close low tones beat against each other, plus a slow sub
    y = (np.sin(2 * np.pi * 41 * x) + 0.8 * np.sin(2 * np.pi * 43.3 * x) + 0.5 * np.sin(2 * np.pi * 27.5 * x)
         + 0.25 * np.sin(2 * np.pi * 82.2 * x + 0.3 * np.sin(2 * np.pi * 0.2 * x)))
    # breathing of the whole thing
    y *= 0.75 + 0.25 * np.sin(2 * np.pi * x / (sec + 1.5) * 2)
    rumble = band(rng.standard_normal(len(x)), 25, 140) * 1.5
    y = np.tanh(0.9 * (y + rumble))
    return loopify(y)


def roar(sec=10.0):
    x = t(sec + 1.5)
    n = len(x)
    noise = rng.standard_normal(n)
    # wind: band noise whose centre wanders
    wind = np.zeros(n); step = 4096
    for i in range(0, n, step):
        c = 500 + 350 * np.sin(2 * np.pi * i / n * 3) + 150 * np.sin(2 * np.pi * i / n * 7)
        wind[i:i + step] = band(noise[i:i + step], c * 0.5, c * 1.8)
    low = band(rng.standard_normal(n), 20, 120) * 3
    gusts = 0.6 + 0.4 * np.abs(np.sin(2 * np.pi * x / (sec + 1.5) * 4))
    y = wind * gusts + low
    # a crackle like distant discharges
    crack = np.zeros(n)
    for _ in range(int(sec * 3)):
        s = rng.integers(0, n - 4000)
        m = rng.integers(400, 3000)
        crack[s:s + m] += band(rng.standard_normal(m), 1500, 7000) * np.exp(-np.linspace(0, 8, m)) * rng.uniform(0.3, 1)
    y = y + crack * 0.5
    return loopify(np.tanh(0.7 * y / (np.abs(y).max() + 1e-9) * 2.5))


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
save("em_hum", hum(), 0.85)
save("em_roar", roar(), 0.8)
save("em_wave", boom(6.0, 1.0, 21), 0.95)
save("em_start", distant(boom(7.0, 0.4, 33)), 0.8)
for i, s in enumerate((101, 202, 303)):
    save("em_crow%d" % (i + 1), crow(s), 0.8)
print("ok")
