#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Generate the spoken voice clips the app plays after Morse.

    tools/gen_voice.py --engine piper --model en_US-ljspeech-high.onnx
    tools/gen_voice.py --engine espeak          # quick, robotic, for dev

Clips go to data/voice/ as 16-bit mono WAV, trimmed and normalised:
    char_<id>.wav   letter name ("Kay")
    phon_<id>.wav   phonetic word ("Kilo")
    word_<WORD>.wav words from data/words/*.txt

<id> must match clip_id() in src/core/clips.cpp: letters and digits as
themselves, prosigns as pro_<LETTERS>, anything else as u<hex code>.

The release build uses Piper with the LJ Speech voice (public domain
dataset); see .github/workflows/build.yml.
"""
import argparse
import array
import io
import os
import re
import subprocess
import sys
import wave

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

def clip_id(symbol):
    if re.fullmatch(r"[A-Z0-9]", symbol):
        return symbol
    if symbol.startswith("<") and symbol.endswith(">"):
        return "pro_" + symbol[1:-1]
    return "u%02x" % ord(symbol)


def read_table():
    """(symbol, spoken, phonetic) from src/core/morse_table.cpp."""
    src = open(os.path.join(ROOT, "src/core/morse_table.cpp"), encoding="utf-8").read()
    rows = re.findall(r'\{"((?:[^"\\]|\\.)*)", "[.-]+", "([^"]*)", "([^"]*)"\}', src)
    out = []
    for sym, spoken, phon in rows:
        sym = sym.encode().decode("unicode_escape")
        out.append((sym, spoken, phon))
    return out


def read_words():
    """(WORD, spoken text) from data/words/*.txt."""
    words = {}
    wdir = os.path.join(ROOT, "data/words")
    for name in sorted(os.listdir(wdir)):
        if not name.endswith(".txt"):
            continue
        for line in open(os.path.join(wdir, name), encoding="utf-8"):
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            word, _, spoken = line.partition("|")
            words[word.strip().upper()] = (spoken or word).strip()
    return words


def clips():
    items = []
    for sym, spoken, phon in read_table():
        cid = clip_id(sym)
        # A capital letter on its own is read as its name ("A" -> "ay").
        items.append(("char_" + cid, spoken))
        items.append(("phon_" + cid, phon))
    for word, spoken in read_words().items():
        if re.fullmatch(r"[A-Z0-9]+", word):
            items.append(("word_" + word, spoken))
    return items


# ---------------------------------------------------------------- audio
def tidy(samples, rate):
    """Trim silence, normalise to -3 dBFS, add short fades.

    The trim threshold is relative to the clip's peak, with generous
    padding, so quiet consonants at the edges ("s", "f", "th") survive.
    """
    peak = max((abs(s) for s in samples), default=1) or 1
    thresh = peak * 0.015
    start = next((i for i, s in enumerate(samples) if abs(s) > thresh), 0)
    end = len(samples) - next((i for i, s in enumerate(reversed(samples)) if abs(s) > thresh), 0)
    pad = int(rate * 0.04)
    samples = samples[max(0, start - pad):min(len(samples), end + pad)]
    gain = 23197 / peak  # -3 dBFS
    fade = int(rate * 0.01)
    out = array.array("h")
    n = len(samples)
    for i, s in enumerate(samples):
        g = gain
        if i < fade:
            g *= i / fade
        elif i > n - fade:
            g *= (n - i) / fade
        out.append(max(-32768, min(32767, int(s * g))))
    return out


def segments(samples, rate, min_gap_ms=90):
    """Split speech at pauses: list of (start, end) sample ranges."""
    peak = max((abs(s) for s in samples), default=1) or 1
    thresh = peak * 0.02
    frame = int(rate * 0.01)
    loud = []
    for i in range(0, len(samples), frame):
        chunk = samples[i:i + frame]
        loud.append(max((abs(s) for s in chunk), default=0) > thresh)
    min_gap = max(1, min_gap_ms // 10)
    segs, start, quiet = [], None, 0
    for f, is_loud in enumerate(loud):
        if is_loud:
            if start is None:
                start = f
            quiet = 0
        elif start is not None:
            quiet += 1
            if quiet >= min_gap:
                segs.append((start * frame, (f - quiet + 1) * frame))
                start, quiet = None, 0
    if start is not None:
        segs.append((start * frame, len(samples)))
    return segs


FALLBACKS = []


def say(synth, text):
    """Synthesise one clip.

    A lone letter or short word said by itself comes out clipped and
    garbled from neural voices. Saying it three times in a phrase
    ("Kay, Kay, Kay.") gives it natural timing; the middle one is kept.
    Falls back to saying it once if the pauses cannot be found.
    """
    single = " " not in text and "," not in text
    if single:
        samples, rate = synth(f"{text}, {text}, {text}.")
        segs = segments(samples, rate)
        if len(segs) == 3:
            a, b = segs[1]
            mid = samples[max(0, a - int(rate * 0.06)):min(len(samples), b + int(rate * 0.06))]
            return array.array("h", mid), rate
        FALLBACKS.append(f"{text} ({len(segs)} parts)")
    end = "" if text[-1:] in ".?!" else "."
    return synth(text + end)


def read_wav_bytes(data):
    with wave.open(io.BytesIO(data)) as w:
        assert w.getsampwidth() == 2, "need 16-bit audio"
        rate, ch = w.getframerate(), w.getnchannels()
        a = array.array("h", w.readframes(w.getnframes()))
    if ch > 1:
        a = array.array("h", a[::ch])
    return a, rate


def write_wav(path, samples, rate):
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(rate)
        w.writeframes(samples.tobytes())


def synth_espeak(text):
    data = subprocess.run(["espeak-ng", "-v", "en-us", "-s", "150", "--stdout", text],
                          check=True, capture_output=True).stdout
    return read_wav_bytes(data)


class PiperSynth:
    # Slower and steadier than the defaults, for clear single words.
    LENGTH_SCALE = 1.2
    NOISE_SCALE = 0.5
    NOISE_W = 0.6

    def __init__(self, model):
        from piper import PiperVoice  # pip install piper-tts
        self.voice = PiperVoice.load(model)
        self.config = None
        try:
            from piper import SynthesisConfig
            self.config = SynthesisConfig(length_scale=self.LENGTH_SCALE, noise_scale=self.NOISE_SCALE,
                                          noise_w_scale=self.NOISE_W)
        except (ImportError, TypeError):
            pass

    def __call__(self, text):
        buf = io.BytesIO()
        with wave.open(buf, "wb") as w:
            if hasattr(self.voice, "synthesize_wav"):
                if self.config is not None:
                    self.voice.synthesize_wav(text, w, syn_config=self.config)
                else:
                    self.voice.synthesize_wav(text, w)
            else:
                self.voice.synthesize(text, w, length_scale=self.LENGTH_SCALE, noise_scale=self.NOISE_SCALE,
                                      noise_w=self.NOISE_W)
        return read_wav_bytes(buf.getvalue())


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--engine", choices=["piper", "espeak"], default="piper")
    ap.add_argument("--model", help="Piper .onnx voice model")
    ap.add_argument("--out", default=os.path.join(ROOT, "data/voice"))
    args = ap.parse_args()

    if args.engine == "piper":
        if not args.model:
            sys.exit("--model is required with --engine piper")
        synth = PiperSynth(args.model)
    else:
        synth = synth_espeak

    os.makedirs(args.out, exist_ok=True)
    items = clips()
    for i, (name, text) in enumerate(items, 1):
        samples, rate = say(synth, text)
        write_wav(os.path.join(args.out, name + ".wav"), tidy(samples, rate), rate)
        if i % 25 == 0 or i == len(items):
            print(f"{i}/{len(items)} clips", flush=True)
    if FALLBACKS:
        print(f"said once, without the carrier phrase: {len(FALLBACKS)}: " + ", ".join(FALLBACKS))


if __name__ == "__main__":
    main()
