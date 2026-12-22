"""Validate and stage only game data."""
from pathlib import Path
import sys, re, zipfile
dest=Path('build/df/data')
paths=[]
with zipfile.ZipFile(sys.argv[1]) as z:
    for item in z.infolist():
        name=item.filename.upper()
        name='/'.join(name.split('/')[-2:]) if name.endswith('.LFD') else name.split('/')[-1]
        if not re.fullmatch(r'(?:DARK|SPRITES|SOUNDS|TEXTURES)\.GOB|LFD/[A-Z0-9_-]+\.LFD',name):
            assert not name.endswith(('.GOB','.LFD')),name
            continue
        assert dest/name not in paths and item.file_size < 128*1024*1024
        data=z.read(item)
        if name.endswith('.GOB'): assert data[:4]==b'GOB\n'
        path=dest/name
        path.parent.mkdir(exist_ok=True,parents=True)
        path.write_bytes(data)
        paths.append(path)
assert sum(p.suffix=='.GOB' for p in paths)==4
assert (dest/'LFD'/'AGENTMNU.LFD').is_file()
print(len(paths),'game data files',sum(p.stat().st_size for p in paths),'bytes',flush=True)
