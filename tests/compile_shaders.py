"""Explicit opt-in: provide a DXC binary. Never run or submit the compiled shaders."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile
p=argparse.ArgumentParser();p.add_argument("--dxc",required=True);args=p.parse_args()
src=Path(__file__).resolve().parents[1]/"runtime/shaders"
def invoke(argv):
    return subprocess.run([args.dxc,*map(str,argv)],capture_output=True,text=True,errors="replace")
version=invoke(["--version"])
if version.returncode: raise SystemExit(version.stderr)
rows={}
with tempfile.TemporaryDirectory() as tmp:
    for stage,entry,f,expected in [("vs","vsMain","triangle.hlsl","SV_Position"),("ps","psMain","triangle.hlsl","SV_Target"),("cs","csMain","dimensions.hlsl","NumThreads=(8,8,1)")]:
        obj=Path(tmp)/(stage+".dxil")
        run=invoke(["-Ges","-E",entry,"-T",stage+"_6_0",src/f,"-Fo",obj])
        if run.returncode: raise SystemExit(run.stderr)
        info=invoke(["-dumpbin",obj])
        if info.returncode or expected.casefold() not in info.stdout.casefold():raise SystemExit("missing reflection: "+stage)
        if stage=="cs" and not re.search(r"; chart\s+UAV.*\bu0\b",info.stdout):raise SystemExit("missing reflected u0")
        rows[stage]=hashlib.sha256(obj.read_bytes()).hexdigest()
    negative=invoke(["-E","noSuchEntry","-T","ps_6_0",src/"triangle.hlsl","-Fo",Path(tmp)/"bad.dxil"])
    if negative.returncode==0:raise SystemExit("missing entry erroneously compiled")
print(json.dumps({"compiler":version.stdout.strip(),"dxilSha256":rows,"missingEntryRejected":True,"gpu":"NOT_RUN"},indent=2))
