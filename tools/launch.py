"""Build the offline launch index from a CelesTrak SATCAT CSV and active GP snapshot."""
import csv
from pathlib import Path
import sys

root = Path(__file__).resolve().parents[1]
sites = dict(AFETR='美国佛罗里达东部靶场', AFWTR='美国加州范登堡', JSC='中国酒泉', FRGUI='法属圭亚那库鲁', VOSTO='俄罗斯东方航天场',
             TYMSC='哈萨克斯坦拜科努尔', TAISC='中国太原', WSC='中国文昌', XICLF='中国西昌', PLMSC='俄罗斯普列谢茨克', SRILR='印度萨蒂什·达万',
             RLLB='新西兰马希亚半岛', YSLA='中国黄海海域', STARB='美国得州星舰基地', DLS='俄罗斯栋巴罗夫斯基', TANSC='日本种子岛', NSC='韩国罗老',
             SEAL='海上发射平台', SCSLA='中国南海海域', ERAS='东部靶场空域', KSCUT='日本内之浦', WLPIS='美国沃洛普斯岛', ANDSP='挪威安岛', WRAS='西部靶场空域',
             KODAK='美国科迪亚克岛', SEMLS='伊朗塞姆南', SMTS='伊朗沙赫鲁德', YUN='朝鲜西海', JJSLA='韩国济州岛海域')
owners = dict(US='美国', PRC='中国', UK='英国', CIS='独联体', JPN='日本', TBD='待确认', IT='意大利', IND='印度', SKOR='韩国', GER='德国', FR='法国', ESA='欧洲航天局',
              SPN='西班牙', CA='加拿大', TURK='土耳其', SES='SES', ITSO='Intelsat', O3B='O3b', FIN='芬兰', AUS='澳大利亚', ARGN='阿根廷', ROC='中国台湾', EUTE='Eutelsat',
              GLOB='Globalstar', GREC='希腊', UAE='阿联酋', NOR='挪威', ISRA='以色列', SAUD='沙特阿拉伯', POL='波兰', BRAZ='巴西', IM='Inmarsat', ORB='ORBCOMM',
              SING='新加坡', POR='葡萄牙', IRAN='伊朗', LUXE='卢森堡', EGYP='埃及', BEL='比利时', AB='Arabsat', INDO='印度尼西亚', NETH='荷兰', EUME='EUMETSAT',
              SWTZ='瑞士', MALA='马来西亚', PAKI='巴基斯坦', RWA='卢旺达', AC='AsiaSat', THAI='泰国', ALG='阿尔及利亚', KAZ='哈萨克斯坦', DEN='丹麦', BUL='保加利亚', ISS='国际空间站',
              ABS='ABS', VTNM='越南', MEX='墨西哥', AZER='阿塞拜疆', BELA='白俄罗斯', MA='摩洛哥', HUN='匈牙利', NIG='尼日利亚', CHLE='智利', ASRA='奥地利', SWED='瑞典', CZCH='捷克',
              VENZ='委内瑞拉', ECU='厄瓜多尔', SAFR='南非', UKR='乌克兰', CHBZ='中国与巴西', RP='菲律宾', SVN='斯洛文尼亚', LTU='立陶宛', KWT='科威特', SVK='斯洛伐克', NICO='NICO',
              RASC='RascomStar', STCT='新加坡与中国台湾', BOL='玻利维亚', FRIT='法国与意大利', IRAQ='伊拉克', TMMC='土库曼斯坦与摩纳哥', LAOS='老挝', PERU='秘鲁', BGD='孟加拉国',
              JOR='约旦', GRSA='希腊与沙特阿拉伯', ETH='埃塞俄比亚', ANG='安哥拉', NKOR='朝鲜', HRV='克罗地亚', BWA='博茨瓦纳', BHR='巴林', SLB='所罗门群岛', NZ='新西兰', MNE='黑山', ROM='罗马尼亚')
with (root/'assets/active.csv').open(encoding='utf8') as source:
    active = {row['NORAD_CAT_ID'] for row in csv.DictReader(source)}
rows = []
with open(sys.argv[1],encoding='utf-8-sig') as source:
    for r in csv.DictReader(source):
        code = r['NORAD_CAT_ID']
        if code not in active:
            continue
        site, owner = r['LAUNCH_SITE'], r['OWNER']
        rows.append((code, r['LAUNCH_DATE'], sites.get(site,site), owners.get(owner,owner)))
if len(rows) < len(active)*.99:
    raise ValueError('SATCAT coverage below 99%')
with (root/'assets/launch.tsv').open('w', encoding='utf8', newline='') as target:
    csv.writer(target,delimiter='\t',lineterminator='\n').writerows(rows)
print(len(rows), 'launch records')
