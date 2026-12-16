"""Follow the exec chain in an exported Blueprint graph text from a start node. Usage: bpchain.py file graph startnode [depth]"""
import re, sys
f, gname, start = sys.argv[1], sys.argv[2], sys.argv[3]; depth = int(sys.argv[4]) if len(sys.argv) > 4 else 40
s = open(f).read()
parts = re.split(r'(?m)^===== GRAPH (.+?) =====$', s)
body = next(parts[i + 1] for i in range(1, len(parts), 2) if parts[i] == gname)
nodes = {}
for b in re.split(r'(?=^Begin Object Class=)', body, flags=re.M):
    m = re.match(r'Begin Object Class=(\S+) Name="([^"]+)"', b)
    if not m: continue
    pins = []
    for pm in re.finditer(r'CustomProperties Pin \((.*?)\)\n', b):
        p = pm.group(1)
        pn = re.search(r'PinName="([^"]*)"', p); d = re.search(r'Direction="(\w+)"', p); cat = re.search(r'PinCategory="(\w*)"', p)
        lt = re.search(r'LinkedTo=\(([^)]*)\)', p); dv = re.search(r'DefaultValue="([^"]*)"', p); do = re.search(r'DefaultObject="([^"]*)"', p)
        links = [x.split(' ')[0] for x in lt.group(1).split(',') if x.strip()] if lt else []
        pins.append(dict(name=pn.group(1) if pn else '', out=bool(d), cat=cat.group(1) if cat else '', links=links, default=(dv.group(1) if dv else '') or (do.group(1) if do else '')))
    mem = re.findall(r'MemberName="([^"]+)"', b); cn = re.search(r'CustomFunctionName="([^"]+)"', b)
    label = cn.group(1) if cn else (mem[0] if mem else '')
    vt = re.search(r'VariableReference=\(MemberName="([^"]+)"', b)
    nodes[m.group(2)] = dict(cls=m.group(1).split('.')[-1], label=label, pins=pins, disabled='EnabledState=Disabled' in b)
def show(n, ind=0, seen=set(), d=0):
    if n in seen or d > depth: return
    seen.add(n); nd = nodes.get(n)
    if not nd: return
    data = ['%s=%s' % (p['name'], p['default'][:40]) for p in nd['pins'] if not p['out'] and p['cat'] != 'exec' and p['default'] and p['name'] not in ('self',)]
    srcs = ['%s<-%s' % (p['name'], ','.join(nodes.get(l, {}).get('label', l) or l for l in p['links'])) for p in nd['pins'] if not p['out'] and p['cat'] != 'exec' and p['links']]
    print('  ' * ind + '%s [%s] %s %s %s' % (nd['label'] or nd['cls'], n, ' '.join(data), ' '.join(srcs), '(DISABLED)' if nd['disabled'] else ''))
    outs = [p for p in nd['pins'] if p['out'] and p['cat'] == 'exec' and p['links']]
    for p in outs:
        if len(outs) > 1: print('  ' * (ind + 1) + '<%s>' % p['name'])
        for l in p['links']: show(l, ind + (2 if len(outs) > 1 else 0), seen, d + 1)
show(start)
