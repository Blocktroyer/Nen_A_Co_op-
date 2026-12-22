"""Crop, fade and loop the source SFX from the "Nen SFX tracker" sheet.

  python Tools/Audio/process_sfx.py      (needs ffmpeg and numpy)

Reads  C:/Art/Audio/Nen/Source, writes C:/Art/Audio/Nen/Processed/<Category>/S_*.wav
(48 kHz, 16-bit). Tools/Unreal/import_sfx.py then imports those into /Game/Audio/SFX.
Edit the table at the bottom (times are seconds in the source file) and run again.

one()     a crop with fades
loop()    a crop whose tail is crossfaded into its head, so it repeats without a seam
layered() for sources shorter than the length wanted: overlapping copies, slightly
          re-pitched. circular=True wraps them round, which makes a seamless loop.
"""
import glob, os, subprocess, wave
import numpy as np

SRC, OUT, SR = "C:/Art/Audio/Nen/Source", "C:/Art/Audio/Nen/Processed", 48000
cache, made = {}, []


def load(key, ch):
    if (key, ch) not in cache:
        hits = glob.glob(f"{SRC}/{glob.escape(key)}*")
        assert len(hits) == 1, (key, hits)
        raw = subprocess.run(["ffmpeg", "-v", "error", "-i", hits[0], "-ac", str(ch), "-ar", str(SR),
                              "-f", "f32le", "-"], capture_output=True, check=True).stdout
        cache[key, ch] = np.frombuffer(raw, np.float32).reshape(-1, ch).astype(np.float64)
    return cache[key, ch]


def cut(key, start, dur, ch):
    d = load(key, ch)
    a, n = int(start * SR), int(dur * SR)
    assert a + n <= len(d) + SR * 0.02, (key, start, dur, len(d) / SR)
    part = d[a:a + n]
    return np.vstack([part, np.zeros((n - len(part), ch))])


def repitch(x, rate):
    """rate < 1: slower and lower."""
    if rate == 1:
        return x
    n = int(len(x) / rate)
    t = np.arange(n) * rate
    return np.stack([np.interp(t, np.arange(len(x)), x[:, c]) for c in range(x.shape[1])], 1)


def ramp(n):
    return np.sin(np.linspace(0, np.pi / 2, max(n, 1)))[:, None]      # equal power


def fade(x, fin, fout):
    x = x.copy()
    i, o = min(int(fin * SR), len(x)), min(int(fout * SR), len(x))
    if i: x[:i] *= ramp(i)
    if o: x[-o:] *= ramp(o)[::-1]
    return x


def save(cat, name, x, peak=None, rms=None):
    """One-shots go to a peak level; loops to an average level, with the peak capped."""
    if rms is not None:
        x = x * 10 ** (rms / 20) / np.sqrt(np.mean(x ** 2))
        top = np.abs(x).max()
        if top > 0.89: x = x * 0.89 / top
    else:
        x = x * 10 ** (peak / 20) / np.abs(x).max()
    os.makedirs(f"{OUT}/{cat}", exist_ok=True)
    with wave.open(f"{OUT}/{cat}/S_{name}.wav", "wb") as w:
        w.setnchannels(x.shape[1]); w.setsampwidth(2); w.setframerate(SR)
        w.writeframes((np.clip(x, -1, 1) * 32767).round().astype("<i2").tobytes())
    made.append((cat, name, len(x) / SR, x.shape[1]))


def one(cat, name, key, start, dur, fin=0.005, fout=0.08, ch=1, rate=1, peak=-3):
    save(cat, name, fade(repitch(cut(key, start, dur, ch), rate), fin, fout), peak=peak)


def loop(cat, name, key, start, dur, xf, ch=1, rms=-24):
    x = cut(key, start, dur + xf, ch)
    n, f = int(dur * SR), int(xf * SR)
    out = x[:n].copy()
    tail = x[n:n + f]
    out[:len(tail)] = out[:len(tail)] * ramp(len(tail)) + tail * ramp(len(tail))[::-1]
    save(cat, name, out, rms=rms)


