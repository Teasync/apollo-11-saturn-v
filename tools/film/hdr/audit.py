"""Check PQ frame integrity, the shared camera track and the content light levels."""
import argparse
import hashlib
from itertools import groupby
import json
from pathlib import Path
from struct import unpack_from
import subprocess
import delivery

def read(folder):
    manifest=json.loads((folder/'film.json').read_text())
    entries={}
    for line in (folder/'frames.ndjson').read_text().splitlines():
        if not line.endswith('}'):continue
        record=json.loads(line)
        entries[record['n']]=record
    return manifest,entries

def check(args):
    manifest,records=read(args.frames)
    recipe=manifest['recipe']
    assert recipe['format']=='pqa' and recipe['fps']==24
    edit=manifest['edit']
    ref={}
    if args.reference:
        base,ref=read(args.reference)
        assert edit==base['edit']
        for key in ['engine','width','height','fps','q','samples','msaa']:
            assert recipe[key]==base['recipe'][key],key+' changed'
        assert recipe['../sequence.cjs']==base['recipe']['edit']
        assert recipe['../capture.cjs']==base['recipe']['shutter']
        assert recipe.get('retakes')==base['recipe'].get('retakes')
    w,h=recipe['width'],recipe['height']
    digest=hashlib.sha256()
    count=total=peak=fall=exposures=deviations=large=0
    lowest=1000
    results=[]
    for s in edit:
        indices=[i for i in range(s['start'],s['end']) if i in records]
        if not args.partial:assert len(indices)==s['length']
        if not indices:continue
        means=[];peaks=[];hashes=set()
        for i in indices:
            r=records[i]
            assert r['id']==s['id'] and r['k']==(recipe['samples'] or s['samples'])
            assert json.loads((args.frames/f'{i:05}.json').read_text())==r
            if args.reference:
                sr=ref[i]
                assert all(r[k]==sr[k] for k in ['id','n','k','met','draws'])
                drift=max(abs(x-y) for x,y in zip(r['pixel'],sr['pixel']))
                assert drift<=3
                if s['id'] in recipe.get('retakes',{}).get('cuts',[]):
                    assert sr['engine']==recipe['retakes']['engine'] and drift==0
                deviations+=int(drift!=0)
            name=args.frames/f'{i:05}.pqa'
            assert name.stat().st_size==r['bytes']
            with name.open('rb') as f:
                magic,sw,sh,size,crc=unpack_from('<4sIIII',f.read(20))
            assert magic==b'PQA1' and (sw,sh)==(w,h) and 3*w*h<=size<=6*w*h and crc==r['crc']
            if args.hash:assert hashlib.sha256(name.read_bytes()).hexdigest()==r['hash'],i
            assert r['hash'] not in hashes,'Duplicate PQ plate at '+str(i)
            hashes.add(r['hash']);digest.update(bytes.fromhex(r['hash']))
            assert 0<r['average']<=r['fall']+.00001 and r['fall']<=r['peak']+.00001 and r['peak']<=1000.0001
            total+=r['bytes']
            exposures+=r['k']
            peak=max(peak,r['peak']);fall=max(fall,r['fall'])
            lowest=min(lowest,r['average']);large=max(large,r['average'])
            count+=1;means.append(r['average']);peaks.append(r['peak'])
        if args.decode:
            # A partial check may cover several widely separated frames
            # of the same shot. Decode one contiguous range at a time.
            for _,run in groupby(enumerate(indices),key=lambda pair:pair[1]-pair[0]):
                span=[i for _,i in run]
                data=subprocess.check_output([delivery.PLATES,'audit',str(w),str(h),str(args.frames),
                                             str(span[0]),str(span[-1]+1)]).splitlines()
                assert len(data)==len(span)
                for i,line in zip(span,data):
                    actual=json.loads(line)
                    assert all(records[i][key]==actual[key] for key in ('crc','peak','fall','average')),i
        label=s['name']
        print(f'{s["id"]:02} {label}  {len(indices)} pictures  mean {min(means):.2f} – {max(means):.2f}  maxRGB {max(peaks):.1f}',flush=True)
        results.append(dict(id=s['id'],shot=label,count=len(indices),mean_range=[min(means),max(means)],peak=max(peaks)))
    assert count and count==len(records)
    summary=dict(frames=count,shots=len(results),exposures=exposures,bytes=total,peak=peak,fall=fall,
                 mean_range=[lowest,large],hash=digest.hexdigest())
    if ref:summary['different_witness_pixels']=deviations
    print(json.dumps(summary))
    if args.json:
        args.json.write_text(json.dumps({**summary,'cuts':results},indent=2)+'\n')

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('frames',type=Path)
    parser.add_argument('--reference',type=Path)
    parser.add_argument('--partial',action='store_true')
    parser.add_argument('--hash',action='store_true')
    parser.add_argument('--decode',action='store_true')
    parser.add_argument('--json',type=Path)
    check(parser.parse_args())
