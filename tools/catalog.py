from pathlib import Path
import datetime as dt
import json
import re
import subprocess

out = Path(__file__).resolve().parents[1]
cache = out / 'build'
cache.mkdir(exist_ok=True)


def fetch(file, url):
    path = cache / file
    if not path.exists():
        subprocess.run(['curl', '-fsSL', '--max-time', '45', url, '-o', str(path)], check=True)
    return path.read_text(encoding='utf8')


def comet(line, label):
    year, month, d, q, e, w, node, i, epoch = line[14:89].split()
    jd = dt.date(int(year), int(month), 1).toordinal() + 1721424.5 + float(d) - 1
    name = line[102:158].strip()
    # Negative semimajor axis denotes a hyperbola. Do not round it to a closed orbit.
    return dict(type=3, name=label or name, id=name.split(' (')[0], epoch=epoch,
                tp=jd, a=float(q)/(1-float(e)), e=float(e), w=float(w), node=float(node), i=float(i))


def asteroid(line):
    # MPCORB NEA.txt fixed columns, with the epoch packed as century, YY, month, day.
    packed = line[20:25]
    year = (ord(packed[0])-ord('A')+10)*100 + int(packed[1:3])
    date = dt.date(year, int(packed[3], 36), int(packed[4], 36))
    mean, w, node, i, e, motion, a = map(float, line[26:103].split())
    name = line[166:194].strip()
    number, label = name.split(' ', 1)
    return dict(type=4, name=label, id=f'{number[1:-1]} {label}', epoch=date.isoformat(),
                tp=date.toordinal()+1721424.5-mean/motion, a=a, e=e, w=w, node=node, i=i)


rows = []
mpc = 'https://minorplanetcenter.net/iau/MPCORB/'
comets = fetch('mpc', mpc+'CometEls.txt').splitlines()
for number, label in [(1,'哈雷彗星'),(2,'恩克彗星'),(12,'庞斯－布鲁克斯'),(67,'丘留莫夫－格拉西缅科'),(78,'格雷尔斯'),(332,'池谷－村上')]:
    line = next(s for s in comets if s.startswith(f'{number:04d}P         '))
    rows.append(comet(line, label))

# Named apparitions from the reference view plus a range of inclinations and perihelia.
for designation in ('P/2026 T1', 'C/2024 J3', 'C/2026 A2', 'C/2024 R4', 'C/2025 V2', 'C/2024 T5',
                    'C/2025 Y1', 'C/2026 X1', 'C/2026 X2', 'C/2026 X3', 'C/2026 X5', 'C/2026 W1',
                    'C/2026 V2', 'C/2026 Q1', 'C/2026 J1', 'C/2026 P2', 'C/2026 O1', 'C/2025 Q3'):
    line = next(s for s in comets if s[102:158].strip().startswith(designation+' ('))
    rows.append(comet(line, None))

for number,label in [(433,'爱神星'),(99942,'阿波菲斯'),(101955,'贝努'),(4,'灶神星'),(3200,'法厄同'),(162173,'龙宫')]:
    obj = json.loads(fetch(f'{number}.json', f'https://ssd-api.jpl.nasa.gov/sbdb.api?sstr={number}&full-prec=true'))
    orbit = obj['orbit']
    el = {x['name']:float(x['value']) for x in orbit['elements']}
    rows.append(dict(type=4,name=label,id=obj['object']['fullname'].split(' (')[0],epoch=orbit['epoch'],tp=el['tp'],a=el['a'],e=el['e'],w=el['w'],node=el['om'],i=el['i']))

near_earth = {}
for line in fetch('mpca', mpc+'NEA.txt').splitlines():
    match = re.match(r'\((\d+)\) ', line[166:194].strip())
    if match:
        near_earth[int(match[1])] = line
for number in (719, 887, 1036, 1221, 1566, 1580, 1620, 1862, 1866, 1981, 2062, 2102, 3122,
               3199, 3552, 3752, 3753, 5381):
    rows.append(asteroid(near_earth[number]))

assert all(r['e'] >= 0 and r['a']*(1-r['e']) > 0 for r in rows)
assert len({r['id'] for r in rows}) == len(rows) == 48
(out/'assets/bodies.json').write_text(json.dumps(rows,indent=2,ensure_ascii=False)+'\n', encoding='utf8')
