# Rebuild the small, offline catalog from MPC comet elements and JPL SBDB.
from pathlib import Path
import json, datetime as dt, subprocess

out = Path(__file__).resolve().parents[1]
cache = out / 'build'
cache.mkdir(exist_ok=True)

def fetch(file, url):
    path = cache / file
    if not path.exists():
        subprocess.run(['curl', '-fsSL', '--max-time', '45', url, '-o', str(path)], check=True)
    return path.read_text(encoding='utf8')

rows = []
comets = fetch('mpc', 'https://minorplanetcenter.net/iau/MPCORB/CometEls.txt')
for number, label in [(1,'哈雷彗星'),(2,'恩克彗星'),(12,'庞斯－布鲁克斯'),(67,'丘留莫夫－格拉西缅科'),(78,'格雷尔斯'),(332,'池谷－村上')]:
    line = next(s for s in comets.splitlines() if s.startswith(f'{number:04d}P '))
    y, m, d, q, e, w, node, i, epoch, _, _, name = line[5:].split()[:12]
    jd = dt.date(int(y),int(m),1).toordinal() + 1721424.5 + float(d)-1
    rows.append(dict(type=3,name=label,id=name,epoch=epoch,tp=jd,a=float(q)/(1-float(e)),e=float(e),w=float(w),node=float(node),i=float(i)))
for number,label in [(433,'爱神星'),(99942,'阿波菲斯'),(101955,'贝努'),(4,'灶神星'),(3200,'法厄同'),(162173,'龙宫')]:
    obj = json.loads(fetch(f'{number}.json', f'https://ssd-api.jpl.nasa.gov/sbdb.api?sstr={number}&full-prec=true'))
    orbit = obj['orbit']
    el = {x['name']:float(x['value']) for x in orbit['elements']}
    rows.append(dict(type=4,name=label,id=obj['object']['fullname'].split(' (')[0],epoch=orbit['epoch'],tp=el['tp'],a=el['a'],e=el['e'],w=el['w'],node=el['om'],i=el['i']))
assert all(0 <= r['e'] < 1 and r['a']>0 for r in rows)
(out/'assets/bodies.json').write_text(json.dumps(rows,indent=2,ensure_ascii=False)+'\n', encoding='utf8')
