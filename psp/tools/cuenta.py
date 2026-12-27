"""Cuenta la geometría y las texturas de un nivel. Uso: cuenta.py disco.iso nivel"""
import sys, time
from pathlib import Path
sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'ref/openrac/tools/extract'))
from disc import Disc; from level import load_level; from formats import unpack
import terrain, ties, shrubs, mobys, moby_class
from collections import Counter
t0 = time.time(); n = int(sys.argv[2])
with Disc(Path(sys.argv[1])) as d: lv = load_level(d, d.survey()['levels'][n])
o, = unpack('<I', lv.index, 8); b = lv.block(o)
T0, T2 = terrain.terrain(b, 0), terrain.terrain(b, 2)
tc = ties.tie_classes(lv); ti = ties.tie_instances(lv.gameplay, tc)
sc = shrubs.shrub_classes(lv); si = shrubs.shrub_instances(lv.gameplay, sc)
mc = moby_class.moby_classes(lv); mi = mobys.moby_instances(lv.gameplay)
S = lambda ms: sum(m.triangles for m in ms)
r = [f'nivel {n}: core {len(lv.core)/1e6:.1f} MB, gameplay {len(lv.gameplay)/1e6:.2f} MB, overlay {len(lv.stored["overlay"])/1e6:.2f} MB, oclusion {len(lv.stored["occlusion"])/1e3:.0f} KB']
r.append(f' terreno {len(T0)} trozos, tri LOD0 {S(T0)}, LOD2 {S(T2)}')
r.append(f' ties {len(tc)} clases {S(tc.values())} tri; {len(ti)} puestos {sum(tc[i["class_id"]].triangles for i in ti)} tri; dist {Counter(i["draw_distance"] for i in ti).most_common(5)}')
r.append(f' shrubs {len(sc)} clases {S(sc.values())} tri; {len(si)} puestos {sum(sc[i["class_id"]].triangles for i in si)} tri; dist {Counter(round(i["draw_distance"]) for i in si).most_common(5)}')
ok = {k: v for k, v in mc.items() if v and v.mesh}
r.append(f' mobys {len(ok)} clases con malla {sum(v.mesh.triangles for v in ok.values())} tri; {len(mi)} puestos, con malla {sum(i["class_id"] in ok for i in mi)}, {sum(ok[i["class_id"]].mesh.triangles for i in mi if i["class_id"] in ok)} tri; con esqueleto {sum(v.skeleton is not None for v in ok.values())}')
nom = mobys.moby_class_names(); c = Counter(i['class_id'] for i in mi if i['class_id'] in ok)
r.append('  ' + ', '.join(f'{nom.get(k,k)}x{v}({ok[k].mesh.triangles}t,{ok[k].joint_count}j)' for k, v in c.most_common(28)))
if 0 in ok: r.append(f'  ratchet {ok[0].mesh.triangles}t {ok[0].joint_count}j')
r.append(f' texturas {len(lv.textures)}, {sum(t.width*t.height for t in lv.textures.values())/1e6:.2f} MB, tam {Counter((t.width,t.height) for t in lv.textures.values()).most_common(6)}; {time.time()-t0:.0f} s')
print('\n'.join(r))
