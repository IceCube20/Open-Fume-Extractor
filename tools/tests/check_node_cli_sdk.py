"""Syntax only with cached real board flags, no object/link/firmware/upload."""
import json
import os
from pathlib import Path
import re
import subprocess
ROOT=Path(__file__).resolve().parents[2]
def normalized(value):return re.sub(r'\\+','/',str(value)).rstrip('/').lower()
def main():
    caches=[]
    for path in (Path(os.environ['LOCALAPPDATA'])/'arduino/sketches').glob('*/build.options.json'):
        opt=json.loads(path.read_text(encoding='utf-8-sig'))
        caches.append((path.parent,normalized(opt.get('sketchLocation',''))))
    for name in ('OpenFumeExtractorMCU_S3','OpenFumeExtractorMCU_P4','OpenFumeExtractorMCU_P4_POE'):
        folder=ROOT/'OpenFumeExtractorMaster'/name
        matches=[p for p,location in caches if location==normalized(folder)]
        if len(matches)!=1:raise RuntimeError(f'Need one board cache for {name}: {matches}')
        database=json.loads((matches[0]/'compile_commands.json').read_text(encoding='utf-8-sig'))
        for suffix in (name+'.ino.cpp','MasterScheduler.cpp'):
            entry=next(x for x in database if Path(x['file']).name==suffix)
            source=folder/(name+'.ino') if suffix.endswith('.ino.cpp') else folder/'src/MasterScheduler.cpp'
            args=[entry['arguments'][0],'-fsyntax-only','-x','c++','-I'+str(folder),'-I'+str(folder/'src')]
            skip=False
            for argument in entry['arguments'][1:]:
                if skip:skip=False
                elif argument=='-o':skip=True
                elif argument not in ('-c','-MMD',entry['file']):args.append(argument)
            subprocess.run(args+[str(source)],check=True,cwd=ROOT,timeout=180)
            print('PASS: real SDK syntax '+name+' '+suffix,flush=True)
if __name__=='__main__':main()
