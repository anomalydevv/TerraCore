"""Render repeatable rain beds and the two impacts of closing shears."""
import math
import random
import wave
from array import array
from pathlib import Path

rng = random.Random(734)
rate = 44100
def save(name, channels):
    out = array("h")
    for frame in zip(*channels):
        for v in frame:
            out.append(int(32760 * math.tanh(v)))
    with wave.open(str(Path("assets/audio") / (name + ".wav")), "wb") as file:
        file.setparams((len(channels), 2, rate, 0, "NONE", "NONE"))
        file.writeframes(out.tobytes())

def rain():
    n = 12 * rate
    samples = []
    low = mid = 0.
    for i in range(n):
        white = rng.uniform(-1, 1)
        low += .012 * (white - low)
        mid += .39 * (white - mid)
        samples.append((.23 * mid + .65 * low + .035 * white) * (.85+.15*math.cos(i*math.tau*3/n)))
    for _ in range(2400):
        k = rng.randrange(n)
        freq = rng.uniform(720, 6300) * math.tau / rate
        gain = rng.uniform(.035, .24)
        for j in range(690):
            samples[(k+j)%n] += gain*math.exp(-j/125)*math.sin(freq*j*(1+j*.00021))
    return samples

def snip():
    for i in range(rate//3):
        t = i / rate
        yield sum(math.exp(-42*u)*(.5*rng.uniform(-1,1)+.31*math.sin(u*16210)+.21*math.sin(u*26313))
                  for u in (t, t-.087) if u>=0)

if __name__=="__main__":
    save("snip", [snip()])
    save("rain", [rain(),rain()])
