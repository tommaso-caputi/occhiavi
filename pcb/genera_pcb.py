#!/usr/bin/env python3
"""Genera i due progetti KiCad di Occhiavi: basetta fronte e basetta retro (32 x 56 mm).

Coordinate in mm, origine nell'angolo in alto a sinistra della basetta, viste dal lato
esterno di ciascuna basetta (lato componenti = F.Cu). Il retro e' visto dal suo lato esterno,
quindi destra e sinistra sono speculari rispetto al fronte: i fori di collegamento combaciano.

Uso: python3 genera_pcb.py   (crea fronte/ e retro/ accanto a questo file)
"""
import os, uuid, json

OX, OY = 100.0, 60.0          # posizione della basetta sul foglio KiCad
W, H = 32.0, 56.0
HERE = os.path.dirname(os.path.abspath(__file__))


def u():
    return str(uuid.uuid4())


def q(s):
    return '"' + s.replace('"', '\\"') + '"'


def f(v):
    return f"{v:.4f}".rstrip("0").rstrip(".")


# ---------------------------------------------------------------- modello
class Board:
    def __init__(self, name, title):
        self.name, self.title = name, title
        self.nets = [""]
        self.parts = []      # dict: ref, value, desc, x, y, pads, outline, silk
        self.tracks = []     # (layer, width, [(x,y),...], net)
        self.vias = []       # (x, y, net)
        self.texts = []      # (layer, x, y, text, size)

    def net(self, n):
        if n and n not in self.nets:
            self.nets.append(n)
        return self.nets.index(n) if n else 0

    def part(self, ref, value, desc, outline, pads, labels=True, sym_pins=None):
        """outline: (x0,y0,x1,y1) assoluti; pads: [(num, nome, x, y, net, kind)]"""
        x0, y0, x1, y1 = outline
        self.parts.append(dict(ref=ref, value=value, desc=desc, outline=outline,
                               cx=(x0 + x1) / 2, cy=(y0 + y1) / 2, pads=pads,
                               labels=labels, uuid=u()))
        for p in pads:
            self.net(p[4])

    def track(self, layer, width, pts, net):
        self.net(net)
        self.tracks.append((layer, width, pts, net))

    def via(self, x, y, net):
        self.vias.append((x, y, net))

    def text(self, layer, x, y, s, size=1.0):
        self.texts.append((layer, x, y, s, size))


# ---------------------------------------------------------------- PCB
def pad_sexpr(b, p, cx, cy):
    num, name, x, y, net, kind = p
    rx, ry = x - cx, y - cy
    n = b.net(net)
    netpart = f'(net {n} {q(net)})' if net else ''
    if kind == 'smd':
        return (f'(pad {q(num)} smd rect (at {f(rx)} {f(ry)}) (size 1.4 1) '
                f'(layers "F.Cu" "F.Mask" "F.Paste") {netpart} (uuid {q(u())}))')
    size, drill = {'tht': (1.7, 1.0), 'small': (1.6, 1.0), 'big': (1.8, 1.0)}[kind]
    shape = 'rect' if num == '1' and kind != 'small' else 'circle'
    return (f'(pad {q(num)} thru_hole {shape} (at {f(rx)} {f(ry)}) (size {size} {size}) '
            f'(drill {drill}) (layers "*.Cu" "*.Mask") {netpart} (uuid {q(u())}))')


def line(layer, x0, y0, x1, y1, w=0.12):
    return (f'(fp_line (start {f(x0)} {f(y0)}) (end {f(x1)} {f(y1)}) '
            f'(stroke (width {w}) (type solid)) (layer {q(layer)}) (uuid {q(u())}))')


def fp_text(layer, x, y, s, size=0.8, mirror=False):
    just = ' (justify mirror)' if mirror else ''
    return (f'(fp_text user {q(s)} (at {f(x)} {f(y)}) (layer {q(layer)}) (uuid {q(u())}) '
            f'(effects (font (size {size} {size}) (thickness {f(size*0.15)})){just}))')


