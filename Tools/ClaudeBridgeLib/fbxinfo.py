import struct, zlib, sys, hashlib
def read_node(f, ver):
    if ver >= 7500: end, nprops, plen = struct.unpack('<QQQ', f.read(24))
    else: end, nprops, plen = struct.unpack('<III', f.read(12))
    nl = f.read(1)[0]; name = f.read(nl).decode('ascii', 'replace')
    if end == 0: return None
    props = []
    for _ in range(nprops):
        t = chr(f.read(1)[0])
        if t in 'YCIFDL': props.append(struct.unpack({'Y':'<h','C':'<?','I':'<i','F':'<f','D':'<d','L':'<q'}[t], f.read({'Y':2,'C':1,'I':4,'F':4,'D':8,'L':8}[t]))[0])
        elif t in 'fdlib':
            n, enc, cl = struct.unpack('<III', f.read(12)); data = f.read(cl)
            if enc: data = zlib.decompress(data)
            sz = {'f':4,'d':8,'l':8,'i':4,'b':1}[t]
            props.append(('arr', t, n, data))
        elif t in 'SR':
            n = struct.unpack('<I', f.read(4))[0]; props.append(f.read(n))
    children = []
    while f.tell() < end:
        c = read_node(f, ver)
        if c is None: break
        children.append(c)
    f.seek(end)
    return (name, props, children)
def load(p):
    f = open(p, 'rb'); assert f.read(21) == b'Kaydara FBX Binary  \x00'; f.read(2); ver = struct.unpack('<I', f.read(4))[0]
    nodes = []
    while True:
        n = read_node(f, ver)
        if n is None: break
        nodes.append(n)
    return nodes
def walk(nodes, name):
    for n in nodes:
        if n[0] == name: yield n
        yield from walk(n[2], name)
def info(p):
    nodes = load(p); out = {}
    objs = [n for n in nodes if n[0] == 'Objects'][0][2]
    geos = [o for o in objs if o[0] == 'Geometry']
    g = []
    for geo in geos:
        d = {c[0]: c for c in geo[2]}
        v = d.get('Vertices'); pv = d.get('PolygonVertexIndex')
        uvn = list(walk([geo], 'UV'))
        uvh = hashlib.md5(uvn[0][1][0][3]).hexdigest()[:8] if uvn else None
        vh = hashlib.md5(v[1][0][3]).hexdigest()[:8] if v else None
        g.append(dict(name=geo[1][1].split(b'\x00')[0].decode(), verts=v[1][0][2]//3 if v else 0, polyidx=pv[1][0][2] if pv else 0, uvs=uvn[0][1][0][2]//2 if uvn else 0, uvhash=uvh, vhash=vh))
    out['geoms'] = g
    models = [o for o in objs if o[0] == 'Model']
    out['bones'] = [m[1][1].split(b'\x00')[0].decode() for m in models if len(m[1]) > 2 and m[1][2] == b'LimbNode']
    out['meshes'] = [m[1][1].split(b'\x00')[0].decode() for m in models if len(m[1]) > 2 and m[1][2] == b'Mesh']
    out['clusters'] = sum(1 for o in objs if o[0] == 'Deformer' and len(o[1]) > 2 and o[1][2] == b'Cluster')
    out['stacks'] = [o[1][1].split(b'\x00')[0].decode() for o in objs if o[0] == 'AnimationStack']
    out['textures'] = [c[1][0].decode('utf8', 'replace') for o in objs if o[0] == 'Texture' for c in o[2] if c[0] in ('RelativeFilename',)]
    out['videos'] = sum(1 for o in objs if o[0] == 'Video')
    return out
if __name__ == '__main__':
    for p in sys.argv[1:]:
        try:
            i = info(p)
            print(p.split('/')[-1][:70]); print('  geoms', i['geoms']); print('  bones %d clusters %d meshes %s stacks %s' % (len(i['bones']), i['clusters'], i['meshes'], i['stacks'])); print('  tex', i['textures'][:6], 'embedded videos', i['videos'])
        except Exception as e:
            import traceback; print(p, 'ERR', e); traceback.print_exc()
