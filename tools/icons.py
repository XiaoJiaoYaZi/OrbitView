from pathlib import Path
paths={
 'search':'M17 10a7 7 0 1 1-14 0 7 7 0 1 1 14 0 M15 15l6 6',
 'sat':'M8 5l11 11-3 3L5 8z M10 10l-5 5-3-3 5-5 M14 14l-5 5 3 3 5-5 M13 6l5-5 4 4-5 5 M3 18a4 4 0 0 0 3 3',
 'sun':'M17 12a5 5 0 1 1-10 0 5 5 0 1 1 10 0 M12 2v2 M12 20v2 M2 12h2 M20 12h2 M5 5l1.5 1.5 M17.5 17.5L19 19 M19 5l-1.5 1.5 M5 19l1.5-1.5',
 'moon':'M20.5 14.5A9 9 0 0 1 9.5 3.5a9 9 0 1 0 11 11z',
 'comet':'M20 3L9 10a6 6 0 1 0 6 7L22 6 M17 7l-6 6 M10 16a2 2 0 1 1-4 0 2 2 0 0 1 4 0',
 'rock':'M4 8l6-5 8 1 4 7-3 7-8 3-7-4-2-5z M12 10a2.5 2.5 0 1 1-5 0 2.5 2.5 0 1 1 5 0 M15 15h1 M16 8h.5',
 'refresh':'M20 4v6h-6 M4 20v-6h6 M4 9a8.5 8.5 0 0 1 15-1l1 2 M20 15a8.5 8.5 0 0 1-15 1l-1-2',
 'focus':'M19 12a7 7 0 1 1-14 0 7 7 0 1 1 14 0 M12 2v5 M12 17v5 M2 12h5 M17 12h5 M13 12a1 1 0 1 1-2 0 1 1 0 0 1 2 0',
 'plus':'M5 12h14 M12 5v14','minus':'M5 12h14','close':'M6 6l12 12 M18 6L6 18','down':'M6 9l6 6 6-6',
 'earth':'M21 12a9 9 0 1 1-18 0 9 9 0 1 1 18 0 M3 12h18 M12 3c-5 4-5 14 0 18 5-4 5-14 0-18',
 'play':'M7 4l12 8-12 8z','pause':'M9 5v14 M15 5v14','arrow':'M9 6l6 6-6 6',
 'logo':'M19 12a7 7 0 1 1-14 0 7 7 0 1 1 14 0 M5 12C-6 25 19 13 22 6c1-3-1-3-5-2 M18 5h.5',
 'scale':'M3 9V4h5 M16 4h5v5 M21 15v5h-5 M8 20H3v-5 M9 12h6',
 'layers':'M12 2l10 5-10 5L2 7z M2 12l10 5 10-5 M2 17l10 5 10-5'
}
colors=dict(sat='#6ec9ff',sun='#ffca65',moon='#d6ddff',comet='#61e8c8',rock='#ffa56e',logo='#60edd1',play='#081928',pause='#081928')
p=Path('assets/icons');p.mkdir(parents=True,exist_ok=True)
for k,d in paths.items():
    col=colors.get(k,'#b9cddd')
    (p/(k+'.svg')).write_text(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" width="24" height="24"><path d="{d}" fill="none" stroke="{col}" stroke-width="{2.8 if k=="pause" else 1.7}" stroke-linecap="round" stroke-linejoin="round"/></svg>')