def footprint(b, p):
    cx, cy = p['cx'], p['cy']
    x0, y0, x1, y1 = [v - c for v, c in zip(p['outline'], (cx, cy, cx, cy))]
    out = [f'(footprint {q("Occhiavi:" + p["value"].replace(" ", "_"))} (layer "F.Cu") (uuid {q(p["uuid"])})',
           f'(at {f(OX + cx)} {f(OY + cy)})',
           f'(property "Reference" {q(p["ref"])} (at {f(x0 + 0.3)} {f(y0 + 0.9)}) (layer "F.SilkS") (hide yes) (uuid {q(u())}) '
           f'(effects (font (size 0.8 0.8) (thickness 0.12)) (justify left)))',
           f'(property "Value" {q(p["value"])} (at 0 0) (layer "F.Fab") (uuid {q(u())}) '
           f'(effects (font (size 0.8 0.8) (thickness 0.12))))',
           f'(property "Description" {q(p["desc"])} (at 0 0) (layer "F.Fab") (hide yes) (uuid {q(u())}) '
           f'(effects (font (size 0.8 0.8) (thickness 0.12))))',
           f'(path {q("/" + p["uuid"])}) (sheetname "Root") (sheetfile {q(b.name + ".kicad_sch")})',
           '(attr smd)' if all(pp[5] == 'smd' for pp in p['pads']) else '(attr through_hole)']
    # sagoma del modulo: Fab sempre, Silk solo dentro la basetta
    for lay in ('F.Fab', 'F.CrtYd'):
        out += [line(lay, x0, y0, x1, y0, 0.05 if lay == 'F.CrtYd' else 0.1),
                line(lay, x1, y0, x1, y1, 0.05 if lay == 'F.CrtYd' else 0.1),
                line(lay, x1, y1, x0, y1, 0.05 if lay == 'F.CrtYd' else 0.1),
                line(lay, x0, y1, x0, y0, 0.05 if lay == 'F.CrtYd' else 0.1)]
    if p.get('silk', True) and p['ref'][0] in 'USD':
        sx0, sy0 = max(x0, -cx + 0.25), max(y0, -cy + 0.25)
        sx1, sy1 = min(x1, W - cx - 0.25), min(y1, H - cy - 0.25)
        out += [line('F.SilkS', sx0, sy0, sx1, sy0), line('F.SilkS', sx1, sy0, sx1, sy1),
                line('F.SilkS', sx1, sy1, sx0, sy1), line('F.SilkS', sx0, sy1, sx0, sy0)]
    out += [pad_sexpr(b, pp, cx, cy) for pp in p['pads']]
    out.append(')')
    return '\n  '.join(out)


