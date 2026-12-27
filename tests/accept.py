import argparse
import json
import subprocess
import sys
import unittest
from pathlib import Path
p=argparse.ArgumentParser()
p.add_argument("candidate",type=Path)
root=p.parse_args().candidate.resolve()
def cli(*args):
    r=subprocess.run([sys.executable,str(root/"tools/d3d12.py"),*args],capture_output=True,text=True,encoding="utf-8")
    if r.returncode: raise AssertionError((r.returncode,r.stderr,r.stdout))
    return json.loads(r.stdout)
class Acceptance(unittest.TestCase):
    def test_registry(self):
        v=cli("validate")
        self.assertEqual(v["status"],"VALID")
        self.assertGreaterEqual(v["indexedDeclarations"],30)
    def test_mixed_fault_first(self):
        self.assertEqual(cli("route","异步 Bloom 花屏 性能")["route"],"diagnosis")
    def test_routes(self):
        for name,query in [("implementation","实现 triangle"),("concept","什么是队列"),("case","案例复盘"),("architecture","RenderGraph 架构"),("api","ID3D12Fence API"),("performance","带宽很高"),("migration","Vulkan 迁移到 D3D12")]:
            with self.subTest(name=name):
                r=cli("route",query)
                self.assertEqual(r["route"],name)
                self.assertIn('<a id="'+name+'">',(root/r["fallback"]).read_text(encoding="utf-8"))
    def test_foreign_api(self):
        self.assertEqual(cli("route","Metal 黑屏")["status"],"OUT_OF_SCOPE")
    def test_known_unknown(self):
        r=cli("api","ID3D12CommandQueue")
        self.assertIn("microsoft/DirectX-Headers/blob/",r["source"])
        self.assertTrue(r["source"].endswith("#L"+str(r["line"])))
        self.assertEqual(r["runtimeSupport"],"NOT_TESTED")
        self.assertEqual(cli("api","ID3D12SomethingImaginary")["status"],"UNKNOWN")
    def test_async_bloom_ordering(self):
        import tempfile
        trace=json.loads((Path(__file__).resolve().parents[1]/"fixtures/bloom.json").read_text())
        with tempfile.TemporaryDirectory() as tmp:
            pth=Path(tmp)/"trace.json"
            def run(ev):
                pth.write_text(json.dumps({"schema":1,"events":ev}))
                return cli("analyze-state",str(pth))
            ev=trace["events"]
            self.assertEqual(run(ev)["status"],"ORDERED")
            self.assertEqual(run([e for e in ev if e["id"]!="cw"])["hazards"][0]["events"],["draw","filter"])
            self.assertEqual(run([e for e in ev if e["id"]!="dw"])["hazards"][0]["events"],["bloom","compose"])
            self.assertEqual(run([dict(e,fence="another") if e["id"]=="cw" else e for e in ev])["status"],"UNKNOWN")
            self.assertEqual(run([dict(e,mode="read") if e["op"]=="access" else e for e in ev if e["op"]!="wait"])["hazards"],[])
            self.assertEqual(run([dict(id="w",op="wait",queue="direct",fence="f",value=1),dict(id="s",op="signal",queue="direct",fence="f",value=1)])["status"],"CYCLE")
    def test_feature_not_guaranteed(self):
        r=cli("feature","EnhancedBarriers");self.assertEqual(r["field"],"EnhancedBarriersSupported");self.assertEqual(r["runtimeSupport"],"UNKNOWN")
    def test_log_count_and_unknown(self):
        import tempfile
        with tempfile.TemporaryDirectory() as tmp:
            f=Path(tmp)/"messages.txt"
            f.write_text("D3D12_MESSAGE_ID_COMMAND_ALLOCATOR_SYNC\n"*2+"D3D12_MESSAGE_ID_NOT_REAL")
            r=cli("diagnose",str(f)); self.assertEqual(r["rootCause"],"UNKNOWN")
            self.assertEqual([(v["count"],v["value"]) for v in r["messages"]],[(2,552),(1,None)])
    def test_shader_cache_inputs(self):
        import shutil,tempfile
        with tempfile.TemporaryDirectory() as tmp:
            dst=Path(tmp)/"s";shutil.copytree(Path(__file__).resolve().parents[1]/"runtime/shaders",dst)
            def get():return cli("shader-key",str(dst/"build.json"))
            initial=get()["key"]
            inc=dst/"common.hlsli";inc.write_text(inc.read_text()+"// changed include")
            changed=get()["key"];self.assertNotEqual(initial,changed)
            spec=dst/"build.json";raw=json.loads(spec.read_text());raw["defines"]=["MODE=1"];spec.write_text(json.dumps(raw));self.assertNotEqual(changed,get()["key"])
    def test_mutations_fail_validation(self):
        import shutil,tempfile
        with tempfile.TemporaryDirectory() as tmp:
            dest=Path(tmp)/"candidate";shutil.copytree(root,dest)
            def invalid():
                r=subprocess.run([sys.executable,str(dest/"tools/d3d12.py"),"validate"],capture_output=True,text=True)
                self.assertNotEqual(r.returncode,0);return json.loads(r.stdout)["errors"]
            f=dest/"rules/hard-rules.json";r=json.loads(f.read_text());r[0]["source"]="";f.write_text(json.dumps(r))
            self.assertIn("rule ID/source",invalid())
            f=dest/"registry/message-ids.json";r=json.loads(f.read_text());r.append(r[0]);f.write_text(json.dumps(r))
            self.assertIn("official messages",invalid())
            f=dest/"references/00_expert_entry/index.md";f.write_text(f.read_text(encoding="utf-8").replace('id="concept"','id="orphaned"'),encoding="utf-8")
            self.assertIn("anchor",invalid())
    def test_advisor_capability_not_speed(self):
        import tempfile
        with tempfile.TemporaryDirectory() as tmp:
            p=Path(tmp)/"profile.json"
            for response,expected in [({"hresult":"S_OK","available":True},"SUPPORTED"),({"hresult":"S_OK","available":False},"UNSUPPORTED"),({"hresult":"E_INVALIDARG","available":True},"UNKNOWN")]:
                p.write_text(json.dumps({"backend":"warp","features":{"EnhancedBarriers":dict(response,field="EnhancedBarriersSupported",query="D3D12_FEATURE_D3D12_OPTIONS12")}}))
                r=cli("advise",str(p));row=next(x for x in r["features"] if x["feature"]=="EnhancedBarriers")
                self.assertEqual(row["capability"],expected);self.assertEqual(row["speedup"],"NOT_MEASURED");self.assertFalse(r["claimedHardwareBackend"])
    def test_comparison_refuses_mixed_conditions(self):
        import tempfile
        with tempfile.TemporaryDirectory() as tmp:
            p=Path(tmp)/"pairs.json";rec=dict(scene="demo",resolution="64x64",adapterClass="synthetic",driver="fixture",runtime="fixture",buildMode="release",quality="fixed",clockDomain="gfx",queue="direct",sampleMethod="fixture",gpuMs=[2]*5)
            pairs=[dict(order=("AB","BA")[i%2],visualParity=True,gbv=False,baseline=dict(rec),candidate=dict(rec,gpuMs=[1]*5)) for i in range(6)]
            def run():p.write_text(json.dumps({"pairs":pairs}));return cli("compare-perf",str(p))
            self.assertEqual(run()["medianPairedRatio"],0.5)
            pairs[2]["candidate"]["resolution"]="32x32";self.assertEqual(run()["status"],"INCOMPARABLE")
            pairs[2]["candidate"]["resolution"]="64x64";pairs[2]["gbv"]=True;self.assertEqual(run()["status"],"INCOMPARABLE")
    def test_resource_planning(self):
        import tempfile
        with tempfile.TemporaryDirectory() as tmp:
            path=Path(tmp)/"doc.json"
            def run(cmd,doc):path.write_text(json.dumps(doc));return cli(cmd,str(path))
            doc=dict(imports=["tri"],outputs=["frame"],passes=[dict(id="tone",queue="direct",reads=["bloom"],writes=["frame"]),dict(id="blur",queue="compute",reads=["tri"],writes=["bloom"]),dict(id="unused",queue="direct",writes=["unused@1"])])
            r=run("render-graph",doc);self.assertEqual(r["passes"],["blur","tone"]);self.assertEqual(r["culled"],["unused"]);self.assertEqual(r["queueHandoffs"],[dict(resource="bloom",to="tone",**{"from":"blur"})])
            doc["passes"][1]["reads"]=["frame"];r=run("render-graph",doc);self.assertEqual(r["status"],"CYCLE");self.assertEqual(r["path"][0],r["path"][-1])
            for completed,want in [({"direct":3},"UNKNOWN"),({"direct":3,"async":1},"WAIT"),({"direct":3,"async":2},"RETIRED")]:
                self.assertEqual(run("lifetime",dict(resource="glow@2",lastUses={"direct":3,"async":2},completed=completed))["status"],want)
    def test_upstream_studies(self):
        for k in ["mini","memory","nvrhi","diligent","forge","wicked"]:
            r=cli("study",k)
            self.assertEqual(r["status"],"SOURCE_LOCATED")
            self.assertIn("/"+r["commit"]+"/",r["url"])
            self.assertIn(r["url"],(root/r["guide"]).read_text(encoding="utf-8"))
            self.assertLess(r["first"],r["last"]);self.assertEqual(len(r["license"]["blob"]),40)
    def test_explicit_barriers(self):
        import tempfile
        with tempfile.TemporaryDirectory() as tmp:
            path=Path(tmp)/"trace.json"
            b={"resource":"scene","subresource":0}
            for model,a,z in [("legacy","RENDER_TARGET","PIXEL_SHADER_RESOURCE"),("enhanced",{"access":"RENDER_TARGET","layout":"RENDER_TARGET","sync":"RENDER_TARGET"},{"access":"SHADER_RESOURCE","layout":"SHADER_RESOURCE","sync":"PIXEL_SHADING"})]:
                start=dict(b,op="begin",id="begin",before=a,after=z);end=dict(start,op="end",id="end");use=dict(b,op="use",id="read",state=z)
                def run(seq):
                    path.write_text(json.dumps({"model":model,"initial":[dict(b,state=a)],"events":seq}));return cli("trace-barriers",str(path))["status"]
                if model=="legacy":
                    self.assertEqual(run([start,end,use]),"CONSISTENT");self.assertEqual(run([start,use]),"ISSUES");self.assertEqual(run([end]),"ISSUES")
                else:
                    self.assertEqual(run([dict(start,op="transition"),dict(use,state=dict(z,sync="COMPUTE_SHADING"))]),"CONSISTENT")
                    self.assertEqual(run([end]),"UNKNOWN")
                self.assertEqual(run([dict(use,subresource=1)]),"UNKNOWN")
    def test_doctor(self):
        r=cli("doctor")
        self.assertEqual(r["hardware"],"NOT_RUN")
        self.assertEqual(r["warp"],"NOT_RUN")
if __name__=="__main__":
    unittest.main(argv=[sys.argv[0]],verbosity=2)