def layered(cat, name, key, start, dur, total, rates, xf, ch=1, circular=True, fin=0, fout=0, **level):
    n, copies = int(total * SR), len(rates)
    out = np.zeros((n, ch))
    grains = [fade(repitch(cut(key, start, dur, ch), r), xf, xf) for r in rates]
    for i, g in enumerate(grains):
        # Loops: evenly spaced and wrapped round. Otherwise the last copy ends exactly at the end.
        pos = int(i * n / copies) if circular else int(i * (n - len(grains[-1])) / max(copies - 1, 1))
        idx = np.arange(len(g)) + pos
        if circular:
            np.add.at(out, idx % n, g)
        else:
            keep = idx < n
            out[idx[keep]] += g[keep]
    save(cat, name, fade(out, fin, fout) if not circular else out, **level)


# ------------------------------------------------------------------ Environment
E = "Environment"
loop(E, "River_Calm_Loop", "1249245", 5, 60, 3, ch=2)
loop(E, "River_Rushing_Loop", "1251409", 10, 60, 3, ch=2)
loop(E, "Waterfall_Loop", "158159", 10, 60, 3, ch=2, rms=-22)
loop(E, "Cave_Ambience_Loop", "292304", 0.3, 42, 2, ch=2, rms=-27)
loop(E, "Wind_Ambience_Loop", "475037", 0, 48, 2.4, ch=2, rms=-30)
one(E, "WindGust_Start", "491163", .2, 1.7, fin=.05, fout=.7)
layered(E, "WindGust_Loop", "491163", .5, 2.9, 4, (1, .93), .85, rms=-23)
layered(E, "Updraft_Loop", "445481", .08, .42, 4, (.26, .30, .24, .28), .5, rms=-24)
one(E, "Boulder_Rumble", "407679", .5, 5.4, fin=.03, fout=1.5, peak=-1)
layered(E, "Boulder_Rumble_Loop", "407679", 1.2, 3.9, 10, (1, .95, .98), .55, rms=-20)
one(E, "Stone_Success", "113286", .02, 6, fout=3, ch=2)
one(E, "Rock_Impact", "535042", 0, 1.8, fout=.8, peak=-1)
layered(E, "Rock_Roll_Loop", "535042", .9, 2.6, 4, (1, .94), .55, rms=-20)

# ------------------------------------------------------------------ Pigeon
P = "Pigeon"
# 2 s sources, 4 s wanted: three overlapping copies.
layered(P, "Pigeon_Flaps_Arrival", "480913", .12, 1.7, 4, (.97, 1.02, 1), .35, circular=False, fin=.5, fout=.15, peak=-3)
layered(P, "Pigeon_Flaps_Departure", "480908", .12, 1.7, 4, (1, 1.03, .97), .35, circular=False, fin=.02, fout=1.5, peak=-3)
one(P, "Pigeon_WingClap", "1157514", .62, .45, fout=.15)
one(P, "Pigeon_Land", "125046", .1, .4, fout=.2, peak=-8)
for i, r in enumerate((1, .93, 1.07), 1):
    one(P, f"Pigeon_Coo_{i:02}", "1188885", 0, .6, fin=.02, fout=.08, rate=r, peak=-8)
coo = fade(cut("1188885", 0, .6, 1), .02, .08)
save(P, "Pigeon_Coo_04", np.vstack([coo, np.zeros((int(.12 * SR), 1)), repitch(coo, .95) * .8]), peak=-8)
one(P, "Pigeon_Ruffle_01", "547426", 1.78, .7, fin=.03, fout=.2, peak=-10)
one(P, "Pigeon_Ruffle_02", "547426", 1.78, .7, fin=.03, fout=.2, rate=1.12, peak=-10)
settle = np.zeros((SR, 1))
a = fade(cut("547426", .15, .6, 1), .02, .2); a /= np.abs(a).max()
b = fade(cut("1143994", .28, .56, 1), .02, .1); b /= np.abs(b).max()
settle[:len(a)] += a
settle[int(.42 * SR):int(.42 * SR) + len(b)] += b * .45
save(P, "Pigeon_Settle", settle, peak=-9)

# ------------------------------------------------------------------ Sunny Doll
D = "SunnyDoll"
for i, a in enumerate((.05, .94, 1.82, 2.72, 3.83, 4.79), 1):
    one(D, f"Footstep_Rock_{i:02}", "206978", a, .28, fout=.1, peak=-9)