def write_pcb(b, path):
    s = ['(kicad_pcb (version 20241229) (generator "occhiavi_py") (generator_version "9.0")',
         '(general (thickness 1.6) (legacy_teardrops no))', '(paper "A4")',
         f'(title_block (title {q(b.title)}) (rev "1") (company "Occhiavi"))',
         '(layers (0 "F.Cu" signal) (2 "B.Cu" signal) (9 "F.Adhes" user "F.Adhesive") (11 "B.Adhes" user "B.Adhesive") '
         '(13 "F.Paste" user) (15 "B.Paste" user) (5 "F.SilkS" user "F.Silkscreen") (7 "B.SilkS" user "B.Silkscreen") '
         '(1 "F.Mask" user) (3 "B.Mask" user) (17 "Dwgs.User" user "User.Drawings") (19 "Cmts.User" user "User.Comments") '
         '(25 "Edge.Cuts" user) (27 "Margin" user) (31 "F.CrtYd" user "F.Courtyard") (29 "B.CrtYd" user "B.Courtyard") '
         '(35 "F.Fab" user) (33 "B.Fab" user))',
         '(setup (pad_to_mask_clearance 0) (allow_soldermask_bridges_in_footprints no) '
         '(pcbplotparams (layerselection 0x00010fc_ffffffff) (plot_on_all_layers_selection 0x0000000_00000000) '
         '(disableapertmacros no) (usegerberextensions no) (usegerberattributes yes) (usegerberadvancedattributes yes) '
         '(creategerberjobfile yes) (dashed_line_dash_ratio 12.000000) (dashed_line_gap_ratio 3.000000) '
         '(svgprecision 4) (plotframeref no) (mode 1) (useauxorigin no) (hpglpennumber 1) (hpglpenspeed 20) '
         '(hpglpendiameter 15.000000) (pdf_front_fp_property_popups yes) (pdf_back_fp_property_popups yes) '
         '(pdf_metadata yes) (pdf_single_document no) (dxfpolygonmode yes) (dxfimperialunits yes) '
         '(dxfusepcbnewfont yes) (psnegative no) (psa4output no) (plot_black_and_white yes) (plotinvisibletext no) '
         '(sketchpadsonfab no) (plotpadnumbers no) (hidednponfab no) (sketchdnponfab yes) (crossoutdnponfab yes) '
         '(subtractmaskfromsilk no) (outputformat 1) (mirror no) (drillshape 0) (scaleselection 1) '
         '(outputdirectory "gerber/")))']
    s += [f'(net {i} {q(n)})' for i, n in enumerate(b.nets)]
    for p in b.parts:
        s.append(footprint(b, p))
    # bordo con angoli arrotondati r=1
    r = 1.0
    x0, y0, x1, y1 = OX, OY, OX + W, OY + H
    edges = [((x0 + r, y0), (x1 - r, y0)), ((x1, y0 + r), (x1, y1 - r)),
             ((x1 - r, y1), (x0 + r, y1)), ((x0, y1 - r), (x0, y0 + r))]
    for (a, c) in edges:
        s.append(f'(gr_line (start {f(a[0])} {f(a[1])}) (end {f(c[0])} {f(c[1])}) (stroke (width 0.1) (type solid)) '
                 f'(layer "Edge.Cuts") (uuid {q(u())}))')
    k = 0.2929 * r
    for (sx, sy, mx, my, ex, ey) in [
            (x0, y0 + r, x0 + k, y0 + k, x0 + r, y0), (x1 - r, y0, x1 - k, y0 + k, x1, y0 + r),
            (x1, y1 - r, x1 - k, y1 - k, x1 - r, y1), (x0 + r, y1, x0 + k, y1 - k, x0, y1 - r)]:
        s.append(f'(gr_arc (start {f(sx)} {f(sy)}) (mid {f(mx)} {f(my)}) (end {f(ex)} {f(ey)}) '
                 f'(stroke (width 0.1) (type solid)) (layer "Edge.Cuts") (uuid {q(u())}))')
    for (layer, x, y, t, size) in b.texts:
        mir = ' (justify mirror)' if layer.startswith('B.') else ''
        s.append(f'(gr_text {q(t)} (at {f(OX + x)} {f(OY + y)}) (layer {q(layer)}) (uuid {q(u())}) '
                 f'(effects (font (size {size} {size}) (thickness {f(size * 0.15)})){mir}))')
    for (layer, width, pts, net) in b.tracks:
        for a, c in zip(pts, pts[1:]):
            s.append(f'(segment (start {f(OX + a[0])} {f(OY + a[1])}) (end {f(OX + c[0])} {f(OY + c[1])}) '
                     f'(width {width}) (layer {q(layer)}) (net {b.net(net)}) (uuid {q(u())}))')
    for (x, y, net) in b.vias:
        s.append(f'(via (at {f(OX + x)} {f(OY + y)}) (size 0.8) (drill 0.4) (layers "F.Cu" "B.Cu") '
                 f'(net {b.net(net)}) (uuid {q(u())}))')
    s.append(')')
    open(path, 'w').write('\n'.join(s) + '\n')


