"""Disegna anteprima.svg delle due basette (viste dal lato esterno) da genera_pcb.py."""
import genera_pcb as g
S=8
def board_svg(b,ox):
    o=[f'<g transform="translate({ox},40)"><rect width="{g.W*S}" height="{g.H*S}" rx="{S}" fill="#1d5c3f"/>']
    for p in b.parts:
        x0,y0,x1,y1=p['outline']
        if p['ref'][0] in 'USDJ':
            o.append(f'<rect x="{x0*S}" y="{y0*S}" width="{(x1-x0)*S}" height="{(y1-y0)*S}" fill="none" stroke="#fff" stroke-opacity=".5" stroke-dasharray="4 3"/>')
            o.append(f'<text x="{(x0+x1)/2*S}" y="{(y0+y1)/2*S}" fill="#fff" fill-opacity=".6" font-size="13" text-anchor="middle">{p["ref"]} {p["value"]}</text>')
    for L,col in (('B.Cu','#4d9bff'),('F.Cu','#f0a030')):
        for l,w,pts,net in b.tracks:
            if l==L: o.append(f'<polyline points="{" ".join(f"{x*S},{y*S}" for x,y in pts)}" fill="none" stroke="{col}" stroke-width="{w*S}" stroke-linecap="round" stroke-linejoin="round" opacity=".9"/>')
    for p in b.parts:
        for num,name,x,y,net,kind in p['pads']:
            if kind=='smd': o.append(f'<rect x="{(x-.7)*S}" y="{(y-.5)*S}" width="{1.4*S}" height="{S}" fill="#d9b25b"/>')
            else:
                r={'tht':.85,'small':.8,'big':.9}[kind]
                o.append(f'<circle cx="{x*S}" cy="{y*S}" r="{r*S}" fill="#d9b25b"/><circle cx="{x*S}" cy="{y*S}" r="{.5*S}" fill="#111"/>')
            if net: o.append(f'<text x="{x*S}" y="{(y-1.2)*S}" fill="#fff" font-size="9" text-anchor="middle">{net}</text>')
    for x,y,n in b.vias: o.append(f'<circle cx="{x*S}" cy="{y*S}" r="{.4*S}" fill="#d9b25b" stroke="#111"/>')
    o.append(f'<text x="{g.W*S/2}" y="-14" font-size="18" text-anchor="middle" fill="#222">{b.title} (lato esterno)</text></g>')
    return ''.join(o)
svg=f'<svg xmlns="http://www.w3.org/2000/svg" width="{g.W*S*2+120}" height="{g.H*S+100}" font-family="Helvetica"><rect width="100%" height="100%" fill="#f4f4f2"/>'
svg+=board_svg(g.fronte(),30)+board_svg(g.retro(),g.W*S+90)
svg+=f'<text x="30" y="{g.H*S+80}" font-size="13" fill="#333">arancio = rame lato esterno (F.Cu), blu = rame lato batteria (B.Cu)</text></svg>'
open('anteprima.svg','w').write(svg)
