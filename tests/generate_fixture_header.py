"""Compile checked JSON fixtures into C++ data until A's MazeIO adapter is integrated."""
import json
from pathlib import Path
import sys

def literal(value):
    return json.dumps(value,ensure_ascii=True)

def compile_collection(path,func):
    source=json.loads(Path(path).read_text(encoding='utf-8'))
    if source['schemaVersion']!=1: raise ValueError('unsupported schema')
    result=[f'inline std::vector<Fixture> {func}() {{ std::vector<Fixture> out;']
    ids=set()
    for case in source['cases']:
        case_id=case['caseId']; m=case['maze'];e=case['expected']
        if not case_id or case_id in ids: raise ValueError('duplicate/empty case id')
        ids.add(case_id)
        if m['schemaVersion']!=1 or not (1<=m['rows']<=60 and 1<=m['cols']<=60):raise ValueError('invalid schema/dimensions')
        if len(m['walls'])!=m['rows'] or any(len(row)!=m['cols'] for row in m['walls']):raise ValueError('wall dimensions')
        result.append(f'{{ Maze m({m["rows"]},{m["cols"]}); m.id={literal(m["id"])};m.seed={m["seed"]}u;m.generator={literal(m["generator"])};')
        for name in ('start','goal'):
            p=m[name];result.append(f'm.{name}=Position{{{p[0]},{p[1]}}};')
        for r,row in enumerate(m['walls']):
            for c,w in enumerate(row):
                if type(w) is not int or not 0<=w<=15:raise ValueError('invalid wall bits')
                result.append(f'm.setWalls(Position{{{r},{c}}},{w});')
        kinds=dict(key='Key',door='Door',portal='Portal',trap='Trap',switch='Switch',gate='Gate')
        for s in m['specials']:
            p=s['at'];result.append(f'm.setSpecial(SpecialElement{{SpecialKind::{kinds[s["kind"]]},Position{{{p[0]},{p[1]}}},{s.get("id",0)},{s.get("penalty",4)}}});')
        steps=str(e['minSteps']) if 'minSteps' in e else 'std::nullopt'
        cost=str(e['minCost']) if 'minCost' in e else 'std::nullopt'
        result.append(f'out.push_back(Fixture{{{literal(case_id)},std::move(m),{str(e["reachable"]).lower()},{steps},{cost}}}); }}')
    result.append('return out; }')
    return '\n'.join(result)

if __name__=='__main__':
    output=Path(sys.argv[1]);output.parent.mkdir(parents=True,exist_ok=True)
    output.write_text('#pragma once\n#include "common/Maze.h"\n#include <optional>\nnamespace mazelab::test {\nstruct Fixture { std::string caseId;Maze maze;bool reachable;std::optional<std::size_t> minSteps;std::optional<std::int64_t> minCost; };\n'+compile_collection(sys.argv[2],'searchFixtures')+'\n'+compile_collection(sys.argv[3],'mechanicsFixtures')+'\n}\n',encoding='utf-8')