# ---------------------------------------------------------------- schema
def write_sch(b, path):
    """Uno schema semplice: ogni modulo e' un rettangolo con i pin a sinistra,
    ogni pin porta un'etichetta globale con il nome della rete."""
    libs, insts = [], []
    root = u()
    col_x, y = 40.64, 30.48
    for i, p in enumerate(b.parts):
        pads = p['pads']
        n = len(pads)
        lib_id = 'Occhiavi:' + p['value'].replace(' ', '_')
        hgt = (n + 1) * 2.54
        pins = []
        for k, pp in enumerate(pads):
            py = -(k + 1) * 2.54 + hgt / 2
            py = round(py / 1.27) * 1.27
            pins.append((pp, py))
        body = (f'(symbol {q(p["value"].replace(" ", "_") + "_0_1")} '
                f'(rectangle (start 0 {f(hgt / 2)}) (end 15.24 {f(-hgt / 2)}) '
                f'(stroke (width 0.254) (type default)) (fill (type background))))')
        pin_s = ' '.join(
            f'(pin passive line (at -2.54 {f(py)} 0) (length 2.54) (name {q(pp[1])} (effects (font (size 1.27 1.27)))) '
            f'(number {q(pp[0])} (effects (font (size 1.27 1.27)))))' for pp, py in pins)
        libs.append(
            f'(symbol {q(lib_id)} (exclude_from_sim no) (in_bom yes) (on_board yes) '
            f'(property "Reference" {q(p["ref"][0] if p["ref"][0] != "J" else "J")} (at 0 {f(hgt / 2 + 1.27)} 0) (effects (font (size 1.27 1.27)) (justify left))) '
            f'(property "Value" {q(p["value"])} (at 0 {f(-hgt / 2 - 1.27)} 0) (effects (font (size 1.27 1.27)) (justify left))) '
            f'(property "Footprint" "" (at 0 0 0) (effects (font (size 1.27 1.27)) (hide yes))) '
            f'(property "Datasheet" "" (at 0 0 0) (effects (font (size 1.27 1.27)) (hide yes))) '
            f'(property "Description" {q(p["desc"])} (at 0 0 0) (effects (font (size 1.27 1.27)) (hide yes))) '
            f'{body} (symbol {q(p["value"].replace(" ", "_") + "_1_1")} {pin_s}))')
        sx = col_x + (i % 2) * 81.28
        if i % 2 == 0 and i:
            y += max(hgt, prev_h) + 12.7
        prev_h = hgt if i % 2 == 0 else max(prev_h, hgt)
        sy = y + hgt / 2
        sy = round(sy / 2.54) * 2.54
        pin_uuids = ' '.join(f'(pin {q(pp[0])} (uuid {q(u())}))' for pp, _ in pins)
        insts.append(
            f'(symbol (lib_id {q(lib_id)}) (at {f(sx)} {f(sy)} 0) (unit 1) (exclude_from_sim no) (in_bom yes) (on_board yes) (dnp no) '
            f'(uuid {q(p["uuid"])}) '
            f'(property "Reference" {q(p["ref"])} (at {f(sx)} {f(sy - hgt / 2 - 1.27)} 0) (effects (font (size 1.27 1.27)) (justify left))) '
            f'(property "Value" {q(p["value"])} (at {f(sx)} {f(sy + hgt / 2 + 1.27)} 0) (effects (font (size 1.27 1.27)) (justify left))) '
            f'(property "Footprint" {q("Occhiavi:" + p["value"].replace(" ", "_"))} (at {f(sx)} {f(sy)} 0) (effects (font (size 1.27 1.27)) (hide yes))) '
            f'(property "Datasheet" "" (at {f(sx)} {f(sy)} 0) (effects (font (size 1.27 1.27)) (hide yes))) '
            f'(property "Description" {q(p["desc"])} (at {f(sx)} {f(sy)} 0) (effects (font (size 1.27 1.27)) (hide yes))) '
            f'{pin_uuids} (instances (project {q(b.name)} (path {q("/" + root)} (reference {q(p["ref"])}) (unit 1)))))')
        for pp, py in pins:
            ly = sy - py
            if pp[4]:
                insts.append(
                    f'(global_label {q(pp[4])} (shape passive) (at {f(sx - 2.54)} {f(ly)} 180) (fields_autoplaced yes) '
                    f'(effects (font (size 1.27 1.27)) (justify right)) (uuid {q(u())}))')
            else:
                insts.append(f'(no_connect (at {f(sx - 2.54)} {f(ly)}) (uuid {q(u())}))')
    s = ['(kicad_sch (version 20250114) (generator "occhiavi_py") (generator_version "9.0")',
         f'(uuid {q(root)})', '(paper "A4")',
         f'(title_block (title {q(b.title)}) (rev "1") (company "Occhiavi"))',
         '(lib_symbols ' + '\n'.join(libs) + ')'] + insts
    s.append(f'(text {q(NOTE_SCH[b.name])} (exclude_from_sim no) (at 160 30 0) '
             f'(effects (font (size 1.5 1.5)) (justify left top)) (uuid {q(u())}))')
    s.append(f'(sheet_instances (path "/" (page "1")))')
    s.append(')')
    open(path, 'w').write('\n'.join(s) + '\n')


