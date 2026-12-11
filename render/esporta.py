"""Esporta le due basette da ../pcb/genera_pcb.py in pcb.json per la scena 3D."""
import json, os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'pcb'))
import genera_pcb as g
out = {}
for b in (g.fronte(), g.retro()):
    out[b.name] = dict(
        parts=[dict(ref=p['ref'], value=p['value'], outline=p['outline'],
                    pads=[dict(num=a, name=n, x=x, y=y, net=net, kind=k) for a, n, x, y, net, k in p['pads']])
               for p in b.parts],
        tracks=[dict(layer=l, w=w, pts=pts, net=n) for l, w, pts, n in b.tracks],
        vias=[dict(x=x, y=y) for x, y, n in b.vias],
        texts=[dict(layer=l, x=x, y=y, s=s, size=z) for l, x, y, s, z in b.texts])
json.dump(out, open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'pcb.json'), 'w'))
print('pcb.json scritto')
