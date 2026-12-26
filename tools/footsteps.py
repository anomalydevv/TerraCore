"""Render Relay material contacts from the original boot recording and resonances."""
from pathlib import Path
import wave
import numpy as np

audio=Path(__file__).resolve().parents[1]/"assets"/"audio"
rng=np.random.default_rng(124)
rate=48000
t=np.arange(int(rate*.46))/rate
with wave.open(str(audio/"tread.wav")) as src:
    assert src.getframerate()==rate and src.getsampwidth()==2
    step=np.frombuffer(src.readframes(src.getnframes()),"<i2").reshape(-1,src.getnchannels()).mean(1)
    step=step/np.max(abs(step))
with wave.open(str(Path(__file__).with_name("boot_contacts.wav"))) as src:
    contacts=np.frombuffer(src.readframes(src.getnframes()),"<i2").reshape(6,len(t))/30000.
def noise(center,width):
    f=np.fft.rfftfreq(len(t),1/rate)
    signal=np.fft.irfft(np.fft.rfft(rng.normal(size=len(t)))*np.exp(-.5*((f-center)/width)**2))
    return signal/np.std(signal)
def ring(freq,decay):
    return np.sin(t*freq*2*np.pi)*np.exp(-decay*t)
def write(name,sound):
    signal=sound*np.minimum(1,t*1500)*np.clip((.46-t)*35,0,1)
    signal=np.tanh(signal*1.25/max(.001,np.max(abs(signal))))
    with wave.open(str(audio/(name+".wav")),"wb") as dst:
        dst.setparams((1,2,rate,0,"NONE",""))
        dst.writeframes((signal*30500).astype("<i2").tobytes())
# frequency, bandwidth, grain count, resonances, damping and sole pressure
surfaces={
    "soil":(370,270,12,[103],34,.7), "grass":(2400,1600,53,[98],40,.47),
    "gravel":(1950,970,34,[212,488],46,.82), "sand":(1260,720,58,[86],42,.42),
    "snow":(610,430,32,[134],29,.34), "wood":(680,470,4,[155,356,520],24,.95),
    "metal":(1800,1240,3,[321,841,1312,2077],15,1.12),
    "glass":(2410,920,3,[920,1750,2760],13,.79),
    "cloth":(207,138,5,[74],42,.24),"belt":(555,333,6,[123,198],36,.58),
    "stone":(1060,740,11,[176,258,625],36,1.05),
    "splash":(930,800,62,[261,386],27,.31)}
for name,(freq,width,grains,modes,damp,pressure) in surfaces.items():
    heel=np.interp(t*rate*.86,np.arange(len(step)),step,right=0)
    signal=heel*pressure+.42*ring(89,32)+.24*noise(122,60)*np.exp(-33*t)
    for f in modes:signal+=.46*ring(f,damp)/len(modes)**.55
    grit=np.zeros_like(t)
    for k in range(grains):
        a=int(rate*rng.uniform(.003,.18 if grains>15 else .078))
        size=int(rate*rng.uniform(.002,.023))
        grit[a:a+size]+=np.hanning(size)*rng.uniform(.04,.25)
    signal+=noise(freq,width)*(.22*np.exp(-39*t)+grit)
    if name=="splash":
        signal+=noise(3400,1700)*np.exp(-13*t)*np.minimum(t*30,1)
        for j in range(6):signal+=np.roll(ring(460+115*j,49),1450*j)*.19
    # Four independent contacts. Use recorded toe scuffs after the initial
    # heel impact and shape the same boot to the damping of each surface.
    soft=name in ("snow","grass","sand","cloth","soil")
    hz=np.fft.rfftfreq(len(t),1/rate)
    cutoff={"snow":1550,"cloth":890,"sand":2400,"soil":1800,"grass":3250,
            "belt":2100,"wood":4000,"splash":5600}.get(name,6400)
    for take,suffix in enumerate(("","_b","_c","_d")):
        sole=contacts[2+take]
        sole=sole/max(.001,np.std(sole))
        sole=np.fft.irfft(np.fft.rfft(sole)/(1+(hz/cutoff)**3))
        scuff=np.interp((t-rng.uniform(.036,.085))*rng.uniform(.89,1.14),t,contacts[take%2],left=0,right=0)
        scuff*=np.exp(-7*np.maximum(t-.135,0))
        response=np.interp(t*rng.uniform(.95,1.05),t,signal,right=0)
        material=noise(freq,width)*grit
        mix=sole*(.125 if soft else .195)+scuff*(.62 if soft else .10)
        # Scatter grit between the heel and toe instead of a single noisy attack.
        onset=rng.uniform(.018,.047)
        response=np.interp(t-onset,t,response,left=0)
        response*=.3+.7*np.minimum(1,t/.087)
        mix+=response*(.13 if soft else .52 if name in ("metal","glass","splash") else .26)
        grains_late=np.interp(t-onset,t,material,left=0)
        mix+=grains_late*(.34 if name=="gravel" else .115 if soft else .044)
        if name in ("grass","sand","snow","gravel"):
            veil=noise(freq*.79,width*.80)
            mix+=veil*(.029 if name!="gravel" else .05)*np.exp(-((t-.135)/.092)**2)
        if name in ("glass","metal"):
            mix+=.085*ring(modes[1],damp*.69)*np.minimum(1,40*t)

        if name in ("wood","belt","stone"):
            mix+=np.interp(t-.063,t,sole,left=0)*.031
        write("step_"+name+suffix,mix)
write("swish",(noise(660,470)+.24*noise(2730,1100))*np.exp(-((t-.092)/.047)**2))
write("impact",ring(94,29)+.32*ring(213,36)+noise(842,712)*np.exp(-42*t))