def write_pro(b, path):
    pro = {
        "board": {"design_settings": {
            "defaults": {"board_outline_line_width": 0.1, "copper_line_width": 0.2},
            "rules": {"min_clearance": 0.2, "min_track_width": 0.2, "min_via_diameter": 0.6,
                      "min_through_hole_diameter": 0.3, "min_copper_edge_clearance": 0.3,
                      "min_hole_clearance": 0.25, "min_hole_to_hole": 0.25, "min_silk_clearance": 0.0},
            "rule_severities": {"silk_over_copper": "ignore", "silk_overlap": "ignore",
                                "silk_edge_clearance": "ignore", "lib_footprint_issues": "ignore",
                                "lib_footprint_mismatch": "ignore", "courtyards_overlap": "ignore"}}},
        "meta": {"filename": b.name + ".kicad_pro", "version": 1},
        "net_settings": {"classes": [{"name": "Default", "clearance": 0.2, "track_width": 0.3,
                                      "via_diameter": 0.8, "via_drill": 0.4}], "meta": {"version": 3}},
        "schematic": {"legacy_lib_dir": "", "legacy_lib_list": []},
    }
    json.dump(pro, open(path, 'w'), indent=2)


NOTE_SCH = {
    'fronte': 'Occhiavi, basetta fronte (32 x 56 mm).\\nModuli: ESP32-C3 SuperMini, OLED 0,96\\" I2C, TTP223.\\n'
              'J1 porta VSYS e GND dalla basetta retro con due fili rigidi.\\n'
              'H1 e anche GND; H2 e H3 solo meccanici (fili rigidi a 11 mm).',
    'retro': 'Occhiavi, basetta retro (32 x 56 mm).\\nTP4056H con protezione, interruttore SS12D00, LiPo su J3.\\n'
             'D1 (1N5817) impedisce che i 5 V della USB dell ESP32 arrivino alla batteria.\\n'
             'In alternativa a D1 si chiude JP1 con una goccia di stagno: piu autonomia, ma\\n'
             'allora NON collegare la USB dell ESP32 con l interruttore acceso.',
}


