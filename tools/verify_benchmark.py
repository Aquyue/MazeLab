"""Independently recompute search/generation CSV summaries and exact input hashes."""
import collections
import csv
import hashlib
import json
import math
from pathlib import Path
import statistics
import sys


def verify(directory, repo):
    if not (directory/'summary.csv').is_file():
        for kind in ('search','generation'):
            verify(directory/kind,repo)
        return
    meta=json.loads((directory/'experiment_meta.json').read_text(encoding='utf-8'))
    task=meta['config']['taskType']
    name='search_raw.csv' if task=='Search' else 'generation_raw.csv'
    with (directory/name).open(encoding='utf-8',newline='') as file:
        rows=list(csv.DictReader(file))
    with (directory/'summary.csv').open(encoding='utf-8',newline='') as file:
        summaries=list(csv.DictReader(file))
    grouped=collections.defaultdict(list)
    for row in rows:
        assert len(row)==(19 if task=='Search' else 17) and None not in row
        grouped[(row['caseId'],row['algorithm'])].append(row)
        if task=='Search' and row['status']!='Success':
            assert row['steps']==row['totalCost']==row['pathCoordinates']==''
        if task=='Generation' and row['status']=='Success':
            vertices=int(row['rows'])*int(row['cols'])
            assert int(row['acceptedEdges'])==vertices-1 and row['comparisonMode']=='SharedWeights'
    assert len(summaries)==len(grouped)
    for row in summaries:
        group=grouped[(row['caseId'],row['algorithm'])]
        times=[int(item['elapsedNs']) for item in group if item['status']=='Success']
        assert len(group)==meta['config']['measuredRuns']
        assert len(times)==int(row['successCount'])
        assert len(group)-len(times)==int(row['failureCount'])
        if times:
            assert math.isclose(float(row['meanNs']),statistics.mean(times),rel_tol=1e-12)
            assert math.isclose(float(row['medianNs']),statistics.median(times),rel_tol=1e-12)
            if len(times)>1:
                assert math.isclose(float(row['sampleStddevNs']),statistics.stdev(times),rel_tol=1e-12)
            else:
                assert row['sampleStddevNs']==''
        else:
            assert row['meanNs']==row['medianNs']==row['sampleStddevNs']==''
    for item in meta['inputs']:
        if item['fileName']=='(in-memory maze)':
            continue
        source=Path(item['fileName'])
        if not source.is_file():
            options=[directory.parent/'inputs'/source.name,repo/'data'/source.name,repo/'tests/fixtures'/source.name]
            source=next(path for path in options if path.is_file())
        assert hashlib.sha256(source.read_bytes()).hexdigest()==item['sha256']
    fixture_hashes=0
    if task=='Search':
        for name in ['search_cases','mechanics_cases']:
            fixture=json.loads((repo/f'tests/fixtures/{name}.maze.json').read_text(encoding='utf-8'))
            for case in fixture['cases']:
                maze=case['maze']
                maze['specials'].sort(key=lambda special:tuple(special['at']))
                compact=json.dumps(maze,ensure_ascii=False,separators=(',',':')).encode('utf-8')
                digest=hashlib.sha256(compact).hexdigest()
                matching=[row for row in rows if row['caseId']==case['caseId']]
                if matching:
                    assert all(row['mazeHash']==digest for row in matching)
                    fixture_hashes+=1
    print(f'PASS {task}: {len(rows)} raw rows, {len(summaries)} summaries, {fixture_hashes} fixture hashes, input-file SHA-256')
    print('Statuses:',dict(collections.Counter(row['status'] for row in rows)))

if __name__=='__main__':
    repo=Path(__file__).resolve().parents[1]
    verify(Path(sys.argv[1]) if len(sys.argv)>1 else repo/'docs/experiments/B_release',repo)