for i, r in enumerate((1, .92, 1.08, .96, 1.13), 1):
    one(D, f"Footstep_Wet_{i:02}", "542676", 0, .36, fout=.15, rate=r, peak=-9)
one(D, "Jump", "249174", .06, .45, fout=.15, peak=-6)
one(D, "Jump_Wet", "1246513", 0, .5, fout=.3, peak=-6)
for i, a in enumerate((.73, 3.21, 8.26), 1):
    one(D, f"Flap_{i:02}", "243217", a, .55, fout=.2, peak=-5)
loop(D, "Glide_Loop", "430319", 9.0, 4, .8, rms=-25)
for i, a in enumerate((.67, 3.81, 6.53), 1):
    one(D, f"Land_{i:02}", "280710", a, .35, fout=.15, peak=-6)
one(D, "Land_Wet", "253974", .39, .4, fout=.15, peak=-6)
one(D, "Splash", "119103", .05, 1.4, fout=.6, peak=-4)
loop(D, "Swim_Loop", "490882", 3.4, 3.2, .4, rms=-24)
drip = np.zeros((4 * SR, 1))                                 # "Cut to only the first part"
for at, r, v in ((0, 1, 1), (1.9, .92, .6)):
    g = fade(repitch(cut("226417", 0, 1.45, 1), r), .005, .25) * v
    drip[int(at * SR):int(at * SR) + len(g)] += g
save(D, "Dripping_Loop", drip, rms=-30)

# ------------------------------------------------------------------ Mailbox and UI
M = "Mailbox"
one(M, "Mail_Arriving", "1143854", .24, 1.6, fout=.8, ch=2, peak=-8)
one(M, "Mailbox_Open", "240986", .22, .95, fout=.25)
one(M, "Mailbox_Close", "240986", 5.12, .92, fout=.25)
one(M, "Mail_RowHover", "12291", 0, .19, fout=.04, ch=2, peak=-14)
one(M, "Mail_RowClick", "46119", .09, .7, fout=.25, ch=2, peak=-9)
one(M, "Mail_Send", "UI SFX_InGameMenu_Save", 0, 2, fout=.8, ch=2, peak=-9)
one(M, "Mail_Scrap", "1229878", 0, .28, fout=.06, ch=2, peak=-8)
one(M, "Mail_SendFailed", "492469", 0, .2, fout=.02, ch=2, peak=-14)
one(M, "Mail_FlowerAttached", "1245431", .14, .5, fout=.2, ch=2, peak=-9)
U = "UI"
one(U, "UI_Hover", "UI SFX_MENU_Hover", 0, .2, fout=.05, ch=2, peak=-14)
one(U, "UI_Click", "UI SFX_MENU_Hover", 0, .2, fout=.05, ch=2, peak=-9)
one(U, "UI_Confirm", "UI SFX_MENU_Confirm", 0, .3, fout=.2, ch=2, peak=-9)
one(U, "UI_Scroll", "UI SFX_MENU_Scroll", 0, .068, fin=.002, fout=.01, ch=2, peak=-16)

# ------------------------------------------------------------------ Flowers
F = "Flowers"
for i, a in enumerate((4.0, 21.0, 40.0), 1):
    one(F, f"Flower_Rustle_{i:02}", "1245423", a, .8, fin=.08, fout=.35, peak=-9)
one(F, "Flower_Pickup", "UI SFX_FEEDBACK_Positive", 0, .6, fout=.25, ch=2, peak=-8)
one(F, "GoldenFlower_Pickup", "freesound_community-mystical", .12, 3, fout=1.5, ch=2, peak=-6)
one(F, "GoldenFlower_Reward", "freesound_community-scale", 0, 2.03, fout=.4, ch=2, peak=-6)
loop(F, "GoldenFlower_Shimmer_Loop", "121189", 5, 5, 1.5, rms=-30)
one(F, "Inventory_Open", "1228561", 0, .3, fout=.05, ch=2, peak=-8)
one(F, "Inventory_Close", "248843", .02, .24, fout=.04, ch=2, peak=-8)

for m in made:
    print(f"{m[0]:12} S_{m[1]:28} {m[2]:6.2f}s {m[3]}ch")
print(len(made), "sounds")