# ---------------------------------------------------------------- basetta FRONTE
def fronte():
    b = Board('fronte', 'Occhiavi - basetta fronte')
    L, R = 2.03, 17.27                       # colonne dei pin della SuperMini
    ys = [52.1 - 2.54 * k for k in range(8)]  # dal basso (lato USB) verso l'alto
    left = ['5V', 'GND', '3V3', 'GPIO4', 'GPIO3', 'GPIO2', 'GPIO1', 'GPIO0']
    right = ['GPIO5', 'GPIO6', 'GPIO7', 'GPIO8', 'GPIO9', 'GPIO10', 'GPIO20', 'GPIO21']
    netmap = {'5V': 'VSYS', 'GND': 'GND', '3V3': '+3V3', 'GPIO5': 'TOUCH', 'GPIO6': 'SDA', 'GPIO7': 'SCL'}
    pads = [(str(k + 1), n, L, ys[k], netmap.get(n, ''), 'tht') for k, n in enumerate(left)]
    pads += [(str(k + 9), n, R, ys[k], netmap.get(n, ''), 'tht') for k, n in enumerate(right)]
    b.part('U1', 'ESP32-C3 SuperMini', 'Modulo ESP32-C3 SuperMini, lato componenti verso l esterno, USB-C in basso',
           (0.65, 32.0, 18.65, 54.5), pads)
    b.part('U2', 'OLED 0.96 I2C', 'Display OLED 0,96" 128x64 SSD1306 I2C, pin GND VCC SCL SDA',
           (2.5, 2.4, 29.5, 30.4),
           [('1', 'GND', 12.19, 3.87, 'GND', 'tht'), ('2', 'VCC', 14.73, 3.87, '+3V3', 'tht'),
            ('3', 'SCL', 17.27, 3.87, 'SCL', 'tht'), ('4', 'SDA', 19.81, 3.87, 'SDA', 'tht')])
    b.part('U3', 'TTP223', 'Modulo touch TTP223',
           (19.4, 36.0, 30.4, 51.0),
           [('1', 'GND', 22.35, 49.6, 'GND', 'tht'), ('2', 'I/O', 24.89, 49.6, 'TOUCH', 'tht'),
            ('3', 'VCC', 27.43, 49.6, '+3V3', 'tht')])
    b.part('J1', 'Collegamento retro', 'Due fili rigidi verso la basetta retro: GND e VSYS',
           (0.4, 25.6, 2.3, 30.0),
           [('1', 'GND', 1.35, 26.5, 'GND', 'small'), ('2', 'VSYS', 1.35, 29.04, 'VSYS', 'small')])
    b.part('H1', 'Distanziale GND', 'Filo rigido d angolo, anche GND', (1.2, 0.5, 2.9, 2.2),
           [('1', 'GND', 2.03, 1.33, 'GND', 'small')])
    b.part('H2', 'Distanziale', 'Filo rigido d angolo', (29.1, 0.5, 30.8, 2.2),
           [('1', '~', 29.97, 1.33, '', 'small')])
    b.part('H3', 'Distanziale', 'Filo rigido d angolo', (29.1, 53.8, 30.8, 55.5),
           [('1', '~', 29.97, 54.67, '', 'small')])

    # piste sul lato esterno (F.Cu): 3V3 e GND
    b.track('F.Cu', 0.3, [(L, 47.02), (3.3, 45.75), (27.43, 45.75), (27.43, 49.6)], '+3V3')
    b.track('F.Cu', 0.3, [(23.0, 45.75), (23.0, 8.0), (14.73, 8.0), (14.73, 3.87)], '+3V3')
    b.track('F.Cu', 0.4, [(2.03, 1.33), (12.19, 1.33), (12.19, 3.87)], 'GND')
    b.track('F.Cu', 0.4, [(2.03, 1.33), (1.35, 2.01), (1.35, 26.5)], 'GND')
    b.track('F.Cu', 0.3, [(L, 49.56), (3.3, 50.83), (21.0, 50.83), (22.35, 49.48), (22.35, 49.6)], 'GND')
    # piste sul lato batteria (B.Cu)
    b.track('B.Cu', 0.5, [(1.35, 29.04), (3.6, 29.04), (3.6, 52.1), (L, 52.1)], 'VSYS')
    b.track('B.Cu', 0.4, [(1.35, 26.5), (10.0, 26.5), (10.0, 50.83)], 'GND')
    b.via(10.0, 50.83, 'GND')
    b.track('B.Cu', 0.3, [(R, 47.02), (19.0, 47.02), (19.0, 7.5), (17.27, 5.77), (17.27, 3.87)], 'SCL')
    b.track('B.Cu', 0.3, [(R, 49.56), (20.6, 49.56), (20.6, 6.5), (19.81, 5.71), (19.81, 3.87)], 'SDA')
    b.track('B.Cu', 0.3, [(R, 52.1), (23.6, 52.1), (24.89, 50.81), (24.89, 49.6)], 'TOUCH')

    # scritte sul lato batteria (si leggono guardando quel lato)
    b.text('B.SilkS', 16, 14, 'OCCHIAVI', 1.6)
    b.text('B.SilkS', 16, 17, 'fronte v1', 1.0)
    b.text('B.SilkS', 16, 20, 'lato batteria', 0.8)
    b.text('B.SilkS', 6.2, 26.5, 'GND', 0.7)
    b.text('B.SilkS', 6.2, 29.6, 'VSYS', 0.7)
    # scritte sul lato esterno, nelle zone che restano visibili
    b.text('F.SilkS', 9.65, 31.2, 'ESP32-C3 USB giu', 0.7)
    b.text('F.SilkS', 4.4, 26.5, 'G', 0.7)
    b.text('F.SilkS', 4.4, 29.04, 'V', 0.7)
    for k, n in enumerate(['G', 'V', 'C', 'D']):
        b.text('F.SilkS', 12.19 + 2.54 * k, 5.9, n, 0.7)
    return b


# ---------------------------------------------------------------- basetta RETRO
def retro():
    b = Board('retro', 'Occhiavi - basetta retro')
    b.part('U4', 'TP4056H', 'Caricatore LiPo TP4056H USB-C con protezione, USB in basso',
           (7.5, 27.5, 24.5, 55.5),
           [('1', 'OUT+', 8.9, 29.5, 'VOUT', 'big'), ('2', 'B+', 13.3, 29.5, 'BAT+', 'big'),
            ('3', 'B-', 18.7, 29.5, 'BAT-', 'big'), ('4', 'OUT-', 23.1, 29.5, 'GND', 'big')])
    b.part('SW1', 'SS12D00', 'Interruttore a scorrimento 3 pin', (2.9, 7.1, 11.4, 10.8),
           [('1', 'A', 4.57, 8.95, '', 'big'), ('2', 'C', 7.11, 8.95, 'VOUT', 'big'),
            ('3', 'B', 9.65, 8.95, 'SW', 'big')])
    b.part('D1', '1N5817', 'Diodo Schottky 1A, catodo (fascetta) verso VSYS', (2.6, 12.4, 5.4, 24.8),
           [('1', 'K', 4.0, 23.66, 'VSYS', 'big'), ('2', 'A', 4.0, 13.5, 'SW', 'big')])
    b.part('JP1', 'Ponticello', 'Ponticello a stagno al posto di D1', (6.0, 17.0, 7.6, 20.0),
           [('1', 'A', 6.8, 17.7, 'SW', 'smd'), ('2', 'B', 6.8, 19.3, 'VSYS', 'smd')])
    b.part('J3', 'LiPo', 'Fili della batteria LiPo', (12.3, 2.5, 19.7, 4.5),
           [('1', '+', 13.3, 3.5, 'BAT+', 'big'), ('2', '-', 18.7, 3.5, 'BAT-', 'big')])
    b.part('J2', 'Collegamento fronte', 'Due fili rigidi verso la basetta fronte: GND e VSYS',
           (29.7, 25.6, 31.6, 30.0),
           [('1', 'GND', 30.65, 26.5, 'GND', 'small'), ('2', 'VSYS', 30.65, 29.04, 'VSYS', 'small')])
    b.part('H1', 'Distanziale GND', 'Filo rigido d angolo, anche GND', (29.1, 0.5, 30.8, 2.2),
           [('1', 'GND', 29.97, 1.33, 'GND', 'small')])
    b.part('H2', 'Distanziale', 'Filo rigido d angolo', (1.2, 0.5, 2.9, 2.2),
           [('1', '~', 2.03, 1.33, '', 'small')])
    b.part('H3', 'Distanziale', 'Filo rigido d angolo', (1.2, 53.8, 2.9, 55.5),
           [('1', '~', 2.03, 54.67, '', 'small')])

    b.track('F.Cu', 0.6, [(13.3, 3.5), (13.3, 29.5)], 'BAT+')
    b.track('F.Cu', 0.6, [(18.7, 3.5), (18.7, 29.5)], 'BAT-')
    b.track('F.Cu', 0.6, [(8.9, 29.5), (8.9, 10.7), (7.11, 8.95)], 'VOUT')
    b.track('B.Cu', 0.6, [(9.65, 8.95), (9.65, 12.0), (5.5, 12.0), (4.0, 13.5)], 'SW')
    b.track('F.Cu', 0.6, [(4.0, 13.5), (6.8, 16.3), (6.8, 17.7)], 'SW')
    b.track('F.Cu', 0.6, [(4.0, 23.66), (6.8, 20.86), (6.8, 19.3)], 'VSYS')
    b.track('B.Cu', 0.6, [(4.0, 23.66), (4.0, 25.0), (28.0, 25.0), (28.0, 29.04), (30.65, 29.04)], 'VSYS')
    b.track('F.Cu', 0.6, [(23.1, 29.5), (26.1, 26.5), (30.65, 26.5)], 'GND')
    b.track('F.Cu', 0.6, [(30.65, 26.5), (30.65, 2.01), (29.97, 1.33)], 'GND')

    b.text('F.SilkS', 13.3, 1.4, '+', 1.2)
    b.text('F.SilkS', 18.7, 1.4, '-', 1.2)
    b.text('F.SilkS', 16, 5.9, 'LiPo', 0.8)
    b.text('F.SilkS', 7.1, 6.0, 'ON/OFF', 0.7)
    b.text('F.SilkS', 1.6, 18.6, 'D1', 0.7)
    b.text('F.SilkS', 9.3, 18.5, 'JP1', 0.7)
    b.text('F.SilkS', 8.9, 31.6, 'O+', 0.6)
    b.text('F.SilkS', 13.3, 31.6, 'B+', 0.6)
    b.text('F.SilkS', 18.7, 31.6, 'B-', 0.6)
    b.text('F.SilkS', 23.1, 31.6, 'O-', 0.6)
    b.text('F.SilkS', 28.6, 26.5, 'G', 0.7)
    b.text('F.SilkS', 28.6, 30.3, 'V', 0.7)
    b.text('F.SilkS', 16, 20.5, 'OCCHIAVI', 1.4)
    b.text('F.SilkS', 16, 23.0, 'retro v1', 0.9)
    b.text('B.SilkS', 16, 14, 'lato batteria', 0.8)
    b.text('B.SilkS', 16, 40, 'Kapton qui', 0.8)
    return b


def emit(b):
    d = os.path.join(HERE, b.name)
    os.makedirs(d, exist_ok=True)
    write_pcb(b, os.path.join(d, b.name + '.kicad_pcb'))
    write_sch(b, os.path.join(d, b.name + '.kicad_sch'))
    write_pro(b, os.path.join(d, b.name + '.kicad_pro'))
    print('scritto', d)


if __name__ == '__main__':
    emit(fronte())
    emit(retro())
